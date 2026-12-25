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
