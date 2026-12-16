#pragma once
#include <stdbool.h>
#include <stdint.h>

// Proteus 0.7 D1504..D1507, active high. Power is independent.
enum { LED_ERROR=1u<<3, LED_COMM=1u<<4, LED_RUNNING=1u<<5, LED_WARNING=1u<<6,
       LED_MASK=LED_ERROR|LED_COMM|LED_RUNNING|LED_WARNING };
typedef enum { ENGINE_UNKNOWN, ENGINE_STOPPED, ENGINE_CRANKING, ENGINE_RUNNING } engine_state_t;
typedef struct {
    uint32_t last_query, last_bad_crc;
    bool comm, warning;
} indicators_t;

static inline uint32_t indicator_mask(indicators_t *s, uint32_t now, engine_state_t engine) {
    if(now-s->last_query>=100u) s->comm=false;
    if(now-s->last_bad_crc>=1000u) s->warning=false;
    return (s->comm ? LED_COMM : 0u) | (s->warning ? LED_WARNING : 0u)
         | (engine==ENGINE_RUNNING ? LED_RUNNING : 0u);
}
