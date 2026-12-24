# Proteus v0.7 passive trigger diagnostics

Pin audit: [board](pinout.md), [rusEFI defaults](https://github.com/rusefi/rusefi/blob/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/firmware/config/boards/proteus/board_configuration.cpp),
[connector](https://github.com/rusefi/rusefi/blob/75a8f5d56cd314fd36cb1e2e13909cd5089d3af7/firmware/config/boards/proteus/connectors/black23.yaml).
J101 black 23: D1=10 PC6, D2=1 PE11, D3=2 PE12, D4=3 PE14,
D5=9 PE13, D6=11 PE15. VR1 positive/negative 5/13 via U1203 PE7,
VR2 4/12 via U1204 PE8. The VR signals are conditioned digital edges.
The board default is D1 Trigger with Home and secondary Trigger unassigned.
Rising edges are a diagnostic choice, not a sensor polarity specification.

Boot and USB remount select D1 edge counting only. TIM2 runs at 1 MHz.
EXTI timestamps are software timestamps, not latched timer capture. The
127-event queue can overflow. Coalesced edges, interrupt latency and actual
electrical polarity require physical tests. Do not rely on this for actuation.
Running LED stays off. Synchronization does not establish combustion or TDC.

tools/bench_status.py without arguments other than the port reads status.
Optional --trigger D1..D6/VR1/VR2/OFF, --home, --falling, --home-falling,
--cam-wheel, --teeth (nominal positions including gaps), --missing configure
a volatile diagnostic profile. No flash writes. No Tunuino desktop changes.
Generic wheel modes:
* One contiguous missing gap per crank revolution, with optional single Home
  edge every two crank revolutions. Two consistent gap markers establish speed.
  Two matching Home observations 720 degrees apart establish cycle sync.
  Before Home arrives rotational sync alone can be reported.
* One missing gap on the cam wheel, no separate Home. Two turns of the
  crank per gap. Even crank wheel requires one Home edge per cam revolution.
* 6..180 nominal teeth, at least five real, up to three missing. Synthetic
  tests do not establish operating limits. Regular interval 65..135%,
  gap 75..125% of expected gap time, reject edges closer than 20 us.
  Timeout 20..500 ms. RPM is rounded over a complete reference interval.
  Tooth 0 is the first reference edge, not a calibrated angle.
* [Signal profiles, phase requirements and diagnostic TDC offset](patterns.md). No adaptive cranking, extra gap gating, MAP sync,
  persistent phase offset calibration, unsynchronised start, spark locking or output
  scheduling. The desktop catalogue below is an inventory only.

Wire: framed TNRPM001 returns echo, flags (enabled, rotation, cycle,
monitor in bits 0..3), fault byte (0 none, 1 config, 2 timeout, 3 interval,
4 count, 5 Home, 6 overflow, 7 ambiguous), uint16 tooth, then uint32 RPM,
reference microseconds, losses, trigger and Home counts, big-endian.
TNTR + trigger byte + Home byte + teeth + missing returns echo and
success byte. Codes OFF=0, D1..6=1..6, VR1/2=7/8. Bit 7 falling,
trigger bit 6 cam wheel. Invalid profiles leave the previous selection intact.

## Desktop option inventory (Tunuino 0.1.287)

### decs

- 0 Missingtooth
- 1 Missingtooth, On cam
- 2 Missingtooth, High compression
- 3 Multitooth + Home
- 4 Alternating Trig/Home
- 5 Audi 5 cylinder
- 6 Arctic Cat Catalyst (development, contact us)
- 7 Buell XB9 DDFI2
- 8 Chrysler Hemi/Neon SRT 36-2-2
- 9 Chrysler EGG V6, Plymouth Prowler 3.5
- 10 Diahatsu 1KRVET (36-2-2-2 + 3+1 on cam)
- 11 Diahatsu Mira 660cc 3cyl (3+1 on cam)
- 12 Diahatsu Mira 660cc 4cyl (4+1 on cam)
- 13 Distributor, V6 90° odd-fire (experimental, contact us)
- 14 Dodge Viper (Gen 1 92-95)
- 15 Dodge Viper (Gen 2 96-02)
- 16 DSM 420A/Chrysler ECC
- 17 Fiat Punto HGT
- 18 Ford Cosworth (4 on crank, 2 on cam)
- 19 Ford PIP
- 20 Generic 3+1 (extra tooth before)
- 21 GM LSx 24x, 1x cam
- 22 GM LSx 24x, any cam pattern
- 23 GM LT5 gen1 (8+1 on crank)
- 24 GM Vortech 4200
- 25 Harley Davidson EVO
- 26 Honda J30A4
- 27 Honda K20 (12+1) without CAM-sensor
- 28 Honda K20 (supports unsynched start)
- 29 Honda K20A2 with CAM-sensor
- 30 Honda K20Z4 with CAM-sensor
- 31 Honda TRX450R (bipolar vr)
- 32 Jeep 18-2-2-2 (MJ-XJ 19, 4.0L)
- 33 Jeep/Chrysler ECC 36-2-2 (Wrangler 2006 4.0L)
- 34 Jeep 16 teeth (4.7 V8)
- 35 Jeep YJ 2.5L 1991
- 36 Kawasaki JET SKI 1100 DI STX
- 37 Kawasaki 1100 ZRX 1998 2+1
- 38 KTM 450/Honda CRF450
- 39 Lotus Elise 910 6+1 (extra tooth after)
- 40 Maserati Ghibli 222 4v (biturbo with distributor)
- 41 Mazda 1.6 MX5/Miata/Eunos
- 42 Mazda MX5 NB 99-05 (old)
- 43 Mazda MX5 NB 99-05
- 44 Mazda RX8, 2 (Z engines) (36-2-2-2)
- 45 Mercedes-Benz OM501 (36+1)
- 46 Mercedes-Benz M119
- 47 Mercedes-Benz M120-980
- 48 Mercury Marine BBC 60-1x6
- 49 Mercury Marine 2.5L 2-stroke V6
- 50 Mini Cooper Spi Mk3 (36-1-1)
- 51 Mitsubishi 3A92
- 52 Mitsubishi 4/2
- 53 Mitsubishi 4/2 inverted
- 54 Mitsubishi 6G72
- 55 Mitsubishi 6G75
- 56 Mitsubishi EVO X
- 57 Mitsubishi 4A30T
- 58 Mitsubishi 4G15T
- 59 Nissan CAS (old)
- 60 Nissan CAS V2
- 61 Nissan CAS V3 (problematic sensors)/GM Optispark
- 62 Nissan HR16DE/QR25
- 63 Nissan VK56VD
- 64 Nissan VQ30DE
- 65 Nissan VQ35DE/VR38DETT
- 66 Nissan QG18
- 67 Opel Z22SE Vectra C 2.2
- 68 Polaris 6-1
- 69 Renix 44-2-2 (bipolar)
- 70 Renix 44-2-2 (even)
- 71 Renix 66-2-2-2
- 72 Rover 620T
- 73 Rover V8 (8+1 on crank)
- 74 Rover K-series/Mini SPI/Lamborghini V10 Gallardo
- 75 Rotax 850 ETEC
- 76 Single pulse per 720 degrees (piggyback trigger)
- 77 Single pulse per 360 degrees
- 78 Skoda Felicia 1.3 MPi
- 79 Subaru/Toyota FA20
- 80 Subaru FA20DIT (WRX)
- 81 Subaru EJ20 (early) 6crank+7cam teeth
- 82 Subaru EJ25 (early) 6crank+1cam teeth
- 83 Subaru EZ30
- 84 Subaru 36-2-2-2 (late EJ20)
- 85 Suzuki G13B sequential
- 86 Suzuki G16B (on cam)
- 87 Suzuki GSX (with digital sensor)
- 88 Suzuki GSX1400 8+1
- 89 Suzuki F6A
- 90 Suzuki K6A-YH6
- 91 Suzuki Swift 2012-2017 K12B
- 92 Suzuki Swift M15A 2005-2010, Daihatsu Mira KF-VE
- 93 VW TDI 60-2-2
- 94 Volvo D-Jet 123
- 95 Yamaha 4+1 (extra tooth after)
- 96 Yamaha 4+1 (extra tooth before)
- 97 Yamaha F115AET
- 98 Yamaha V-Max (6 odd teeth)
- 99 Yamaha YZF 1000/750R
- 100 Development 85
- 101 Development 86
- 102 Development 87
- 103 Development 88
- 104 Development 89
- 105 Development 8A
- 106 Development 8B
- 107 Development 7F
- 108 Development 80
- 109 Development 81

### homes

- 0 No
- 1 On Cam (1 pulse per cam rev.)
- 2 On Cam (1 pulse per cam rev. overlapping missing tooth)
- 3 2JZ VVT 3-teeth
- 4 N-1 missing tooth, on cam
- 5 N-1 missing tooth, on cam (alt trigger point)
- 6 N-1 missing tooth, on cam (alt trigger point 2)
- 7 N+1 extra tooth, on cam
- 8 Alfa Romeo Twin Spark 96 - 05
- 9 AMG C63 V8
- 10 Aston Martin AJV8 (AM05/08)
- 11 BMW 6+1extra on cam
- 12 BMW M62 (rising)
- 13 BMW N52/N54/S1000RR
- 14 BMW S65 (exhaust, rising)
- 15 Chrysler ECC
- 16 Chrysler EGG V6, Plymouth Prowler 3.5
- 17 Chrysler Hemi SRT (36-2-2 crank)
- 18 Chrysler Hemi SRT VVT
- 19 Chrysler Neon SRT
- 20 Crankshaft Deceleration (Oddfire/Single cylinder 4-stroke)
- 21 Daihatsu Mira KF-VE
- 22 Dodge Viper Gen4 (ZB II) 2008-2010
- 23 Dodge Viper GEN5
- 24 Ferrari-Maserati F136
- 25 Ford Barra (intake)
- 26 Ford Coyote 5.0
- 27 Ford Coyote Gen3
- 28 Ford Duratech
- 29 Ford ST170
- 30 GM LS3
- 31 GM LSJ
- 32 Honda CBR1000RR (2+1)
- 33 Honda J30A4
- 34 Honda F20C
- 35 Honda J35A3
- 36 Honda K20
- 37 Honda L15A/L13B
- 38 Hyundai Kia G6DA
- 39 Jaguar AJ16
- 40 Jeep 36-2-2 (Wrangler 2006 4.0L)
- 41 MAP sensor as sync on ITB
- 42 MAP sensor as sync on V-Twin
- 43 Mazda MX5 NA Cam trigger w. missing tooth crank
- 44 Mazda MX5 NB Cam trigger w. missing tooth crank
- 45 Mazda MX5 NC
- 46 Mazda 2 (Z engines)
- 47 Mitsubishi 3A92
- 48 Mitsubishi 6G75
- 49 Mitsubishi Evo cam
- 50 Mitsubishi 4G15T
- 51 Nissan CAS/GM LT1 with missing tooth crank
- 52 Nissan HR16DE/QR25
- 53 Nissan VK45DE
- 54 Nissan VR38DETT
- 55 Nissan VQ30DE with missing tooth crank
- 56 Nissan VQ35DE
- 57 Nissan QG18
- 58 Porche 996 2000 variocam M96/70
- 59 Opel X16XE/X16XEL
- 60 Renault K4M/Clio 3 RS
- 61 Rover K-series VVC (18K4K)
- 62 Subaru 2-teeth
- 63 Subaru 7-teeth
- 64 Subaru FA20DIT (WRX)
- 65 Subaru MY06-MY14 WRX/STI
- 66 Suzuki Swift 2012-2017 K12B
- 67 Suzuki Swift M15A 2005-2010, Daihatsu Mira KF-VE
- 68 Suzuki K15B
- 69 Toyota 1GR-FE/2GR-FE
- 70 Toyota 1GR-FE/2GR-FE alt
- 71 Toyota 1UZ
- 72 Toyota 2NR
- 73 Toyota 3UR-FE
- 74 Volvo B5244S
- 75 Volvo B6294S2
- 76 Volvo long-short
- 77 Volvo T5 VVT
- 78 Volvo T5 VVT early/exhaust cam
- 79 Volvo T6 VVT
- 80 VW 1.8T
- 81 VW TDI 6 uneven (rising)
- 82 Rover 4.6 (Defender/Morgan)
- 83 Development 197
- 84 Development 198
- 85 Development 199
- 86 Development 200

### multi

- 0 On Crank
- 1 On Cam
- 2 Mitsubishi EVO cam
- 3 Honda F20C
- 4 Honda J35A3
- 5 Honda CBR1000RR (2+1)
- 6 Honda CB1100SF
- 7 Crank+Cam (BMW S14)

### tols

- 0 Default (recommended)
- 1 Adaptive cranking tolerances
- 2 Adaptive cranking tolerances, odd cylinder count
- 3 Extra tolerance at low RPM
- 4 1.5 missing tooth (Renault Megane 3 RS)
- 5 Bipolar missing teeth
- 6 User defined missing tooth tolerance

### unsync

- 0 Disabled
- 1 Enabled, Starts in Wasted Spark, Stops if cam is missing (RECOMMENDED)
- 2 Enabled, Starts in Wasted Spark, Keeps running if cam is missing (READ DOCUMENTATION)
