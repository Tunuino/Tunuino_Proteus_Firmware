#pragma once
#include <stdbool.h>
#include <stdint.h>

enum source { OFF, D1,D2,D3,D4,D5,D6,VR1,VR2 };
enum trig_fault { TR_OK,TR_CONFIG,TR_TIMEOUT,TR_INTERVAL,TR_COUNT,TR_HOME,TR_OVERFLOW,TR_AMBIGUOUS };
typedef struct {
    unsigned crank,home,teeth,missing,extra;
    bool cam_wheel,falling,home_falling;
} trig_settings;
static inline trig_settings proteus_default_trigger(void) {
    return (trig_settings){.crank=D1,.home=OFF};
}
typedef struct {
    uint32_t rpm,period,losses,edges,homes,noise;
    uint16_t tooth,angle10;
    uint8_t fault;
    bool enabled,sync,phase,monitor;
} trig_report;
static inline unsigned tdc_position(const trig_report *r,unsigned offset,bool flip) {
    return (r->angle10+14400-offset+3600u*flip)%(r->phase?7200u:3600u);
}
typedef struct {
    trig_settings cfg;
    trig_report report;
    uint32_t last,normal,marker,home_time;
    uint32_t cam_last,accepted_at[3];
    unsigned active_inputs,glitches;
    unsigned cam_matches;
    bool cam_started;
    uint32_t intervals[60],sum;
    uint8_t kinds[60];
    uint16_t spans[60];
    unsigned regular,slots,home_slots,home_offset;
    bool seen,candidate,home_seen,home_pending;
} decoder;
bool trigger_setup(decoder *d,trig_settings cfg);
void trigger_edge(decoder *d,uint32_t now,bool home);
unsigned trigger_edges(trig_settings cfg,bool home);
bool trigger_falling(trig_settings cfg,bool home);
unsigned pattern_edges(trig_settings cfg);
void trigger_sample(decoder *d,uint32_t now,bool home,bool falling);
void audi_input(decoder *d,uint32_t now,unsigned channel);
void trigger_tick(decoder *d,uint32_t now);
void trigger_drop(decoder *d,enum trig_fault reason);
void capture_init(void);
const trig_report *capture_poll(void);
bool capture_configure(trig_settings cfg);
