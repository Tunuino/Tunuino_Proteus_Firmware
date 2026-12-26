# Proteus F427ZG v0.7 input audit

Design reference, not a harness drawing. Use connector cavity numbers, not
left/right positions. Verify board revision and assembly before wiring.
No physical measurements have been made.

* [v0.7 release BOM and schematic](https://github.com/Tunuino/proteus/tree/383558bf7ca1c53ad8bbd8fdc9dd3a4187013c46/export/v0.7)
* [Connector and MCU netlist](https://github.com/Tunuino/proteus/blob/383558bf7ca1c53ad8bbd8fdc9dd3a4187013c46/proteus.kicad_pcb)
* [U1501 pad names](https://github.com/Tunuino/proteus/blob/383558bf7ca1c53ad8bbd8fdc9dd3a4187013c46/mcu.kicad_sch)
* [rusEFI cross-check](https://github.com/rusefi/rusefi/tree/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/firmware/config/boards/proteus)
* [LPS25HB](https://www.st.com/resource/en/datasheet/lps25hb.pdf)

## J103 white 35

|Signal|Cavity|MCU|U1501 pad|ADC:channel|
|---|---:|---|---:|---|
|AV1|13|PC0|26|1:10|
|AV2|24|PC1|27|1:11|
|AV3|14|PC2|28|1:12|
|AV4|25|PC3|29|1:13|
|AV5|15|PA0|34|1:0|
|AV6|26|PA1|35|1:1|
|AV7|16|PA2|36|1:2|
|AV8|27|PA3|37|1:3|
|AV9|17|PA4|40|1:4|
|AV10|28|PA5|41|1:5|
|AV11|18|PA6|42|1:6|
|AT1|19|PC4|44|1:14|
|AT2|30|PC5|45|1:15|
|AT3|20|PB0|46|1:8|
|AT4|31|PB1|47|1:9|
|Knock 1|34|PF4|14|3:14|
|Knock 2|35|PF5|15|3:15|

AT1–4 have 2.7 kΩ pull-ups to sensor rail 1. AV/AT nominal divider
factor 1.56. Do not infer sensor type from cavity alone. Sensor grounds
1–8, 23, 29. Rail 1 outputs 9/21/32, rail 2 outputs 10/22/33.
11/12 are fused power nets, not ADCs. J102 black 35 has no sensor inputs.

## J101 black 23 and internal channels

|Signal|Cavity|MCU|U1501 pad|
|---|---|---|---|
|Digital 1|10|PC6|96|
|Digital 2|1|PE11|64|
|Digital 3|2|PE12|65|
|Digital 4|3|PE14|67|
|Digital 5|9|PE13|66|
|Digital 6|11|PE15|68|
|VR1 +/−|5/13|PE7|58|
|VR2 +/−|4/12|PE8|59|
|12V_RAW divider|18|PA7 ADC1:7|43|
|Sensor 1 PG|internal|PC15|9|
|Sensor 2 PG|internal|PC14|8|
|Barometer U9|internal|PB10 SCL / PB11 SDA|69/70|
|CAN1 L/H|16/17|PD0 RX / PD1 TX|114/115|
|CAN2 L/H|21/22|PB12 RX / PB13 TX|73/74|

J101 23 is 12V_MR, distinct from 12V_RAW. R1503/R1504 are
82 kΩ/10 kΩ. PG bits are logic levels, not supply voltages.
Digital channels have pull-ups and Schmitt buffers. VR channels are sampled
after MAX9924 conditioning. Do not infer speed, timing or sync from levels.
CAN is listed for reference, not initialised. Knock samples are individual
ADC conversions, not windowed knock measurements.

## Diagnostic protocol

TNINPUT0 latches the last complete sequential scan. Read TNINPUT1 and
TNINPUT2 in order within 500 ms. One client. Standard 32-byte payload,
big-endian. Bytes 0–7 echo command, 8–11 scan completion ms, 12–15 valid mask.
Page 0 carries eight uint16 AV1–8, page 1 AV9–11, AT1–4 and battery.
Page 2 carries two uint16 knock values, uint32 GPIO levels, uint32 U9 raw
pressure (4096 counts/hPa), four reserved bytes. Mask bits 0–17 correspond
to ADC slots in transmission order, 18 to GPIO, 19 to pressure. GPIO bits
0–9 are D1–6, VR1–2 and PG1–2. Invalid ADC is 65535. A valid conversion
does not imply a connected or calibrated sensor. U9 uses address 0x5C and
is checked every 100 ms. Samples expire after 300 ms. The ADC scan is
paced at approximately 10 ms between scans, not suitable for pulse capture.

### Proteus v0.7 bench diagnostics

PG1 (PC15) and PG2 (PC14) are TLS115 power-good signals with 10 kΩ pull-ups to 3V3. LOW indicates a fault. J103 positions 9/21/32 and 10/22/33 carry the respective sensor supplies. PG is a digital status, not a 5 V measurement. LSE or a GPIO mode conflict invalidates the reading. TNIOOBS1 body bytes 52–55 carry PG01, 56–59 independent VBAT mV (big endian), 60 fault bits 0/1 or 4 unknown, 61 ownership bits 0 LSE / 1 GPIO. Bytes 24–27 remain zero on fault.

LS8 is PB4 (NJTRST at reset), active-high driver input, low-side output J102/19. Firmware switches only the undebugged reset configuration to a passive pull-down input. This cannot guarantee levels before application startup. Verify reset and startup externally with loads disconnected.

### Startup clock policy (0.1.63)

KiCad [PSU](https://github.com/Tunuino/proteus/blob/383558bf7ca1c53ad8bbd8fdc9dd3a4187013c46/psu.kicad_sch) and [MCU](https://github.com/Tunuino/proteus/blob/383558bf7ca1c53ad8bbd8fdc9dd3a4187013c46/mcu.kicad_sch) connect U1004/5 pin 4 to PC15/14. The [rusEFI F4 defaults](https://github.com/rusefi/rusefi/blob/master/firmware/hw_layer/ports/stm32/stm32f4/cfg/mcuconf.h) attempt LSE with LSI fallback. Tunuino uses HSE/PLL and SysTick. At startup release unused LSE before reading PG. Preserve an enabled RTC using LSE and any MCO1 selection of LSE. Any remaining LSE ownership keeps PG unknown and the supply interlock active. Never infer 5 V from VBAT.
