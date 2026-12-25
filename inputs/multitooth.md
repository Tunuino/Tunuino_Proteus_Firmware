# Passive Multitooth diagnostics, 0.1.17

Reference: [MTune 1.162.1 F11 inventory](trigger.md#multi), [Multitooth + Home](https://www.maxxecu.com/webhelp/trigger_system-multitooth_plus_home.html), rusEFI [dispatch](https://github.com/rusefi/rusefi/blob/64ee7fc21a596ca9d8a16e5f2fa40a8a879c31f9/firmware/controllers/trigger/decoders/trigger_structure.cpp) and [list](https://github.com/rusefi/rusefi/blob/64ee7fc21a596ca9d8a16e5f2fa40a8a879c31f9/firmware/config/triggers.yaml).
The earlier audit describes desktop routing. These additions are firmware and bench_status.py only.
No physical phase or polarity validation. Isolated unloaded bench only. No actuator scheduling.

Use --pattern, --trigger and a distinct --home. Indices below are F11 indices, separate from wire IDs.

* 1 On Cam. MULTI_ON_CAM (129), --cam-teeth 2..180 per 720 degrees and one independent Home per cycle. Generic even wheel interpretation. No phase inferred from evenly spaced teeth alone.
* 2 Mitsubishi EVO cam. EVO_4G63 (130), two rising crank edges per turn and both Home polarities. [rusEFI 4G63](https://github.com/rusefi/rusefi/blob/64ee7fc21a596ca9d8a16e5f2fa40a8a879c31f9/firmware/controllers/trigger/decoders/trigger_mitsubishi.cpp) patterns 34 and 76 combined experimentally. Home durations 180 high, 180 low, 90 high, 270 low in crank degrees. Requires near-steady speed.
* 3 Honda F20C. F20C_AP1 (131), [AP1 only](https://support.haltech.com/portal/en/kb/articles/f20c-ap1-engine). 12 rising crank edges per revolution, rising cam gaps 6, 6, 12 pitches. No K-series substitution.
* 4 Honda J35A3. Pending paired trace. rusEFI J30A2 24-1-1 does not establish this pattern.
* 6 Honda CB1100SF. Pending paired trace. CBR600 and CBR1000RR do not establish this pattern.
* 7 [BMW S14](https://maxxecu.se/webhelp/trigger_system-bmw_s14_crank_cam.html). BMW_S14 (134), VR1/VR2 main wheel and once-per-turn reference, --cam-input D1..D6 for one independent rising edge per cycle, --crank-teeth 6..180 measured. Reuses three-channel counting with variable tooth count. Crank sync alone is not cycle sync.

129..132 reference the first primary after the Home index (EVO long pulse start, F20C after the long gap). 134 references the first primary after the crank index, with the half-cycle identified by the cam. Reference is not measured TDC.

MEASURED_HOME (132) is an unnamed diagnostic option for a verified even crank with 2..4 rising Home gaps per 720 degrees. --home-gaps takes ordered primary pitch counts after the reference Home, each 1..15. Even sum, no rotational symmetry. Do not assign an engine name without independent confirmation. A repeating signal can still alias an incorrect wheel.

TNTR for 130/131. TNEX extra for 129 is cam tooth count, 132 packs gaps starting in the low nibble, 134 packs digital channel above crank count. Defaults unchanged.
