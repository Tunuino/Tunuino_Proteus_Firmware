#pragma once
#include "engine.h"
#include "../inputs/trigger.h"
bool schedule_preview(const uint8_t *,uint8_t *,const struct engine_settings *,const trig_report *,unsigned,unsigned);

#include "../inputs/calibration.h"
enum { BASE_PLAN=872, LIVE_PLAN=BASE_PLAN+8+4*132 };
void schedule_sample(const sensor_report *,uint32_t);
bool schedule_resolve(uint8_t *);

void maps_discard(void);
bool maps_block(const uint8_t *);

bool maps_restore(const uint8_t *const pages[3],uint8_t *token);

// Main loop only. Never feed preview, USB or synthetic timer results.
enum { AT_SENSOR_OK=1, AT_RUNNING=2, AT_CUT=4, AT_ACCEL=8, AT_WARM=16 };
enum { WB_SIZE=256 };
bool wb_profile_valid(const uint8_t *);
void wb_load(const uint8_t *);
void wb_report(uint8_t *);
// Called once per capture poll. Only the local physical output path may
// publish a completed control cycle, with measured/applied state.
void autotune_capture(const trig_report *r);
typedef struct {
    uint32_t timestamp,adc_ms,edge,losses,correction_milli;
    bool running,warm,wideband_ready,fuel_cut,spark_cut,enrichment;
    bool fuel_confirmed,spark_confirmed;
} control_cycle;
void autotune_applied(const control_cycle *cycle);
void autotune_state(uint8_t *out);
void autotune_report(uint8_t *out,const trig_report *r,bool diagnostic);

bool es_valid(const uint8_t *p);
void es_load(const uint8_t *p);
void es_report(uint8_t *out);
bool es_matches(const uint8_t *plan);
bool es_accept_wb(const uint8_t *profile);
bool es_accept(const uint8_t *p);
