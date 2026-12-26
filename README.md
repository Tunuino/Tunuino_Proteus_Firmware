# Tunuino Proteus 0.7 — USB bench bootloader v1 and firmware 0.1.60

Bench development only, STM32F427ZG and 8 MHz HSE. No engine control. Use an isolated board without loads. This changes the flash layout. Never install on a running vehicle. A verified full backup and independent ROM DFU recovery are prerequisites. Hardware testing is pending.

* First installation: only Proteus-F427-v07-first-install.hex combines loader and application. The two ELF and raw component files are for debugging. Do not write app.bin at flash base.
* Updates: Tunuino-Proteus-0.1.60.firmware is a Tunuino-specific container, incompatible with MaxxECU files.
* Sectors 0–1 hold the loader (32 KiB). Sectors 2–4 hold a 512-byte header and up to 97792 bytes of application. The USB loader has no erase operations beyond sector 4. The first-install programmer must avoid mass erase. This does not certify existing calibrations for use with this firmware.
* The application returns its UID and version via TUNUINO? on CAFE:4001. A framed TUNUINO:BOOT request resets into CAFE:4002 via a one-shot RAM flag. No valid image also selects the loader. USB IDs are for bench use only.
* In boot mode, send ASCII TNINFO000001 to identify. TNUPDATE followed by little-endian uint32 package size requests staging. Wait for SEND then transfer the package. Wait for READY. Only TNCOMMIT followed by the four CRC bytes from offset 20 initiates programming. Idle timeout before commit is 10 seconds. Success resets the board. Recheck identity after reconnect. CRC32 detects corruption, not authenticity. Use only locally trusted images on an isolated USB connection.
* This single-slot design supports retry after an interrupted application update, not automatic rollback. Interruption during initial loader installation requires hardware DFU. Do not use the update command in future engine-control builds without interlocks and authentication.

## Indicators (application only)

Power is hardware controlled. Comm pulses for 100 ms on a valid USB identity query.
Warning lights for one second on an identity request with a bad checksum.
Error stays on if TinyUSB initialization returns failure.
Running requires confirmed engine operation. The bench build has no RPM or engine-state
input and keeps Running off, including during USB activity. No output self-test runs.
The bootloader is unchanged.

## Build and verification

On Ubuntu with gcc-arm-none-eabi, libnewlib-arm-none-eabi, gcc, curl and Python 3, run `python3 test.py` and `bash build.sh`. Dependencies are pinned in the build script. Outputs are BIN, HEX, ELF and checksums. Third-party license notices accompany the artifacts.

Hardware reference: https://github.com/Tunuino/proteus/tree/383558bf7ca1c53ad8bbd8fdc9dd3a4187013c46/export/v0.7

## Configuration reference

