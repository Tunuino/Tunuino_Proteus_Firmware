#pragma once
#include "trigger.h"
#include "../config/engine.h"
bool continuous_start(const uint8_t *,const struct engine_settings *,const trig_report *,unsigned,unsigned);
void timed_init(void);
void timed_cancel(void);
void timed_edge(uint32_t,const trig_report *);
bool timed_start(const uint8_t *,const trig_report *,bool);
void timed_status(uint8_t *);

bool timed_busy(void);
