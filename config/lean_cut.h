#pragma once
#include <stdint.h>
#include <stdbool.h>

// Host simulation only. Stable input slot per wideband sensor.
enum { LC_ENABLE, LC_MAP, LC_RPM, LC_TPS, LC_SOURCE, LC_MAX, LC_DEVIATION,
       LC_SOFT, LC_SOFT_MS, LC_TOTAL_MS, LC_REARM, LC_BELOW, LC_DELTA, LC_COUNT };
enum { LC_SENSORS=8 };
typedef struct { int32_t v[LC_COUNT]; } lean_config;
typedef struct {
    int32_t map,rpm,tps,target,lambda[LC_SENSORS];
    uint8_t connected,valid;
    unsigned ms;
} lean_sample;
typedef enum { LEAN_NONE, LEAN_SOFT, LEAN_TOTAL } lean_stage;
typedef struct {
    unsigned elapsed[LC_SENSORS];
    lean_stage stage;
    int32_t trip_tps;
} lean_state;
typedef struct {
    lean_stage stage;
    int32_t threshold;
    uint8_t lean_mask,unavailable;
} lean_result;
bool lean_decode(lean_config *,const uint8_t *,unsigned);
bool lean_simulate(const lean_config *,const lean_sample *,lean_state *,lean_result *);