Use the [MTune engine settings](https://www.maxxecu.com/webhelp/settings-configuration-engine_settings.html) as the functional reference for the independent Tunuino configuration model. [MaxxECU RACE](https://www.maxxecu.com/products/race/) uses a Cortex-M3 plus auxiliary processors. No binary, memory layout, timing performance or peripheral equivalence is assumed for the Proteus Cortex-M4.

The application includes engine.c and maps.c for synthetic checks. Protection models remain host-only. The piston model uses a half-open cycle interval to avoid duplicate events at zero and the end of the cycle. Twelve cylinders is the current Tunuino editor limit. Rotary geometry remains unverified. These checks cover configuration consistency only. Nothing here drives the engine or changes ECU memory.

## Read-only firmware details

Identity bytes 16–19 contain TN01 when the TNINFO01 query is supported.
Both use the existing length and CRC framing. The 32-byte details body has
TNINFO01 at 0, big-endian CRC32 of the padded application in flash at 8,
loader version at 12 (0 unknown, 1 recognised by length and CRC),
key provisioning at 13 (0 unsupported), feature bits at 14 (bit 0 USB
identity, bit 1 USB boot request, bit 2 Tune notes, bit 3 page lock), five reserved bytes and the 12-byte UID.
CRC is diagnostic only and does not authenticate firmware.

## Tune notes

One UTF-8 note per ECU, up to 2031 bytes. Only for isolated bench use.
The firmware reserves sectors 10 and 11 (0x080c0000 through 0x080fffff).
A two-sector journal commits each new record last and refuses unknown data.
Keep a backup. This is not a real-time storage driver. Erase can stall execution.
Requests use TNREAD01 or TNWRITE1, 12 UID bytes, little-endian uint32 revision,
and 2032 bytes of NUL-padded text inside the standard CRC frame. Replies use
TNNOTE01 or TNERROR1. A write requires the current revision.

## Page lock (bench only)

Sectors 8 and 9 are reserved for the policy journal. Use only a trusted isolated USB host and cable. Password setup sends the 32-byte PBKDF2-SHA256 key over USB (600000 rounds, random 16-byte salt). Subsequent authentication uses HMAC-SHA256 over a fresh 16-byte challenge and the 24-byte request header. DTR drop, USB reset or 20 seconds without traffic clears authorization. The key and notes are stored unencrypted in flash. Historical records can remain after removal. No protection against physical access, bus interception, unsigned updates or firmware downgrade. Loader v1 is unchanged.

TNLOCK01 reads policy, TNAUTH01 verifies proof, TNSETL01 sets or removes the policy and TNMASK01 changes protected pages. All use the notes frame and UID. TNPOLI01 returns revision at 20, active flag at 24, page mask at 25 (engine, logging, notes), salt at 26, name at 42, contact at 106, session flag at 234 and challenge at 235. Only setup requests carry key material at 234. Engine and logging are desktop-only pages. The firmware enforces the notes bit for both reads and writes. No RPM control, calibration file lock or communication lock.

## Rev limit bench model

config/rev_limit.c is checked on Cortex-M4 and tested on the host. It is intentionally excluded from app.bin. No live cut, protection, hardware input or actuator output. Pass a local Tunuino bench record to rev_decode then feed synthetic rev_sample values to rev_simulate with zero-initialized state. Discard output on false. The record is TNREV001 followed by 40 signed little-endian 32-bit values in header enum order. Enrichment uses tenths of a percent, gains thousandths, prediction factor milliseconds. Axes: coolant °C, throttle %, speed km/h. Model defaults and controller equations are illustrative. Cut pattern is metadata only, no event scheduling.

## Boost cut bench model

config/boost_cut.c is a host simulation, compiled separately for Cortex-M4. No USB transfer, live protection or actuator access. Decode the local TNBC0001 file (38 signed little-endian 32-bit values in boost_cut.h order) with boost_decode. Use a zeroed boost_state per calibration. Pass synthetic measurements in tenths of kPa, percent, degrees C and RPM, with elapsed milliseconds. Discard invalid results. Table axes are ethanol, coolant, TPS or RPM (0–3), increasing in storage, with 5 columns and 4 rows, lowest row first. The model clamps at the edges and interpolates inside. A continuous exceedance trips the selected simulated cut. Release assumes recovered pressure plus TPS below threshold or, if enabled, a TPS drop in percentage points since trip. These are bench assumptions, not verified controller internals.

## Lean power cut bench model

config/lean_cut.c is a host simulation excluded from app.bin. No live engine protection. Decode TNLC0001 (13 signed little-endian 32-bit fields in lean_cut.h order). Use tenths of kPa and TPS percent, whole RPM, thousandths of lambda and elapsed milliseconds. Start with zeroed state per calibration. Supply synthetic target lambda in table mode. Connected and valid masks use one bit per simulated sensor slot. Discard results on false. The bench assumes strict thresholds and independent continuous timers, with both delays measured from onset. An unavailable channel loses its timer. Release requires the qualifying event to end, all connected readings to be available, and either TPS below the fixed threshold or the configured drop in percentage points since the first simulated cut. These assumptions have not been verified against a physical controller.

## Proteus F4 EGT capability

Native EGT power cut is unavailable. External analog amplifiers are separate warning sources. The isolated config/egt.c model requires a caller-supplied transfer curve in ascending millivolts and tenths of a degree Celsius. Supply the actual amplifier specification and validity status, including sensor faults. No default calibration or channel assignment is provided. Out-of-range samples, missing curves and invalid readings cannot produce a valid peak for that source. This helper has no ADC, CAN, USB, warning or output driver and is excluded from app.bin.

## Warning levels

Bench only, no physical warning light. TNWN0001 contains seven signed little-endian 32-bit thresholds in order: RPM, tenths of kPa, tenths of °C (coolant), thousandths of lambda deviation, tenths of injector duty %, whole °C (exhaust), hundredths of volts. Samples use those units except external calibrated EGT readings in tenths of °C. Validity bits correspond to channel indices; EGT validity comes from the external readings. Use strict exceedance. Lambda requires a valid positive target, MAP above 90 kPa and RPM above 1200. EGT requires running state. The lamp request is the OR of current warnings. Missing data does not establish safe operation.

## Read-only USB diagnostics (since 0.1.6)

On an isolated unloaded board, close other serial clients and run
`python tools/bench_status.py COM5` with pyserial installed and the actual
application port. No update, reset, or output command is sent.
The existing identity and TNINFO01 layouts remain unchanged.

TNSTAT01 uses the same length and CRC framing. The 32-byte body contains
TNSTAT01, three big-endian uint32 values and the 12-byte UID. Values are
milliseconds since application start, valid identity/info/status requests
(including this one), and bad CRCs for recognised headers of those queries plus TNCORE01. All wrap modulo 2^32 and reset on application restart, not USB
reconnection. These are communication diagnostics, not engine state.

## Firmware 0.1.7 core checks

TNCORE01 returns the eight-byte command, big-endian uint32 required mask,
passed mask, uptime in ms and UID. Bits 0 to 5 cover derived piston angles,
duplicate firing order rejection, curve lookup, bilinear lookup, boundary
clamping and rejection of an invalid cell count. The status client checks
the result since 0.1.7. This does not measure sensors or validate wiring.

Maps use signed integer units supplied by the caller, ascending axes of
1 to 32 entries and row-major cells from lowest Y. Clamp outside endpoints.
Round each X interpolation then Y to the nearest integer, ties towards the
second point. One Y point represents a curve. This is not a calibration
file format. No live engine control or calibration writes are enabled.

## Proteus 0.7 input capture (0.1.8)

See [connector and ADC audit](inputs/pinout.md). Application only.
The bench client reports raw values. These are not calibrated engine data.
No actuation. Hardware validation is pending.

## 0.1.9 sensor processing (bench only)

Read raw TNINPUT pages as before. The separate calibrated snapshot uses
TNCAL000 through TNCAL005. Query in order within 500 ms, one client.
Same 8-byte echo, uint32 scan timestamp and uint32 validity mask as raw
pages, but bits 0..18 now mean AV1..11, AT1..4, VBAT, KN1, KN2, BARO.
Each of pages 0..4 carries four signed big-endian int32 slots. Slot 19
is a fault mask (1 PG1 low, 2 PG2 low, 4 levels unavailable). Page 5
holds four uint32 masks in order: missing, low, high, bad profile.
Ignore values without validity bits. Missing includes sensor supply faults.
Use tools/bench_status.py with the matching build. No live control.

Stock units and assumptions (not measured calibration):
* AV and battery in mV using nominal 3300 mV reference and 1.56/9.2 dividers.
  Knock in ADC pin mV, no filtering or knock inference.
* AT in ohms with 2700 ohm pull-up and nominal 5000 mV sensor supply 1.
  At or below 5 mV and at or above 4995 mV mark electrical extremes.
  These bench thresholds are not proof of a wiring short or open circuit.
* BARO in Pa. Digital and VR levels remain raw. Zero AV can be valid.
* Each valid scan applies a first-order filter with weight dt/(dt+tau).
  Nominal tau in ms: AV 20, AT 200, VBAT and BARO 100. A missing or
  out-of-domain sample invalidates immediately. Restart on recovery or
  gaps over 500 ms. There is no engine protection or output response.
* For a known transducer, set board_profiles in inputs/calibration.c
  at build time with 2..32 ascending electrical breakpoints and matching
  signed output values, declared rail and time constant. Use measured
  calibration data. Update client labels if units change. Out-of-domain
  inputs are rejected. No specific engine sensor curves are assumed.

## 0.1.19 Passive Trigger/Home diagnostics

[Multitooth diagnostics](inputs/multitooth.md) and [108 earlier diagnostic profiles and persistent TDC configuration](inputs/patterns.md). Passive only. Default D1 monitor unchanged.

## 0.1.10 Trigger/Home input diagnostics

See [pin assignment and decoder coverage](inputs/trigger.md).
The default is D1 edge monitoring, Home off, no wheel assumed.
No fuel, ignition, running indication or actuator control.

## 0.1.20 Adaptive extra tooth diagnostics
TNTR profiles 144 Generic 3+1 before, 145 Lotus 6+1 after, 146 Yamaha 4+1 after and 147 Yamaha 4+1 before. Conditioned primary edges only. Infer the split from a full revolution and require a second matching revolution. Accept short intervals from 5 to 40 percent of one pitch. These are engineering guards, not manufacturer specifications. Reference is the regular tooth adjacent to the split, not calibrated TDC. No Home, engine phase or actuation. Synthetic tests only.

## 0.1.21 Passive F11 profiles
Mira 3 cylinder uses TNTR 6 (rusEFI TT_DAIHATSU_3_CYL). Mira JB uses 148 with the long then short split observed in MTune logger 1167. Accept 24-32% short fraction as a diagnostic filter, distinct from rusEFI 81. Both use a single conditioned cam train on the primary input. Phase means repeating 720 degree index only. 6G75 uses 142 for crank only (logger 1574), no VVT inference. Renix bipolar 149 reuses 44 after VR conditioning (logger 1034), requires VR1 or VR2 plus one separate Home per 720 degrees. No analog polarity detection. No TDC calibration inferred. Synthetic checks only.

## 0.1.22 Passive logger diagnostics
150 MX5 NB old uses the legacy 100/80 model and rusEFI 43 cam. Do not transfer the new model TDC offset. 151 Renix 66 and 152 early EJ25 require one Home per 720 degrees. Interval templates normalized from MTune loggers 0945 and 1578 are approximate timing ratios, not measured tooth angles. They deliberately differ from rusEFI 45/93 and 94. 153 Rover V8 uses the short then long 8+1 split in logger 0605 (experimental short fraction 10-20 percent), crank only. All references are relative, synthetic tests only, no absolute phase or TDC validation.

## 0.1.23 Primary-only diagnostics
TNTR 154 Jeep YJ uses VR rising, two groups of four edges per turn (MTune logger 2065). 23/23/23/111 is a normalized timing estimate, not the rusEFI 40 geometry or calibrated tooth angles. 155 OM501 uses 35 normal gaps and two half gaps (diagram 1722), no 12+1 cam recognition. 156 accepts the 16-edge repeating group of logger 0927 (rusEFI 61 QR25 only, not asymmetric 84). 157 uses the VQ35 repeating 10-edge group from rusEFI 58. All reject Home assignments. Only OM501 has a unique crank index. The others report RPM without sync. No 720 degree phase, TDC calibration or physical validation.

## 0.1.24 Primary signal diagnostics
158/159 Mitsubishi 4/2: MTune scope 0245 shows about 44% high over 180 degrees. 159 assumes electrical inversion of the primary only. 160 6G72: scope 1576 shows about 42% high over 120 degrees. Both edges required for these RPM-only templates. 161 VQ30DE: scope 1434 and logger 1436 show a 3+1 short-long split. Accept 6-13% of a pitch for the short gap and learn its timing. These are engineering estimates, not factory angle specifications. No Home input, absolute phase or TDC validation. The rusEFI cam-only references 34, 79 and 60 are not substituted for the primary signal.

## 0.1.25 Passive GM and Suzuki signal checks
162 LS 24x requires one rising Home per 720 degrees; 163 checks the crank only, without decoding arbitrary cams. Both select the rising-edge sequence of rusEFI 27 or 74 and freeze the choice until sync loss. No fast partial sync. 164 LT5 uses an experimental 8/37 degree split inferred from diagram 0984; 165 GSX1400 uses a near-midpoint split from the MTune scope. Both 8+1 templates are primary only. No absolute phase or TDC validation. Synthetic tests only.

## 0.1.26 Passive trigger diagnostics
166 1KRVET uses rusEFI 23 crank (Swift logger 1165) and an estimated 3+1 cam sequence (logger 1689). 167 DSM/ECC tests only rusEFI 2 rising crank intervals, no mirrored cam inference. 168 K20Z4 tests the documented 12+1 and 4+1 counts with candidate rusEFI 46/67 angles. 169 K6A-YH6 assumes one seven-pulse train per cam rotation on the primary input (MTune 2011/2012); timing ratios are estimates, distinct from rusEFI 50. Relative cycle detection only. No absolute phase or TDC validation. Synthetic tests only.

## 0.1.27 Experimental primary diagnostics
170 Hemi/SRT: test the normalized spacing of rusEFI NGC 30 over a crank turn (MTune 36-2-2). This 360 degree interpretation is a hypothesis; it does not assert cam phase or accept the 31-edge Neon 32 sequence. 171 Viper Gen 1 and 2: shared rusEFI 96 timing candidate, RPM only. MTune's different cam wheels are not decoded. 172 GM LT1 low-resolution track only on primary, both edges (rusEFI 99). No 360 slot input or Nissan CAS V3 filtering. 173 Suzuki G13B: candidate five-pulse cam pattern from rusEFI 66, not validated on the modified wheel shown in MTune. All four IDs reject Home and require firmware 0.1.27. Relative indices only. Synthetic tests, no TDC or physical validation.

## 0.1.28 Passive relative phase diagnostics
174 Lotus 6+1 and 175 GSX1400 8+1 expect one Home rising edge per 720 crank degrees. Lotus single Home is documented; GSX cadence is a hypothesis from a short scope capture. 176 VQ30DE pairs 3+1 with rusEFI 60 (21 pulses). 177 VQ35DE pairs rusEFI 58 with 59 (six pulses), not verified for VR38DETT. Require two complete markers at the same crank slot, reject missing or malformed trains. No VVT tracking, cylinder identification, TDC calibration or actuator scheduling. Synthetic tests only. Original primary-only IDs remain available.

## 0.1.29 Relative phase candidates
178 Jeep YJ uses the existing estimated crank geometry on VR1/VR2 and one falling digital Home per 720 degrees (D1-D6). 179 OM501 expects 12+1 cam with estimated 20/40 degree split from MTune scope 1721. 180/181 Mitsubishi 4/2 use both edges of rusEFI 34 on Home; only the primary is inverted for 181. 182 6G72 uses rusEFI 79 as a candidate, not an exact match to the MTune scope. These diagnostics require two matching markers. No absolute phase, cylinder identification, TDC calibration or output scheduling. Synthetic tests only.

## 0.1.30 Passive paired diagnostics
183 3A92: four cam intervals per 720 degrees estimated from MTune scope 2016, using the relative spacing of rusEFI 62, not its repeating 360 degree timing. 184 6G75: seven intervals from logger 1580, distinct from rusEFI 97. Both retain crank 142. 185 Tiida: ten Home intervals estimated from logger 0926 and symmetric crank from 0927 (rusEFI 61). No claim for asymmetric HR or other QR variants. Rising edges only. Require two complete markers in the same slot. Reject late, missing and malformed Home, no VVT tracking. Relative phase only, no cylinder or TDC validation. No actuator scheduling. Synthetic tests only.

## 0.1.31 Viper Gen 1 passive phase candidate
186 uses rusEFI 96 rising crank edges (180 degree repeat) and a digital D1-D6 falling Home as seen in MTune clip0772. One falling edge per 720 degrees is a hypothesis, absent from the rusEFI crank-only reference. Two markers 12 crank slots apart are required. No Gen 2 assumption, TDC, cylinder identification or outputs. Synthetic tests only.

## 0.1.32 Edge and diagnostic reference checks
Single-edge defaults are shared by capture and synthetic inputs. Reject inconsistent sampled levels for 125 CBR1000RR, 178 Jeep YJ and 186 Viper Gen 1 (rising primary, falling Home), and 39/65 Ford PIP (rising primary). CBR reference is the first primary after the close Home pair. Ford uses the rising edge after the short interval as relative zero per rusEFI 39/65. Viper remains experimental. On a confirmed independent Home marker report the actual primary index immediately. No cylinder/TDC offset inferred. EZ30 unchanged: MTune falling vs rusEFI logical rising requires a conditioned signal capture.

## 0.1.33 F11 primary diagnostics
MTune logger / rusEFI interval geometry: 187 Catalyst 2255 / 85 (VR only), 188 EVO X 0479 / 70, 189 QG18 1418 / 101 (17 pulses per 180 degrees, speed only), 190 K12B 1038 / 100 (digital falling per 1040), 191 M15A/KF-VE 1165 / 23. Rising logical input except K12B. Geometry reuse only, no donor TDC offsets, no Home, cam phase or outputs. No physical validation.

## 0.1.34 Passive edge checks
One per-channel edge mask drives EXTI and validation of sampled levels. Opposite levels on single-edge channels discard sync. Dual-edge templates retain their event order. Mercury BBC 60-1x6 rejects Home in the last, doubled interval of each 60 degree group (MTune Mercury BBC); zero remains the first tooth after the gap preceding Home. No physical polarity, cylinder or TDC inferred from logical edges. No outputs.

## 0.1.35 Passive cylinder reference
TNCYGET1 uses the exact selected and loaded TDC record. With bench_status.py use --use-saved-tdc --stroke 4 --firing-order 1 3 4 2 only for that example order. For uneven spacing specify --tdc-cdeg in event order, absolute hundredths from cylinder 1. No rotary support. Four strokes require phase. Reports the previous (inclusive) and next configured compression TDC at the last edge, never a measured cylinder identity or a scheduled output. Requires independently verified cylinder 1 and phase. No change to saved layout.

## 0.1.36 Diagnostic recovery
Repeated edges on one input within 20 us discard tracking. Generic wheels still ignore one isolated glitch per interval. Counters survive loss, position and phase do not. Discard pending events on capture overrun. Synthetic fixtures exercise fresh acquisition after timeout, duplicate edges and overflow. No ignition or injection outputs. Hardware validation pending.

### Passive cycle preview (0.1.37)
Add `--schedule-json inputs.json` to a bench_status.py query with
`--use-saved-tdc`, `--stroke` and `--firing-order`. See the synthetic cfg in test.py.
Supply integer inputs and ascending RPM and absolute MAP (Pa) axes up to 8x8.
Flatten maps by increasing MAP, RPM varying fastest. VE and lambda use 1000 for unity.
Advance and injection reference are centidegrees before compression TDC.
Reference start/center/end applies to the whole electrical pulse including dead time.
Events are (microseconds from last edge, cylinder, action). Ends may cross the cycle.
Fixed RPM, ideal dry air and one injector per cylinder. Only trigger position and RPM
come from the board. No GPIO, timer actuation, persistent maps or live corrections.

### TIM2 interrupt test (0.1.38)
Add --timer-test to the schedule query to request one virtual cycle.
TIM2 CC1 uses the same 1 MHz counter as crank capture. No GPIO is driven.
Passed or imminent starts (within 100 us) move with their ends to the next cycle.
The schedule uses a fixed RPM snapshot. Polling reports executed events and
maximum observed lateness in us. A delay over 100 us aborts the virtual run.
Decoder faults cancel on capture polling, EXTI overflows cancel in the ISR.
This is not a continuous engine controller. Timing on silicon remains unverified.

### Continuous virtual timing (0.1.39)
--continuous-test with --schedule-json exercises TIM2 for five seconds.
Each accepted primary timestamp refreshes the angular prediction. A pending
injector close retains its original width. A pending spark can move earlier,
never later than the initial dwell deadline. Diagnostic limits only:
100 us commitment window and lateness cutoff, 20 ms tooth timeout,
500 ms USB status lease. No automatic restart. Simulated MAP, IAT and maps.
The pin map follows rusEFI proteus_meta.h. Physical outputs are unbound,
with no pin initialization and no USB arming path. Not for running an engine.

### Proteus F427 v0.7 output audit (0.1.40)
The distributed application only observes the 24 MCU pads at startup and on
timer status requests. Continuous-test polling reports mcu_high and
mcu_seen_high (sampled since reset). These are not measurements of J102,
pulse capture, current sensing or proof of a safe harness. PB4 can be owned by debug.
The isolated GPIO fixture routines are exercised only by the register model.
No simulated fuel or spark event drives a pin.

|Channel|1|2|3|4|5|6|7|8|9|10|11|12|
|---|---|---|---|---|---|---|---|---|---|---|---|---|
|LS MCU|PD7|PG9|PG10|PG11|PG12|PG13|PG14|PB4|PB5|PB6|PB7|PB8|
|J102 LS|3|15|4|16|5|6|7|19|8|20|9|21|
|IGN MCU|PD4|PD3|PC9|PC8|PC7|PG8|PG7|PG6|PG5|PG4|PG3|PG2|
|J102 IGN|35|34|22|33|32|31|30|29|28|27|26|25|

Checked against Tunuino/proteus 383558bf7ca1c53ad8bbd8fdc9dd3a4187013c46
(PCB, MCU symbols, export/v0.7 BOMs) and rusEFI proteus_meta.h.
VNLD5160TR-E sinks on high input, with thermal auto-restart. Its status pins
are not routed to MCU feedback in this design. MIC4427 is non-inverting on
5 V. IGN is a logic signal, not a coil primary driver. A falling edge can fire
an ignition module even during shutdown. Verify exact assembled components,
harness, load ratings, polarity, independent power inhibit and maximum pulse
protection on an isolated bench before considering any actuator binding.

### Read default cylinder wiring (0.1.41)
python tools/bench_status.py COM5 --output-map 4

Replace COM5 and 4 with the port and cylinder count (1..12).
This reads the factory route subset without changing the engine or timer.
Cylinder n uses LSn and IGNn. Firing order changes event timing only.
No stored harness, output enable, firing order or physical assignment is inferred.

### Persistent Output Config (0.1.42)
TNOCGET1 / TNOCPUT1 use the locked, UID-bound notes transport. TNOCLIN1
returns the shared revision and OC01 with the catalog digest and 56 IDs.
TDC and Output Config share sectors 6/7 and one revision. Each operation
merges the other section before committing. No new flash sectors are erased.
Older firmware can discard the output section when rewriting TDC.
Assignments are stored only. GPIO and simulated diagnostic plans remain independent.

### Output Modes (0.1.43)
TNOMGET1 reads the fixed OM01 profile and committed flag. TNOMPUT1
accepts only the exact v0.7 profile while idle and unlocked. Saving Output
Config also records OM01 in the same transaction. Readback is metadata,
not electrical measurement. No GPIO, bridge or driver programming.
Firmware 0.1.42 can discard OM01 when rewriting Output Config.

### Alternator settings (0.1.44)
TNALGET1 / TNALPUT1 share the protected journal and revision with TDC/OC/OM.
AL01 flags: enable, inverted, voltage table, duty table. Then LE uint16 fields:
centivolts, Hz, P and I in tenths, min/max in tenths of a percent. Both maps
include dimensions, freeze, UTF8 axis names, signed int64 millionths, lock
bits and uint16 cells. Shared 1915 byte budget. No PWM or GPIO actuation.
Older firmware can discard these settings when writing the same journal.

### Sensor-driven schedule calculation (0.1.45)
The existing bench_status.py --schedule-json path now accepts a sensors object.
Remove map_pa, iat_kelvin, dead_us and dwell_us together. Specify map_av
(1..11), iat_at (1..4), map_rail (0 independent, 1 or 2 monitored) and four
curves of 2..16 integer pairs with increasing electrical inputs:
map_mv_pa (mV to absolute Pa), iat_ohm_mk (ohm to millikelvin),
dead_mv_us and dwell_mv_us (battery mV to microseconds). Use measured
calibrations for the installed hardware. No barometer fallback. Filtered
samples older than 500 ms or outside the supplied curves invalidate the plan.
Engine/order/TDC and the shared ascending rpm_axis and map_axis_pa are
required as before. Supply row-major ve_milli (1000 = 100%), lambda_milli
and advance_cdeg (positive BTDC), up to 8x8, low pressure first.
The SD01 extension starts at byte 972 of the request body, byte 139 is 1.
The controller refreshes electrical inputs on each accepted primary tooth
in continuous-test. Volatile maps only. No PC tune import, closed-loop
correction, autonomous operation or physical actuation. Validate off-engine.

### Independent maps (0.1.47)
--schedule-json now supports 1..20 RPM columns and 1..20 absolute pressure rows
for each map. Keep the existing shared axes format or replace the top-level
axes and arrays with a maps object keyed by ve_milli, lambda_milli and
advance_cdeg. Each contains rpm_axis, map_axis_pa and values (row-major,
lowest pressure first). No downsampling. Small shared tables still use the
legacy frame. TNMAPUT1 uploads 2000-byte chunks in order, big-endian size,
offset and whole-bank CRC32 after UID. All three tables are verified before
lookup. Bit 1 of byte 139 selects that CRC at byte 140. RAM only. Upload
is refused during a timer run. Disconnect or incomplete replacement
invalidates the bank. No change to physical output state or flash layout.

### Persistent main maps (0.1.48)
TNTMGET1 / TNTMPUT1 read or commit one main table (0 VE, 1 lambda, 2 spark).
The little-endian revision at 20 is shared with TDC/OC/OM/AL. Byte 24 selects
the map. At 25: big-endian 32-bit nx, ny, RPM axis, Pa axis and cells in
ascending pressure order (VE and lambda thousandths, advance centidegrees).
Three CRC-protected map records precede each configuration commit in sectors
6/7 after the first map save. Do not downgrade: older firmware cannot read
this journal. Back up before upgrading. No new sectors used. To calculate
with all three committed maps, replace the axes and values in schedule JSON
with "stored_maps": true. Missing maps reject the request. This does not
enable autonomous engine operation or physical outputs.

### AutoTune telemetry (0.1.49)
TNATGET1 / TNATLIN1 is read-only. Returns 11 BE words after the UID:
sample time ms, inhibition reason, rpm, absolute Pa, measured and target
lambda in thousandths, fuel multiplier (1000 neutral), ascending row,
column, VE thousandths, CRC of the unpadded primary VE record.
autotune_feedback is the internal boundary for synchronized, calibrated
engine feedback. No controller, MAP calibration or physical fueling loop
is assumed. This build has no hardware producer and returns inhibited.
No diagnostic or USB command injects measurements. No automatic flash writes.

### External analog wideband and absolute MAP (0.1.50)
Use tools/bench_status.py PORT --wb-status. Status bits 1 MAP invalid,
2 lambda invalid, 4 configuration absent. No default calibration. Use
--wb-save FILE.json for a UID-checked commit and readback. Required fields:
uid (24 hex characters), map_av and lambda_av (distinct 1..11), map_rail
(0 independent, 1 or 2 monitored), map_mv_pa and lambda_mv_milli.
Each curve has 2..15 [millivolts, value] pairs ordered by increasing
input and strictly monotonic output, absolute Pa and lambda times 1000.
Use the external controller's transfer data and exclude fault voltages.
Endpoints at 0 and 5000 mV may define a curve but readings at the rails
are rejected. A valid analog range alone cannot establish controller readiness.
Stored MAP takes precedence for SD01 with matching MAP input and rail.
Calibration occupies bytes 1768..2023 of the ignition journal page and is
excluded from map transfers. Older firmware may lose this calibration.
TNWBGET1 / TNWBPUT1 return TNWBLIN1, revision, 256 bytes WB01, then
BE sample ms, status, absolute Pa and lambda thousandths.
No CAN decoder or direct LSU driver. AutoTune requires actual engine feedback
including controller ready, warm state, cuts, acceleration and trim. The
virtual scheduler never asserts these. No physical output enable.

### Live WB01 (0.1.51)
TNATLIN1 retains all 11 AutoTune words. Body offset 64 contains WBL1,
then BE sample ms, invalid flags (1 MAP, 2 lambda, 4 unconfigured),
absolute Pa and lambda thousandths from RAM. Display independently of
tuning eligibility. Never use display data as permission to learn VE.

### Engine state (0.1.52)
After startup, USB reset or map edits, restore the committed set on the
main loop outside timer diagnostics. TNATLIN1 offset 84: ENG1, then BE
RPM, loss counter, flags (1 tracking, 2 progressing, 4 applied feedback,
8 stored maps). Motion needs fresh advancing phased teeth without faults.
Only the local output controller may call autotune_applied after capture,
with current ADC stamp and edge, actual trim and complete cycle flags.
No USB command or virtual schedule supplies these. The bench target has
no physical controller yet and never authorizes VE learning.

### Session map synchronization (0.1.53)
TNSMSET1 stages one validated main map using TNTMPUT1 layout and the
current flash revision. TNRMLIN1 means RAM only. TNSMSAV1 requires an
identical staged map and returns TNRMLIN1 while rotating. TNTMLIN1 means
stored; verify with TNTMGET1. USB reset drops volatile overrides.
Only complete valid sets feed the calculation. Physical outputs unchanged.

### Configuration records (0.1.54)
Unrecognized legacy slots in sectors 6 and 7 no longer invalidate every
read. Never erase these sectors when foreign slots exist in them. Append
only after the last occupied slot, prefer a clean sector, reject full
protected storage. Damaged commits, invalid CRC and incomplete bundles
remain errors. No changes to lock policy or note storage.

### Engine and sensors (0.1.55)
TNESGET1 / TNESSET1 / TNESSAV1 use the map envelope with id 3 (ES01)
or 4 (WB01). Stage only at rest. ES01 occupies 256 bytes from byte 1768
of the VE record. Older firmware may discard ES01 on map edits.
ES01 bytes 4..66 hold the cylinder plan, 68 and 72 BE cc and crank rpm.
Three 60-byte blocks at 76, 136 and 196 carry CLT, IAT and TPS: pin
(0 off, 12..15 AT1..4 or 1..11 AV1..11), count 2..7, two zeroes, then
BE pairs (ohms or mV, signed tenths of °C or percent). No extrapolation.
TNATLIN1 offset 100: ES01, valid mask and three signed tenths values.
No rotary engine support or physical output activation.

### 0.1.56 — Diagnostics
TNIOSIM1 / TNIORAM1 executes a finite, serialized TIM2 simulation only. Requires saved ES01 and stationary input. 1–50 events/s, 1–15000 us, single or one second (at least one full ordered cycle). No physical outputs or flash writes.

### 0.1.57 — passive electrical checks
python tools/bench_status.py COM11 --output-check

Read-only TNIOCHK1 on the application port. Reports sampled battery voltage, trigger activity, timer use, engine profile presence, pending changes and 24 input levels. Non-input includes alternate functions such as debug. Seen-high is sampled since boot, not edge capture. No readback of current, external ignition polarity, driver health or connector voltage. No output enable. A low MCU level cannot certify a safe harness. Confirm board assembly and external module specifications and independently measure startup, reset, idle, pulse cutoff and loss of communication on an isolated fixture before connecting loads.

### 0.1.58 — isolated, unloaded bench only
TNFXARM1 and TNFXONE1 are separate from simulations. One physical nominal 100 us high MCU pulse per confirmation, one default LS or IGN pin by physical number, not firing order or user assignment. The ticket expires after 1.5 s. A 2 s cooldown, 11–14.5 V measured supply, idle trigger, input mode and no sampled high are required. No debugger. No automatic retry. A missing ACK can mean a pulse already occurred. The MCU cannot detect attached actuators, actual J102 voltage, a short circuit or current. Software timing is not independent hardware protection. Disconnect vehicle harness, fuel and ignition power and all loads before powering the isolated board. Use independent power isolation and suitable measurement equipment. No engine control or continuous physical output.

### 0.1.59 — host-paced unloaded bench sequence
TNFXSEQ1 validates a unique list of physical channels and J102 cavities. TNFXNXT1 consumes one ticket per 100 us pulse, checks the next pin, applies a 2 second minimum gap and rotates the ticket. No autonomous repeat. Stop issuing steps to stop immediately after any in-flight shot. TNFXOFF1 or USB reset clears the list. Tickets expire after 12.5 seconds. Same electrical isolation requirements as 0.1.58. No engine actuator binding.

### 0.1.60 — isolate bench and engine
Cancel an unloaded session on observed motion or supply faults even between steps. Separate engine GPIO backend with active-high route mask, per-pin pulse and recovery limits and external interlock check. Register tests only. No qualified binding is installed, no command claims engine GPIO. The continuous crank scheduler remains diagnostic only. Software checks cannot replace independent pulse cutoff, a verified TDC, loaded measurements and confirmation of each driver and harness.
