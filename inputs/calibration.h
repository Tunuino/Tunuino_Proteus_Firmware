#pragma once
#include "acquisition.h"

enum { SENSOR_COUNT=19, BARO_INDEX=18, MAX_AGE_MS=500 };
typedef struct {
    const int32_t *x,*y; // ascending electrical domain, signed sensor values
    uint8_t count, rail; // 0 independent, 1 or 2 requires PG
    uint16_t tau_ms; // 0 bypasses the filter
} sensor_profile;
typedef struct {
    uint32_t ms, valid, missing, low, high, config, supply;
    int32_t value[SENSOR_COUNT];
} sensor_report;
typedef struct {
    sensor_report report;
    int64_t q8[SENSOR_COUNT];
} sensor_state;
extern const sensor_profile board_profiles[SENSOR_COUNT];
void sensors_step(sensor_state *state,const input_frame *frame,const sensor_profile *profiles);
const sensor_report *sensor_latest(void);
