#include "engine.h"
#include <string.h>

enum config_result engine_angles(const struct engine_settings *s,
    int wasted_spark, uint32_t result[MAX_CYLINDERS]) {
    if (!s || !result || s->type > ROTARY) return BAD_ENGINE;
    if (s->type == ROTARY) return UNSUPPORTED_ROTARY;
    unsigned n = s->cylinders;
    if (!n || n > MAX_CYLINDERS) return BAD_COUNT;
    if (wasted_spark && n == 1) return BAD_SPARK_COMBINATION;
    if (!s->displacement_cc) return BAD_DISPLACEMENT;
    return event_angles(s,result);
}
enum config_result event_angles(const struct engine_settings *s,uint32_t result[MAX_CYLINDERS]){
    if(!s || !result || s->type>PISTON_2_STROKE)return BAD_ENGINE;
    unsigned n=s->cylinders;
    if(!n || n>MAX_CYLINDERS)return BAD_COUNT;
    if (s->mode > MANUAL_TDC) return BAD_MODE;

    const uint32_t cycle = s->type == PISTON_4_STROKE ? 72000u : 36000u;
    uint32_t angles[MAX_CYLINDERS] = {0};
    unsigned used = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned cylinder = s->order[i];
        if (!cylinder || cylinder > n || (used & (1u << cylinder))) return BAD_ORDER;
        used |= 1u << cylinder;
        if (s->mode == MANUAL_TDC) {
            uint32_t a = s->tdc_cdeg[i];
            if (a >= cycle || (i && a <= angles[i-1]) ||
                (!i && (a != 0 || cylinder != 1))) return BAD_ANGLE;
            angles[i] = a;
        } else {
            // Round each absolute event independently to avoid accumulating error.
            angles[i] = (cycle * i + n / 2) / n;
        }
    }
    memcpy(result, angles, sizeof angles);
    return CONFIG_VALID;
}
