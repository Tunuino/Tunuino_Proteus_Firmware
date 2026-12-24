# Auditoria de Trigger e Home — Proteus F427 v0.7

MTune 1.162.1 desligado, [Tunuino F11](https://github.com/Tunuino/Tunuino/blob/b8263e2699fae6b7a2c02a7c2aa5d9c24766624a/Console/TdcUsb.cs) e firmware 0.1.16.
Fontes de referência — [sistemas](https://www.maxxecu.com/webhelp/trigger_system.html), [configuração](https://www.maxxecu.com/webhelp/settings-inputs-triggers.html), [perfis e sinais de ensaio](patterns.md).

| Lista | F11 | Parcial | Pendente | Reservado | Total |
|---|---:|---:|---:|---:|---:|
| Trigger |17|45|38|10|110|
| Home |2|20|61|4|87|
| Multitooth |2|0|6|0|8|

F11 indica um caminho para enviar o seletor de diagnóstico pela operação de PMS. Não indica equivalência completa nem validação física. Parcial inclui apenas candidatos, geometrias, sinais isolados ou parâmetros disponíveis fora do F11. Pendente indica ausência de implementação confirmada. Reservado indica as entradas numeradas de desenvolvimento. Os índices são locais a cada lista. Os números na última coluna identificam perfis de firmware. Um perfil de cames independente não implementa, só por si, a combinação com uma roda de cambota. A ausência de correspondência não prova exclusividade de fabricante.

As 7 tolerâncias e os 3 modos de arranque sem sincronização não são padrões de roda. O seletor de PMS não transmite esses parâmetros. A lista não inclui VVT independente nem valida saídas.

Para estes três perfis selecionar entradas distintas em Pulse Inputs. Em Alternating, CAM/HOME recebe o segundo sinal de cambota. Nos perfis Mazda NA e EJ20 a ordem interna é definida pelos vetores de referência do firmware. Confirmar polaridade e referência de PMS em bancada antes de qualquer utilização no motor.

| Lista | Índice | Opção | Estado | Observação |
|---|---:|---|---|---|
| Trigger | 0 | Missingtooth | F11 | Genérico, 1–3 dentes em falta. Home 0 ou 1. |
| Trigger | 1 | Missingtooth, On cam | F11 | Genérico na árvore de cames, sem Home. |
| Trigger | 2 | Missingtooth, High compression | Parcial | Genérico sem tolerância específica de compressão elevada. |
| Trigger | 3 | Multitooth + Home | F11 | Multitooth 0 ou 5. Ver limitações abaixo. |
| Trigger | 4 | Alternating Trig/Home | F11 | 128 · Duas entradas de cambota a 180°, sem fase. Firmware ≥ 0.1.16. |
| Trigger | 5 | Audi 5 cylinder | F11 | 124 · VR1 e VR2, mais D1–D6 para fase. Flancos ascendentes assumidos. |
| Trigger | 6 | Arctic Cat Catalyst (development, contact us) | Pendente | Sem correspondência confirmada. |
| Trigger | 7 | Buell XB9 DDFI2 | Pendente | Sem correspondência confirmada. |
| Trigger | 8 | Chrysler Hemi/Neon SRT 36-2-2 | Parcial | 30, 32 · Falta distinguir padrões e fase. |
| Trigger | 9 | Chrysler EGG V6, Plymouth Prowler 3.5 | Pendente | Sem correspondência confirmada. |
| Trigger | 10 | Diahatsu 1KRVET (36-2-2-2 + 3+1 on cam) | Parcial | 23 · Falta integrar 3+1 na árvore de cames. |
| Trigger | 11 | Diahatsu Mira 660cc 3cyl (3+1 on cam) | Parcial | 6 · Confirmar ordem e posição da referência. |
| Trigger | 12 | Diahatsu Mira 660cc 4cyl (4+1 on cam) | Parcial | 81 · Confirmar referência. |
| Trigger | 13 | Distributor, V6 90° odd-fire (experimental, contact us) | Pendente | Sem correspondência confirmada. |
| Trigger | 14 | Dodge Viper (Gen 1 92-95) | Parcial | 96 · Geração e fase por determinar. |
| Trigger | 15 | Dodge Viper (Gen 2 96-02) | Parcial | 96 · Geração e fase por determinar. |
| Trigger | 16 | DSM 420A/Chrysler ECC | Parcial | 2, 32 · Sem equivalência ECC demonstrada. |
| Trigger | 17 | Fiat Punto HGT | Pendente | Sem correspondência confirmada. |
| Trigger | 18 | Ford Cosworth (4 on crank, 2 on cam) | Pendente | Sem correspondência confirmada. |
| Trigger | 19 | Ford PIP | Parcial | 39, 65 · Variantes Ford TFI PIP, 6 e 8 cilindros. |
| Trigger | 20 | Generic 3+1 (extra tooth before) | Parcial | 113 · Requer ângulo medido. |
| Trigger | 21 | GM LSx 24x, 1x cam | Parcial | 27, 74 · Confirmar variante 24x e posição de Home. |
| Trigger | 22 | GM LSx 24x, any cam pattern | Parcial | 27, 74 · Não há seleção arbitrária de fase. |
| Trigger | 23 | GM LT5 gen1 (8+1 on crank) | Parcial | 117, 118 · Requer direção e ângulo. |
| Trigger | 24 | GM Vortech 4200 | Pendente | Sem correspondência confirmada. |
| Trigger | 25 | Harley Davidson EVO | Pendente | Sem correspondência confirmada. |
| Trigger | 26 | Honda J30A4 | Pendente | Sem correspondência confirmada. |
| Trigger | 27 | Honda K20 (12+1) without CAM-sensor | F11 | 46 · Sem Home. |
| Trigger | 28 | Honda K20 (supports unsynched start) | Parcial | 46 · Sem arranque não sincronizado. |
| Trigger | 29 | Honda K20A2 with CAM-sensor | Parcial | 46 e 67 separados. Falta combinar sinais. |
| Trigger | 30 | Honda K20Z4 with CAM-sensor | Parcial | 46 e 67 separados. Confirmar variante. |
| Trigger | 31 | Honda TRX450R (bipolar vr) | Pendente | Sem correspondência confirmada. |
| Trigger | 32 | Jeep 18-2-2-2 (MJ-XJ 19, 4.0L) | Parcial | 37 · Verificar ordem dos canais e referência. |
| Trigger | 33 | Jeep/Chrysler ECC 36-2-2 (Wrangler 2006 4.0L) | Parcial | 92 · Verificar variante e fase. |
| Trigger | 34 | Jeep 16 teeth (4.7 V8) | Pendente | Sem correspondência confirmada. |
| Trigger | 35 | Jeep YJ 2.5L 1991 | Parcial | 40 · Confirmar modelo e canais. |
| Trigger | 36 | Kawasaki JET SKI 1100 DI STX | Pendente | Sem correspondência confirmada. |
| Trigger | 37 | Kawasaki 1100 ZRX 1998 2+1 | Pendente | Sem correspondência confirmada. |
| Trigger | 38 | KTM 450/Honda CRF450 | Pendente | Sem correspondência confirmada. |
| Trigger | 39 | Lotus Elise 910 6+1 (extra tooth after) | Parcial | 116 · Requer ângulo medido. |
| Trigger | 40 | Maserati Ghibli 222 4v (biturbo with distributor) | Pendente | Sem correspondência confirmada. |
| Trigger | 41 | Mazda 1.6 MX5/Miata/Eunos | F11 | 3 · Mazda NA, ambos os flancos. CAM/HOME primeiro no pacote, TRIGGER segundo. |
| Trigger | 42 | Mazda MX5 NB 99-05 (old) | Parcial | 33, 43 · Sem identificação da variante antiga. |
| Trigger | 43 | Mazda MX5 NB 99-05 | Parcial | 33, 43 · Sinais separados. |
| Trigger | 44 | Mazda RX8, 2 (Z engines) (36-2-2-2) | Parcial | 23 · Geometria candidata, fase por confirmar. |
| Trigger | 45 | Mercedes-Benz OM501 (36+1) | Parcial | 119, 120 · Requer posição do dente adicional. |
| Trigger | 46 | Mercedes-Benz M119 | Pendente | Sem correspondência confirmada. |
| Trigger | 47 | Mercedes-Benz M120-980 | Pendente | Sem correspondência confirmada. |
| Trigger | 48 | Mercury Marine BBC 60-1x6 | F11 | 121 · Sem Home só há velocidade de setor. |
| Trigger | 49 | Mercury Marine 2.5L 2-stroke V6 | Pendente | Sem correspondência confirmada. |
| Trigger | 50 | Mini Cooper Spi Mk3 (36-1-1) | Parcial | 126 · Requer separação medida entre falhas. |
| Trigger | 51 | Mitsubishi 3A92 | Parcial | 71, 62 · Cambota e fase separadas. |
| Trigger | 52 | Mitsubishi 4/2 | Parcial | 34, 76 · Sinais separados. |
| Trigger | 53 | Mitsubishi 4/2 inverted | Parcial | 34, 76 · Sem variante invertida confirmada. |
| Trigger | 54 | Mitsubishi 6G72 | Parcial | 79 · Apenas referência VVT. |
| Trigger | 55 | Mitsubishi 6G75 | Parcial | 97 · Apenas referência VVT. |
| Trigger | 56 | Mitsubishi EVO X | Pendente | Sem correspondência confirmada. |
| Trigger | 57 | Mitsubishi 4A30T | Pendente | Sem correspondência confirmada. |
| Trigger | 58 | Mitsubishi 4G15T | Pendente | Sem correspondência confirmada. |
| Trigger | 59 | Nissan CAS (old) | Pendente | Sem correspondência confirmada. |
| Trigger | 60 | Nissan CAS V2 | Pendente | Sem correspondência confirmada. |
| Trigger | 61 | Nissan CAS V3 (problematic sensors)/GM Optispark | Parcial | 99 · Optispark não cobre o algoritmo CAS V3. |
| Trigger | 62 | Nissan HR16DE/QR25 | Parcial | 84, 61 · Distinguir motores e fase. |
| Trigger | 63 | Nissan VK56VD | Pendente | Sem correspondência confirmada. |
| Trigger | 64 | Nissan VQ30DE | Parcial | 60 · Falta validar correspondência. |
| Trigger | 65 | Nissan VQ35DE/VR38DETT | Parcial | 58, 59 · Sinais separados, sem equivalência VR38. |
| Trigger | 66 | Nissan QG18 | Pendente | Sem correspondência confirmada. |
| Trigger | 67 | Opel Z22SE Vectra C 2.2 | Pendente | Sem correspondência confirmada. |
| Trigger | 68 | Polaris 6-1 | F11 | 112 · Geometria 6-1. |
| Trigger | 69 | Renix 44-2-2 (bipolar) | Parcial | 44 · Falta modo bipolar. |
| Trigger | 70 | Renix 44-2-2 (even) | Parcial | 44 · Confirmar variante e fase. |
| Trigger | 71 | Renix 66-2-2-2 | Parcial | 45, 93 · Confirmar variante e fase. |
| Trigger | 72 | Rover 620T | Pendente | Sem correspondência confirmada. |
| Trigger | 73 | Rover V8 (8+1 on crank) | Parcial | 117, 118 · Requer posição do dente adicional. |
| Trigger | 74 | Rover K-series/Mini SPI/Lamborghini V10 Gallardo | F11 | 26 · Geometria Rover K. Cada variante requer validação. |
| Trigger | 75 | Rotax 850 ETEC | Pendente | Sem correspondência confirmada. |
| Trigger | 76 | Single pulse per 720 degrees (piggyback trigger) | F11 | 111 · Um impulso por 720°, sem Home. |
| Trigger | 77 | Single pulse per 360 degrees | F11 | 110 · Um impulso por 360°. |
| Trigger | 78 | Skoda Felicia 1.3 MPi | Pendente | Sem correspondência confirmada. |
| Trigger | 79 | Subaru/Toyota FA20 | Pendente | Sem correspondência confirmada. |
| Trigger | 80 | Subaru FA20DIT (WRX) | Pendente | Sem correspondência confirmada. |
| Trigger | 81 | Subaru EJ20 (early) 6crank+7cam teeth | F11 | 36 · EJ20, flancos ascendentes. CAM/HOME (7) primeiro, TRIGGER (6 por volta) segundo. |
| Trigger | 82 | Subaru EJ25 (early) 6crank+1cam teeth | Parcial | 94 · Possível referência com Home simples, geometria EJ25 por confirmar. |
| Trigger | 83 | Subaru EZ30 | F11 | 12 · EZ30. |
| Trigger | 84 | Subaru 36-2-2-2 (late EJ20) | F11 | 23 · Geometria 36-2-2-2. |
| Trigger | 85 | Suzuki G13B sequential | Parcial | 66 · Confirmar roda modificada. |
| Trigger | 86 | Suzuki G16B (on cam) | F11 | 95 · Apenas sinal de cames. |
| Trigger | 87 | Suzuki GSX (with digital sensor) | Pendente | Sem correspondência confirmada. |
| Trigger | 88 | Suzuki GSX1400 8+1 | Parcial | 117, 118 · Requer posição do dente adicional. |
| Trigger | 89 | Suzuki F6A | Pendente | Sem correspondência confirmada. |
| Trigger | 90 | Suzuki K6A-YH6 | Parcial | 50 · Variante YH6 por confirmar. |
| Trigger | 91 | Suzuki Swift 2012-2017 K12B | Pendente | Sem correspondência confirmada. |
| Trigger | 92 | Suzuki Swift M15A 2005-2010, Daihatsu Mira KF-VE | Pendente | Sem correspondência confirmada. |
| Trigger | 93 | VW TDI 60-2-2 | Parcial | 127 · Requer separação medida entre falhas. |
| Trigger | 94 | Volvo D-Jet 123 | F11 | 122 ou 123 · 4 ou 6 cilindros. Intervalos uniformes assumidos. |
| Trigger | 95 | Yamaha 4+1 (extra tooth after) | Parcial | 115 · Requer ângulo medido. |
| Trigger | 96 | Yamaha 4+1 (extra tooth before) | Parcial | 114 · Requer ângulo medido. |
| Trigger | 97 | Yamaha F115AET | Pendente | Sem correspondência confirmada. |
| Trigger | 98 | Yamaha V-Max (6 odd teeth) | Pendente | Sem correspondência confirmada. |
| Trigger | 99 | Yamaha YZF 1000/750R | Pendente | Sem correspondência confirmada. |
| Trigger | 100 | Development 85 | Reservado | Sem especificação pública identificada. |
| Trigger | 101 | Development 86 | Reservado | Sem especificação pública identificada. |
| Trigger | 102 | Development 87 | Reservado | Sem especificação pública identificada. |
| Trigger | 103 | Development 88 | Reservado | Sem especificação pública identificada. |
| Trigger | 104 | Development 89 | Reservado | Sem especificação pública identificada. |
| Trigger | 105 | Development 8A | Reservado | Sem especificação pública identificada. |
| Trigger | 106 | Development 8B | Reservado | Sem especificação pública identificada. |
| Trigger | 107 | Development 7F | Reservado | Sem especificação pública identificada. |
| Trigger | 108 | Development 80 | Reservado | Sem especificação pública identificada. |
| Trigger | 109 | Development 81 | Reservado | Sem especificação pública identificada. |
| Home | 0 | No | F11 | Sem sinal de fase. |
| Home | 1 | On Cam (1 pulse per cam rev.) | F11 | Um impulso por ciclo, com falha na cambota. |
| Home | 2 | On Cam (1 pulse per cam rev. overlapping missing tooth) | Pendente | Sem correspondência confirmada. |
| Home | 3 | 2JZ VVT 3-teeth | Pendente | Sem correspondência confirmada. |
| Home | 4 | N-1 missing tooth, on cam | Parcial | Falta descodificar N-1 como Home separado. |
| Home | 5 | N-1 missing tooth, on cam (alt trigger point) | Parcial | Falta referência alternativa. |
| Home | 6 | N-1 missing tooth, on cam (alt trigger point 2) | Parcial | Falta segunda referência alternativa. |
| Home | 7 | N+1 extra tooth, on cam | Parcial | Os perfis PLUS são de cambota. |
| Home | 8 | Alfa Romeo Twin Spark 96 - 05 | Pendente | Sem correspondência confirmada. |
| Home | 9 | AMG C63 V8 | Pendente | Sem correspondência confirmada. |
| Home | 10 | Aston Martin AJV8 (AM05/08) | Pendente | Sem correspondência confirmada. |
| Home | 11 | BMW 6+1extra on cam | Pendente | Sem correspondência confirmada. |
| Home | 12 | BMW M62 (rising) | Pendente | Sem correspondência confirmada. |
| Home | 13 | BMW N52/N54/S1000RR | Pendente | Sem correspondência confirmada. |
| Home | 14 | BMW S65 (exhaust, rising) | Pendente | Sem correspondência confirmada. |
| Home | 15 | Chrysler ECC | Pendente | Sem correspondência confirmada. |
| Home | 16 | Chrysler EGG V6, Plymouth Prowler 3.5 | Pendente | Sem correspondência confirmada. |
| Home | 17 | Chrysler Hemi SRT (36-2-2 crank) | Pendente | Sem correspondência confirmada. |
| Home | 18 | Chrysler Hemi SRT VVT | Pendente | Sem correspondência confirmada. |
| Home | 19 | Chrysler Neon SRT | Pendente | Sem correspondência confirmada. |
| Home | 20 | Crankshaft Deceleration (Oddfire/Single cylinder 4-stroke) | Pendente | Sem correspondência confirmada. |
| Home | 21 | Daihatsu Mira KF-VE | Pendente | Sem correspondência confirmada. |
| Home | 22 | Dodge Viper Gen4 (ZB II) 2008-2010 | Pendente | Sem correspondência confirmada. |
| Home | 23 | Dodge Viper GEN5 | Pendente | Sem correspondência confirmada. |
| Home | 24 | Ferrari-Maserati F136 | Pendente | Sem correspondência confirmada. |
| Home | 25 | Ford Barra (intake) | Parcial | 56 |
| Home | 26 | Ford Coyote 5.0 | Parcial | 4 |
| Home | 27 | Ford Coyote Gen3 | Parcial | 4 · Geração por confirmar. |
| Home | 28 | Ford Duratech | Pendente | Sem correspondência confirmada. |
| Home | 29 | Ford ST170 | Parcial | 42 |
| Home | 30 | GM LS3 | Pendente | Sem correspondência confirmada. |
| Home | 31 | GM LSJ | Pendente | Sem correspondência confirmada. |
| Home | 32 | Honda CBR1000RR (2+1) | Parcial | 125 só em Multitooth, não como Home de Missingtooth. |
| Home | 33 | Honda J30A4 | Pendente | Sem correspondência confirmada. |
| Home | 34 | Honda F20C | Pendente | Sem correspondência confirmada. |
| Home | 35 | Honda J35A3 | Pendente | Sem correspondência confirmada. |
| Home | 36 | Honda K20 | Parcial | 67 |
| Home | 37 | Honda L15A/L13B | Pendente | Sem correspondência confirmada. |
| Home | 38 | Hyundai Kia G6DA | Pendente | Sem correspondência confirmada. |
| Home | 39 | Jaguar AJ16 | Pendente | Sem correspondência confirmada. |
| Home | 40 | Jeep 36-2-2 (Wrangler 2006 4.0L) | Pendente | Sem correspondência confirmada. |
| Home | 41 | MAP sensor as sync on ITB | Pendente | Sem correspondência confirmada. |
| Home | 42 | MAP sensor as sync on V-Twin | Pendente | Sem correspondência confirmada. |
| Home | 43 | Mazda MX5 NA Cam trigger w. missing tooth crank | Pendente | Sem correspondência confirmada. |
| Home | 44 | Mazda MX5 NB Cam trigger w. missing tooth crank | Parcial | 43 |
| Home | 45 | Mazda MX5 NC | Parcial | 82 |
| Home | 46 | Mazda 2 (Z engines) | Pendente | Sem correspondência confirmada. |
| Home | 47 | Mitsubishi 3A92 | Parcial | 62 |
| Home | 48 | Mitsubishi 6G75 | Parcial | 97 |
| Home | 49 | Mitsubishi Evo cam | Pendente | Sem correspondência confirmada. |
| Home | 50 | Mitsubishi 4G15T | Pendente | Sem correspondência confirmada. |
| Home | 51 | Nissan CAS/GM LT1 with missing tooth crank | Pendente | Sem correspondência confirmada. |
| Home | 52 | Nissan HR16DE/QR25 | Parcial | 86 |
| Home | 53 | Nissan VK45DE | Pendente | Sem correspondência confirmada. |
| Home | 54 | Nissan VR38DETT | Pendente | Sem correspondência confirmada. |
| Home | 55 | Nissan VQ30DE with missing tooth crank | Parcial | 60 |
| Home | 56 | Nissan VQ35DE | Parcial | 59 |
| Home | 57 | Nissan QG18 | Pendente | Sem correspondência confirmada. |
| Home | 58 | Porche 996 2000 variocam M96/70 | Pendente | Sem correspondência confirmada. |
| Home | 59 | Opel X16XE/X16XEL | Pendente | Sem correspondência confirmada. |
| Home | 60 | Renault K4M/Clio 3 RS | Pendente | Sem correspondência confirmada. |
| Home | 61 | Rover K-series VVC (18K4K) | Pendente | Sem correspondência confirmada. |
| Home | 62 | Subaru 2-teeth | Pendente | Sem correspondência confirmada. |
| Home | 63 | Subaru 7-teeth | Parcial | 51 |
| Home | 64 | Subaru FA20DIT (WRX) | Pendente | Sem correspondência confirmada. |
| Home | 65 | Subaru MY06-MY14 WRX/STI | Pendente | Sem correspondência confirmada. |
| Home | 66 | Suzuki Swift 2012-2017 K12B | Pendente | Sem correspondência confirmada. |
| Home | 67 | Suzuki Swift M15A 2005-2010, Daihatsu Mira KF-VE | Pendente | Sem correspondência confirmada. |
| Home | 68 | Suzuki K15B | Pendente | Sem correspondência confirmada. |
| Home | 69 | Toyota 1GR-FE/2GR-FE | Pendente | Sem correspondência confirmada. |
| Home | 70 | Toyota 1GR-FE/2GR-FE alt | Pendente | Sem correspondência confirmada. |
| Home | 71 | Toyota 1UZ | Parcial | 91 |
| Home | 72 | Toyota 2NR | Pendente | Sem correspondência confirmada. |
| Home | 73 | Toyota 3UR-FE | Pendente | Sem correspondência confirmada. |
| Home | 74 | Volvo B5244S | Pendente | Sem correspondência confirmada. |
| Home | 75 | Volvo B6294S2 | Pendente | Sem correspondência confirmada. |
| Home | 76 | Volvo long-short | Pendente | Sem correspondência confirmada. |
| Home | 77 | Volvo T5 VVT | Pendente | Sem correspondência confirmada. |
| Home | 78 | Volvo T5 VVT early/exhaust cam | Pendente | Sem correspondência confirmada. |
| Home | 79 | Volvo T6 VVT | Pendente | Sem correspondência confirmada. |
| Home | 80 | VW 1.8T | Parcial | O critério de intervalos curtos não está implementado. |
| Home | 81 | VW TDI 6 uneven (rising) | Pendente | Sem correspondência confirmada. |
| Home | 82 | Rover 4.6 (Defender/Morgan) | Pendente | Sem correspondência confirmada. |
| Home | 83 | Development 197 | Reservado | Sem especificação pública identificada. |
| Home | 84 | Development 198 | Reservado | Sem especificação pública identificada. |
| Home | 85 | Development 199 | Reservado | Sem especificação pública identificada. |
| Home | 86 | Development 200 | Reservado | Sem especificação pública identificada. |
| Multitooth | 0 | On Crank | F11 | Roda regular de cambota com Home simples. |
| Multitooth | 1 | On Cam | Pendente | Sem correspondência confirmada. |
| Multitooth | 2 | Mitsubishi EVO cam | Pendente | Sem correspondência confirmada. |
| Multitooth | 3 | Honda F20C | Pendente | Sem correspondência confirmada. |
| Multitooth | 4 | Honda J35A3 | Pendente | Sem correspondência confirmada. |
| Multitooth | 5 | Honda CBR1000RR (2+1) | F11 | 125 · Par próximo e impulso isolado. 6–180 dentes. |
| Multitooth | 6 | Honda CB1100SF | Pendente | Sem correspondência confirmada. |
| Multitooth | 7 | Crank+Cam (BMW S14) | Pendente | Sem correspondência confirmada. |
