# Trigger inventory and passive crank profiles

MTune 1.162.1 disconnected F11: [full lists](trigger.md#decs) verified against the installed selectors (110 Trigger, 87 Home, 8 Multitooth). Includes generic choices, development slots and aliases. These are separate namespaces. Never use an MTune index as a profile ID.

rusEFI [definitions](https://github.com/rusefi/rusefi/blob/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/firmware/config/triggers.yaml), [dispatch](https://github.com/rusefi/rusefi/blob/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/firmware/controllers/trigger/decoders/trigger_structure.cpp), [generated signals](https://github.com/rusefi/rusefi/blob/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/unit_tests/triggers.txt). 102 dispatch labels, 103 signal records. TT_TOOTHED_WHEEL is parameterized. TT_CUSTOM_1/2 appear in the report only relative to the switch. TT_UNUSED_96 is reserved. The inventory includes cam/VVT and test shapes, not just production crank wheels.

## Firmware 0.1.11

Explicit volatile selection via tools/bench_status.py PORT --pattern GM_7X (default input D1). TNTR bytes: primary source, 0, ID, 255. Only profiles marked yes accept this encoding. No automatic detection, no Home, phase, TDC, control or persistent settings. Generic modes unchanged. Derived from primary rising angles repeated at +360 degrees in the signal report. Verify sensor polarity separately. Similar names are not evidence of compatibility.

NISSAN_HR (84) and SUZUKI_36_2_2 (100) have identical cyclic spacings with different starting indexes. Both accept the same rising-edge train. Crank alone cannot distinguish them. Tests require mutual acceptance and rejection of the other shapes.

Two consecutive complete ordered turns required. First turn checked against its own duration, next intervals against previous turn and each complete turn against itself, tolerance 1/13. Rapid speed changes can prevent lock. Wrong shapes can still alias outside the test set. Synthetic tests only, no physical validation.

ID | Signal | Mode | Second channel | Sync edge | Passive profile
---|---|---|---|---|---
1 | TT_FORD_ASPIRE | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | —
2 | TT_DODGE_NEON_1995 | FOUR_STROKE_CRANK_SENSOR | false | Rise | —
3 | TT_MAZDA_MIATA_NA | FOUR_STROKE_CAM_SENSOR | true | Both | —
4 | TT_VVT_FORD_COYOTE | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
5 | TT_GM_7X | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
6 | TT_DAIHATSU_3_CYL | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
7 | TT_MAZDA_SOHC_4 | FOUR_STROKE_CAM_SENSOR | false | Both | —
8 | TT_TOOTHED_WHEEL_60_2 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
9 | TT_TOOTHED_WHEEL_36_1 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
10 | TT_MERCEDES_2_SEGMENT | FOUR_STROKE_CRANK_SENSOR | false | Rise | —
11 | TT_NARROW_SINGLE_TOOTH | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
12 | TT_SUBARU_EZ30 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
13 | TT_VVT_MAZDA_SKYACTIV | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
14 | TT_DODGE_NEON_2003_CAM | FOUR_STROKE_CAM_SENSOR | false | Rise | —
15 | TT_MAZDA_DOHC_1_4 | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | —
16 | TT_ONE_PLUS_ONE | FOUR_STROKE_CAM_SENSOR | true | Rise | —
17 | TT_VVT_TOYOTA_3_TOOTH | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
18 | TT_HALF_MOON | FOUR_STROKE_CAM_SENSOR | false | Rise | —
19 | TT_DODGE_RAM | FOUR_STROKE_CAM_SENSOR | true | Rise | —
20 | TT_60_2_WRONG_POLARITY | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | —
21 | TT_BENELLI_TRE | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | —
22 | TT_DODGE_STRATUS | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
23 | TT_36_2_2_2 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
24 | TT_NISSAN_SR20VE | FOUR_STROKE_CAM_SENSOR | false | Both | —
25 | TT_2JZ_3_34_SIMULATION_ONLY | FOUR_STROKE_CAM_SENSOR | true | Rise | —
26 | TT_ROVER_K | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
27 | TT_GM_24x_5 | FOUR_STROKE_CRANK_SENSOR | false | Rise | —
28 | TT_HONDA_CBR_600 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
29 | TT_NISSAN_K11 | FOUR_STROKE_CAM_SENSOR | false | Rise | —
30 | TT_CHRYSLER_NGC_36_2_2 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
31 | TT_3_1_CAM | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | —
32 | TT_DODGE_NEON_2003_CRANK | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
33 | TT_MIATA_VVT | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | —
34 | TT_MITSU_4G63_CAM | FOUR_STROKE_CAM_SENSOR | false | Both | —
35 | TT_MAZDA_MIATA_VVT_TEST | FOUR_STROKE_CAM_SENSOR | true | Fall | —
36 | TT_SUBARU_7_6 | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | —
37 | TT_JEEP_18_2_2_2 | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | —
38 | TT_12_TOOTH_CRANK | FOUR_STROKE_TWELVE_TIMES_CRANK_SENSOR | false | RiseOnly | —
39 | TT_FORD_TFI_PIP_6 | FOUR_STROKE_CAM_SENSOR | false | Rise | —
40 | TT_JEEP_4_CYL | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | —
41 | TT_FIAT_IAW_P8 | FOUR_STROKE_CAM_SENSOR | false | Rise | —
42 | TT_FORD_ST170 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
43 | TT_VVT_MIATA_NB | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
44 | TT_RENIX_44_2_2 | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | —
45 | TT_RENIX_66_2_2_2 | FOUR_STROKE_THREE_TIMES_CRANK_SENSOR | false | RiseOnly | —
46 | TT_HONDA_K_CRANK_12_1 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
47 | TT_VVT_BOSCH_QUICK_START | FOUR_STROKE_CAM_SENSOR | false | Fall | —
48 | TT_TOOTHED_WHEEL_36_2 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
49 | TT_SUBARU_SVX | FOUR_STROKE_CAM_SENSOR | true | Fall | —
50 | TT_SUZUKI_K6A | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
51 | TT_VVT_SUBARU_7_WITHOUT_6 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
52 | TT_NISSAN_MR18_CAM_VVT | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
53 | TT_TRI_TACH | FOUR_STROKE_CRANK_SENSOR | false | Rise | —
54 | TT_GM_60_2_2_2 | FOUR_STROKE_CAM_SENSOR | true | RiseOnly | —
55 | TT_SKODA_FAVORIT | FOUR_STROKE_CRANK_SENSOR | false | Rise | —
56 | TT_VVT_BARRA_3_PLUS_1 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
57 | TT_KAWA_KX450F | FOUR_STROKE_CRANK_SENSOR | false | Rise | —
58 | TT_NISSAN_VQ35 | FOUR_STROKE_THREE_TIMES_CRANK_SENSOR | false | RiseOnly | —
59 | TT_VVT_NISSAN_VQ35 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
60 | TT_NISSAN_VQ30 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
61 | TT_NISSAN_QR25 | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | —
62 | TT_VVT_MITSUBISHI_3A92 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | —
63 | TT_SUBARU_SVX_CRANK_1 | FOUR_STROKE_CAM_SENSOR | true | Fall | —
64 | TT_SUBARU_SVX_CAM_VVT | FOUR_STROKE_CAM_SENSOR | true | Fall | —
65 | TT_FORD_TFI_PIP_8 | FOUR_STROKE_CAM_SENSOR | false | Rise | —
66 | TT_SUZUKI_G13B | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
67 | TT_HONDA_K_CAM_4_1 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
68 | TT_NISSAN_MR18_CRANK | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | —
69 | TT_TOOTHED_WHEEL_32_2 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
70 | TT_36_2_1 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | —
71 | TT_36_2_1_1 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | —
72 | TT_3_TOOTH_CRANK | FOUR_STROKE_THREE_TIMES_CRANK_SENSOR | false | RiseOnly | —
73 | TT_VVT_TOYOTA_4_1 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
74 | TT_GM_24x_3 | FOUR_STROKE_CRANK_SENSOR | false | Rise | —
75 | TT_60_2_2_F3R | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | —
76 | TT_MITSU_4G63_CRANK | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | —
77 | TT_60DEG_TOOTH | FOUR_STROKE_CRANK_SENSOR | false | Rise | —
78 | TT_VVT_MITSUBISHI_4G69 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
79 | TT_VVT_MITSU_6G72 | FOUR_STROKE_CAM_SENSOR | false | Both | —
80 | TT_6_TOOTH_CRANK | FOUR_STROKE_SIX_TIMES_CRANK_SENSOR | false | RiseOnly | —
81 | TT_DAIHATSU_4_CYL | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
82 | TT_VVT_MAZDA_L | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
83 | TT_DEV | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
84 | TT_NISSAN_HR | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
85 | TT_ARCTIC_CAT | TWO_STROKE | false | Rise | —
86 | TT_NISSAN_HR_CAM_IN | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
87 | TT_HONDA_J30A2_24_1_1 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
88 | TT_CUSTOM_1 | FOUR_STROKE_CAM_SENSOR | false | Rise | —
89 | TT_CUSTOM_2 | FOUR_STROKE_CAM_SENSOR | false | Rise | —
90 | TT_CHRYSLER_PHASER_v8 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
91 | TT_TOYOTA_3_TOOTH_UZ | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
92 | TT_JEEP_EVD_36_2_2 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
93 | TT_JEEPRENIX_66_2_2_2 | FOUR_STROKE_THREE_TIMES_CRANK_SENSOR | false | RiseOnly | —
94 | TT_SUBARU_7_6_CRANK | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | —
95 | TT_SUZUKI_G16B | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
96 | TT_VIPER_V10_CRANK | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | —
97 | TT_VVT_MITSUBISHI_6G75 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
98 | TT_BMW_VANOS_RELUCTOR | FOUR_STROKE_CAM_SENSOR | false | Fall | —
99 | TT_GM_LT1_OPTISPARK_8 | FOUR_STROKE_CAM_SENSOR | false | Both | —
100 | TT_SUZUKI_36_2_2 | FOUR_STROKE_CRANK_SENSOR | false | RiseOnly | yes
101 | TT_NISSAN_VK56DE | FOUR_STROKE_SYMMETRICAL_CRANK_SENSOR | false | RiseOnly | —
102 | TT_NISSAN_VK56DE_CAM | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
103 | TT_CHRYSLER_PHASER_v6 | FOUR_STROKE_CAM_SENSOR | false | RiseOnly | —
