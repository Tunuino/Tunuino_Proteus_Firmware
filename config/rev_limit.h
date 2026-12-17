#pragma once
#include <stdint.h>
#include <stdbool.h>

// Bench calculation only. No driver, timer, GPIO or live engine integration.
enum { SOURCE, PRIMARY, SECONDARY, DISABLE_TC, MODE, DUAL, PATTERN,
       TYPE, BAND, RETARD, ENRICH, TYPE2, BAND2, RETARD2, ENRICH2,
       CUSTOM, FAST_OR_AVG, KP, KI, THROTTLE, TARGET, CLOSE_RATE, OPEN_RATE, RELEASE,
       PREDICT, MAX_DROP, FACTOR, AXIS, X0, Y0=X0+6, FIELDS=Y0+6 };
typedef struct { int32_t v[FIELDS]; } rev_config;
typedef struct {
    float rpm_fast,rpm,accel,axis[3],dt;
    bool secondary,second_mode;
} rev_sample;
typedef struct { float integral,closure; } rev_state;
typedef struct {
    float limit,fuel_cut,ign_cut,retard,enrichment,closure;
    bool disable_tc,sequential;
} rev_result;
bool rev_decode(rev_config *cfg,const uint8_t *file,unsigned size);
bool rev_simulate(const rev_config *cfg,const rev_sample *sample,rev_state *state,rev_result *result);
