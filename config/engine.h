#pragma once
#include <stdint.h>

// Configuration only. No output scheduling or implicit engine defaults.
enum { MAX_CYLINDERS = 12, DEFAULT_MAX_CRANK_RPM = 300 };
enum engine_type { PISTON_4_STROKE, PISTON_2_STROKE, ROTARY };
enum angle_mode { AUTO_EVEN, MANUAL_TDC };
enum config_result {
    CONFIG_VALID, BAD_ENGINE, BAD_COUNT, BAD_DISPLACEMENT, BAD_ORDER,
    BAD_MODE, BAD_ANGLE, UNSUPPORTED_ROTARY, BAD_SPARK_COMBINATION
};
struct engine_settings {
    uint8_t type, cylinders, mode;
    uint16_t max_crank_rpm;
    uint32_t displacement_cc;
    uint8_t order[MAX_CYLINDERS]; // 1-based, indexed by event
    uint32_t tdc_cdeg[MAX_CYLINDERS]; // hundredths of a degree by event
};

// Writes the derived event angles only after all checks pass.
enum config_result engine_angles(const struct engine_settings *s,
    int wasted_spark, uint32_t result[MAX_CYLINDERS]);

enum config_result event_angles(const struct engine_settings *s,uint32_t result[MAX_CYLINDERS]);
