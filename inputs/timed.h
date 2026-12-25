#pragma once
#include "trigger.h"
void timed_init(void);
void timed_cancel(void);
void timed_edge(uint32_t,const trig_report *);
bool timed_start(const uint8_t *,const trig_report *,bool);
void timed_status(uint8_t *);
