# Trigger inventory and passive crank profiles

MTune 1.162.1 disconnected F11: [full lists](trigger.md#decs) verified against the installed selectors (110 Trigger, 87 Home, 8 Multitooth). Includes generic choices, development slots and aliases. These are separate namespaces. Never use an MTune index as a profile ID.

rusEFI [definitions](https://github.com/rusefi/rusefi/blob/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/firmware/config/triggers.yaml), [dispatch](https://github.com/rusefi/rusefi/blob/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/firmware/controllers/trigger/decoders/trigger_structure.cpp), [generated signals](https://github.com/rusefi/rusefi/blob/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/unit_tests/triggers.txt). 102 dispatch labels, 103 signal records. TT_TOOTHED_WHEEL is parameterized. TT_CUSTOM_1/2 appear in the report only relative to the switch. TT_UNUSED_96 is reserved. The inventory includes cam/VVT and test shapes, not just production crank wheels.

## 0.1.14 — additional reference patterns and persistent TDC

These are independent diagnostic implementations. The names identify the
published signal layouts, not equivalence to MTune code or factory timing.

- 121 MERCURY_BBC. [60-1x6](https://www.maxxecu.com/webhelp/trigger_system-mercury_marine_bbc.html).
  Six repeated 60° sectors. Sector speed only without a single distributor
  reference per 720°. Keep Home outside the missing gap.
- 122 VOLVO_DJET_4 and 123 VOLVO_DJET_6. [D-Jet 123](https://www.maxxecu.com/webhelp/trigger_system-volvo_d_jet_123.html).
  Two falling-edge channels, grouped 2+2 or 3+3. Assumes uniform spacing.
  Reference is the first primary edge after the secondary group.
- 124 AUDI_5. [Five-cylinder](https://www.maxxecu.com/webhelp/trigger_system-audi_5_cylinder.html).
  TNAD then primary VR, index VR, digital cam source and zero. Explicitly
  select --trigger, --home and --cam-input. Rising edges assumed. 135 pulses
  per index and 270 per cam. Reference is first primary edge after index.
  Simultaneous lines or insufficient timing separation can prevent acquisition.

### Storage

Isolated stopped bench only. No loads. Back up flash first. Sectors 6 and 7
(0x08040000–0x0807FFFF) are now reserved. No writes on boot or normal reads.
Single latest calibration per device. A different save replaces the previous
selection. The loader only updates sectors 2–4. A mass erase destroys calibration.
The board always starts in monitor mode. Select the same wheel and pins explicitly.

With tools/bench_status.py PORT and the normal wheel arguments, add
--first-tooth-btdc DEGREES [--flip-cycle] --save-tdc to commit and verify.
Use --use-saved-tdc instead of the angle arguments on a subsequent connection.
No automatic activation. A locked device must already be unlocked in the same
session. The CLI has no unlock workflow. Never write during signal acquisition.
Operations may stall USB and capture. Power interruption may require recovery.

TNTDGET1 and TNTDPUT1 use the note frame with device UID and little-endian
revision. Payload is the 8-byte accepted selector, big-endian tenths BTDC,
flip byte, format byte 1, remaining bytes zero. GET loads the cached record.
TNTD with offset 65535 and remaining bytes zero uses a matching cached record.
The flash journal uses a separate magic and CRC, commits validity last and
rejects stale revisions and unrecognized records. Tests simulate flash; no
physical power interruption, shaft timing or hardware validation performed.

## 0.1.13 — diagnostic TDC reference

[Trigger settings reference](https://maxxecu.com/webhelp/settings-inputs-triggers.html).
The F11 labels alone do not specify physical tooth placement. These additions
describe signal geometry, not verified vehicle matches. All use rising edges.

ID | Tool option | Reference
---|---|---
110 | SINGLE_360 | single pulse
111 | SINGLE_720 | single pulse
112 | POLARIS_6_1 | first edge after double interval
113 | PLUS_3_BEFORE | 3 equally spaced crank teeth plus one, reference at adjacent regular tooth
114 | PLUS_4_BEFORE | 4 equally spaced crank teeth plus one, reference at adjacent regular tooth
115 | PLUS_4_AFTER | 4 equally spaced crank teeth plus one, reference at adjacent regular tooth
116 | PLUS_6_AFTER | 6 equally spaced crank teeth plus one, reference at adjacent regular tooth
117 | PLUS_8_BEFORE | 8 equally spaced crank teeth plus one, reference at adjacent regular tooth
118 | PLUS_8_AFTER | 8 equally spaced crank teeth plus one, reference at adjacent regular tooth
119 | PLUS_36_BEFORE | 36 equally spaced crank teeth plus one, reference at adjacent regular tooth
120 | PLUS_36_AFTER | 36 equally spaced crank teeth plus one, reference at adjacent regular tooth

IDs 110–112 use TNTR. For 113–120 use TNEX, packed secondary (high nibble)
and primary (low nibble), ID, big-endian uint16 extra angle in tenths of a
degree. Supply --extra-angle as positive separation from the named regular
tooth. Symmetric or nearly symmetric splits are rejected. Only SINGLE_720
requires no secondary for cycle recognition. A single pulse cannot identify
its own shaft speed ratio. Do not select by engine name alone.

Use tools/bench_status.py PORT --first-tooth-btdc DEGREES on an already
selected profile or alongside --pattern. No default offset. TNTD takes
big-endian uint16 (0..7199 tenths BTDC), flip byte (0/1), reserved zero.
Reply byte 8 = 0 unavailable, 1 rotation, 2 cycle. Big-endian words from
byte 12: last matched edge tenths ATDC, raw tenths, RPM and two edge counters.
Subtract the supplied angle from the reference-relative edge angle, modulo
360 or 720 degrees; --flip-cycle shifts by 360 only in cycle mode.
This is a per-query diagnostic transform, not saved calibration or interpolation
to current time. For optional Home the reference is the profile origin at or
preceding Home. For generic even wheels it is the first tooth after Home.
For complex signatures use the sequence boundary in wheels.inc, not another
ECU's offset. Actual PMS, shaft identity, phasing and timing remain unverified.

## Firmware 0.1.12

Volatile diagnostic selection only. Boot and remount still monitor D1 without a wheel.
Example: python tools/bench_status.py PORT --pattern GM_7X --trigger D1 --home D2
(D2 is illustrative only). Omit the TT_ prefix. TNTR bytes are primary, secondary
or zero, profile ID, 255. No additional flags. Profile defines edge polarity.
Primary and secondary follow the reference channel order, which can put the cam
on the primary input. Check this before wiring. No physical tests, no automatic
identification, no actuator or VVT control, no calibrated TDC or cylinder index.

- 49 cycle signatures: require two ordered 720 degree sequences. Of these, 13
  require the second input, indicated by true in the second channel column.
  A cam-only signature establishes repetition of the cam pattern; it cannot measure
  cam-to-crank offset. Both-edge patterns use GPIO level at interrupt service.
- 37 crank signatures: optional rising Home. Two pulses in the same interval
  separated by exactly 720 degrees of counted edges establish phase. Missing,
  extra or coincident edges can invalidate lock. Multi-tooth Home codes are
  not interchangeable with this mode. Repeated sectors shorter than 360 degrees
  give RPM without rotation sync until Home establishes the cycle.
- 3 additional profiles do not assert phase. The period field is in microseconds
  per matched sequence (span below), not necessarily per revolution.
- Unselected: 8/9/11/17/18/48/69/73 have unspecified operating mode in the
  report, 20 is a polarity test, 25/35/83 simulation/test/development and
  88/89 custom. Profile 23 retains the earlier explicit crank interpretation.
  MTune-only names have no inferred mapping.

Reference data: selected edge angles from the linked rusEFI signal report rounded
to tenths of a degree. Ordered differences reduced to their repeating span.
Replay fixtures retain absolute positions. Both come from the same reference;
these tests check implementation consistency, not independent engine validation.
Tolerance 1/13 of each expected interval, 20 us minimum separation and 20–500 ms
timeout. Speed variation, VVT motion, interrupt latency and aliasing can produce
missed or incorrect matches. Nissan HR and Suzuki 36-2-2 still share cyclic spacings.

ID | Signal | Mode | Second channel | Sync edge | Diagnostic mode | Span (deg)
---|---|---|---|---|---|---
1 | TT_FORD_ASPIRE | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | cycle | 720
2 | TT_DODGE_NEON_1995 | FOUR_STROKE_CRANK_SENSOR | false | Rise | optional Home | 360
3 | TT_MAZDA_MIATA_NA | FOUR_STROKE_CAM_SENSOR | true | Both | cycle | 720
4 | TT_VVT_FORD_COYOTE | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
5 | TT_GM_7X | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
6 | TT_DAIHATSU_3_CYL | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
7 | TT_MAZDA_SOHC_4 | FOUR_STROKE_CAM_SENSOR | false | Both | no phase | 180
8 | TT_TOOTHED_WHEEL_60_2 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | excluded | —
9 | TT_TOOTHED_WHEEL_36_1 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | excluded | —
10 | TT_MERCEDES_2_SEGMENT | FOUR_STROKE_CRANK_SENSOR | false | Rise | optional Home | 360
11 | TT_NARROW_SINGLE_TOOTH | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | excluded | —
12 | TT_SUBARU_EZ30 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
13 | TT_VVT_MAZDA_SKYACTIV | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
14 | TT_DODGE_NEON_2003_CAM | FOUR_STROKE_CAM_SENSOR | false | Rise | cycle | 720
15 | TT_MAZDA_DOHC_1_4 | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | cycle | 720
16 | TT_ONE_PLUS_ONE | FOUR_STROKE_CAM_SENSOR | true | Rise | cycle | 720
17 | TT_VVT_TOYOTA_3_TOOTH | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | excluded | —
18 | TT_HALF_MOON | FOUR_STROKE_CAM_SENSOR | false | Rise | excluded | —
19 | TT_DODGE_RAM | FOUR_STROKE_CAM_SENSOR | true | Rise | cycle | 720
20 | TT_60_2_WRONG_POLARITY | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | excluded | —
21 | TT_BENELLI_TRE | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
22 | TT_DODGE_STRATUS | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
23 | TT_36_2_2_2 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
24 | TT_NISSAN_SR20VE | FOUR_STROKE_CAM_SENSOR | false | Both | cycle | 720
25 | TT_2JZ_3_34_SIMULATION_ONLY | FOUR_STROKE_CAM_SENSOR | true | Rise | excluded | —
26 | TT_ROVER_K | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
27 | TT_GM_24x_5 | FOUR_STROKE_CRANK_SENSOR | false | Rise | optional Home | 360
28 | TT_HONDA_CBR_600 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
29 | TT_NISSAN_K11 | FOUR_STROKE_CAM_SENSOR | false | Rise | cycle | 720
30 | TT_CHRYSLER_NGC_36_2_2 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
31 | TT_3_1_CAM | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | cycle | 720
32 | TT_DODGE_NEON_2003_CRANK | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
33 | TT_MIATA_VVT | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | optional Home | 180
34 | TT_MITSU_4G63_CAM | FOUR_STROKE_CAM_SENSOR | false | Both | cycle | 720
35 | TT_MAZDA_MIATA_VVT_TEST | FOUR_STROKE_CAM_SENSOR | true | Fall | excluded | —
36 | TT_SUBARU_7_6 | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | cycle | 720
37 | TT_JEEP_18_2_2_2 | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | cycle | 720
38 | TT_12_TOOTH_CRANK | FOUR_STROKE_TWELVE_TIMES_CRANK_SENSOR | false | RiseOnly | optional Home | 30
39 | TT_FORD_TFI_PIP_6 | FOUR_STROKE_CAM_SENSOR | false | Rise | cycle | 720
40 | TT_JEEP_4_CYL | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | cycle | 720
41 | TT_FIAT_IAW_P8 | FOUR_STROKE_CAM_SENSOR | false | Rise | cycle | 720
42 | TT_FORD_ST170 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
43 | TT_VVT_MIATA_NB | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
44 | TT_RENIX_44_2_2 | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | optional Home | 180
45 | TT_RENIX_66_2_2_2 | FOUR_STROKE_THREE_TIMES_CRANK_SENSOR | false | RiseOnly | optional Home | 120
46 | TT_HONDA_K_CRANK_12_1 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
47 | TT_VVT_BOSCH_QUICK_START | FOUR_STROKE_CAM_SENSOR | false | Fall | cycle | 720
48 | TT_TOOTHED_WHEEL_36_2 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | excluded | —
49 | TT_SUBARU_SVX | FOUR_STROKE_CAM_SENSOR | true | Fall | cycle | 720
50 | TT_SUZUKI_K6A | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
51 | TT_VVT_SUBARU_7_WITHOUT_6 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
52 | TT_NISSAN_MR18_CAM_VVT | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
53 | TT_TRI_TACH | FOUR_STROKE_CRANK_SENSOR | false | Rise | optional Home | 360
54 | TT_GM_60_2_2_2 | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | cycle | 720
55 | TT_SKODA_FAVORIT | FOUR_STROKE_CRANK_SENSOR | false | Rise | optional Home | 360
56 | TT_VVT_BARRA_3_PLUS_1 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
57 | TT_KAWA_KX450F | FOUR_STROKE_CRANK_SENSOR | false | Rise | optional Home | 360
58 | TT_NISSAN_VQ35 | FOUR_STROKE_THREE_TIMES_CRANK_SENSOR | false | RiseOnly | optional Home | 120
59 | TT_VVT_NISSAN_VQ35 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
60 | TT_NISSAN_VQ30 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
61 | TT_NISSAN_QR25 | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | optional Home | 180
62 | TT_VVT_MITSUBISHI_3A92 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
63 | TT_SUBARU_SVX_CRANK_1 | FOUR_STROKE_CAM_SENSOR | true | Fall | cycle | 720
64 | TT_SUBARU_SVX_CAM_VVT | FOUR_STROKE_CAM_SENSOR | true | Fall | cycle | 720
65 | TT_FORD_TFI_PIP_8 | FOUR_STROKE_CAM_SENSOR | false | Rise | cycle | 720
66 | TT_SUZUKI_G13B | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
67 | TT_HONDA_K_CAM_4_1 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
68 | TT_NISSAN_MR18_CRANK | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | optional Home | 180
69 | TT_TOOTHED_WHEEL_32_2 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | excluded | —
70 | TT_36_2_1 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
71 | TT_36_2_1_1 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
72 | TT_3_TOOTH_CRANK | FOUR_STROKE_THREE_TIMES_CRANK_SENSOR | false | RiseOnly | optional Home | 120
73 | TT_VVT_TOYOTA_4_1 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | excluded | —
74 | TT_GM_24x_3 | FOUR_STROKE_CRANK_SENSOR | false | Rise | optional Home | 360
75 | TT_60_2_2_F3R | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
76 | TT_MITSU_4G63_CRANK | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | optional Home | 180
77 | TT_60DEG_TOOTH | FOUR_STROKE_CRANK_SENSOR | false | Rise | optional Home | 360
78 | TT_VVT_MITSUBISHI_4G69 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
79 | TT_VVT_MITSU_6G72 | FOUR_STROKE_CAM_SENSOR | false | Both | cycle | 720
80 | TT_6_TOOTH_CRANK | FOUR_STROKE_SIX_TIMES_CRANK_SENSOR | false | RiseOnly | optional Home | 60
81 | TT_DAIHATSU_4_CYL | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
82 | TT_VVT_MAZDA_L | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
83 | TT_DEV | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | excluded | —
84 | TT_NISSAN_HR | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
85 | TT_ARCTIC_CAT | TWO_STROKE | false | Rise | no phase | 360
86 | TT_NISSAN_HR_CAM_IN | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
87 | TT_HONDA_J30A2_24_1_1 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
88 | TT_CUSTOM_1 | FOUR_STROKE_CAM_SENSOR | false | Rise | excluded | —
89 | TT_CUSTOM_2 | FOUR_STROKE_CAM_SENSOR | false | Rise | excluded | —
90 | TT_CHRYSLER_PHASER_v8 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
91 | TT_TOYOTA_3_TOOTH_UZ | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
92 | TT_JEEP_EVD_36_2_2 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
93 | TT_JEEPRENIX_66_2_2_2 | FOUR_STROKE_THREE_TIMES_CRANK_SENSOR | false | RiseOnly | optional Home | 120
94 | TT_SUBARU_7_6_CRANK | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | optional Home | 180
95 | TT_SUZUKI_G16B | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
96 | TT_VIPER_V10_CRANK | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | optional Home | 180
97 | TT_VVT_MITSUBISHI_6G75 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
98 | TT_BMW_VANOS_RELUCTOR | FOUR_STROKE_CAM_SENSOR | false | Fall | no phase | 720
99 | TT_GM_LT1_OPTISPARK_8 | FOUR_STROKE_CAM_SENSOR | false | Both | cycle | 720
100 | TT_SUZUKI_36_2_2 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | optional Home | 360
101 | TT_NISSAN_VK56DE | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | optional Home | 180
102 | TT_NISSAN_VK56DE_CAM | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720
103 | TT_CHRYSLER_PHASER_v6 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | cycle | 720

## 0.1.15

TNEX uses the last uint16 as a count for these IDs only.

- 125 [CBR1000RR](https://www.maxxecu.com/webhelp/trigger_system-honda_cbr1000rr.html). --crank-teeth 6..180, rising primary and falling Home. The first rising tooth after the close pair is zero. Requires separate crank intervals for the three Home edges, short spacing less than half each other spacing and a repeated sequence across 720 degrees. No hardware validation.
- 126 [Mini SPI layout](https://www.maxxecu.com/webhelp/trigger_system-mini_cooper_spi_mk3.html) and 127 [VW TDI layout](https://www.maxxecu.com/webhelp/trigger_system-vw_tdi_60_2_2.html). Experimental 36-1-1 and 60-2-2 geometries. --gap-separation is the measured number of nominal pitches between first teeth following gaps. No factory spacing assumed. Equal half-turn gaps rejected. CLI only.

## 0.1.16

[Full F11 audit](audit-mtune.md). ID 128 ALTERNATING_TRIG_HOME follows the
[dual crank layout](https://www.maxxecu.com/webhelp/trigger_system-alternating_trig_home.html).
TNTR selects two distinct inputs, primary then secondary at 180 degrees.
Rising edges assumed on both. Requires two complete matching rotations.
No cycle phase. Reference zero is the primary edge, not measured TDC.
Explicit selection via --pattern ALTERNATING_TRIG_HOME with --trigger and --home.
The desktop 0.1.292 selector does not yet send this ID.
