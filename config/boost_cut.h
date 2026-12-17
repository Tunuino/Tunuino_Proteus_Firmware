#pragma once
#include <stdint.h>
#include <stdbool.h>

// Host bench model only. Pressure and axes use tenths, time uses ms.
enum { BC_MODE, BC_TABLE, BC_LEVEL, BC_DELAY, BC_REARM, BC_TPS, BC_DELTA,
       BC_X, BC_Y, BC_COL, BC_ROW=BC_COL+5, BC_CELL=BC_ROW+4, BC_COUNT=BC_CELL+20 };
typedef struct { int32_t v[BC_COUNT]; } boost_config;
typedef struct { int32_t pressure,ethanol,coolant,tps,rpm; unsigned ms; } boost_sample;
typedef struct { unsigned elapsed; int32_t trip_tps; bool latched; } boost_state;
typedef struct { float threshold; bool fuel,ignition; } boost_result;
bool boost_decode(boost_config *,const uint8_t *,unsigned);
bool boost_simulate(const boost_config *,const boost_sample *,boost_state *,boost_result *);
