#pragma once
#include "egt.h"

enum { WARN_RPM, WARN_MAP, WARN_CLT, WARN_LAMBDA, WARN_DUTY, WARN_EGT, WARN_VOLTAGE, WARN_COUNT };
typedef struct { int32_t value[WARN_COUNT]; } warning_limits;
typedef struct {
    int32_t rpm,map,clt,lambda,target,duty,voltage;
    uint8_t valid;
    bool running,target_valid;
    const egt_reading *external;
    size_t count;
} warning_sample;
typedef struct { uint8_t flags; bool lamp_requested; } warning_result;
bool warnings_decode(warning_limits *,const uint8_t *,size_t);
bool warnings_evaluate(const warning_limits *,const warning_sample *,warning_result *);
