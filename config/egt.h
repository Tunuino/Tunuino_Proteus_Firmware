#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Bench only. External analogue channels belong to warnings, never native EGT cut.
typedef struct { uint16_t mv; int16_t deci_c; } egt_point;
typedef enum { EGT_UNKNOWN, EGT_EXTERNAL_ANALOG, EGT_ONBOARD } egt_source;
typedef struct { egt_source source; bool valid; int16_t deci_c; } egt_reading;
egt_reading egt_external(const egt_point *curve,size_t count,uint16_t mv,bool sample_ok);
bool egt_highest(const egt_reading *samples,size_t count,egt_source source,int16_t *value);
bool proteus_f4_native_egt(void);
