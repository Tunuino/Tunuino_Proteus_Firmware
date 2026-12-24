#pragma once
#include "../inputs/trigger.h"
#include "../inputs/calibration.h"
#include <stdint.h>
#include <stddef.h>

enum { REQUEST_LEN=14, RESPONSE_LEN=38 };
typedef struct { uint8_t bytes[REQUEST_LEN]; size_t used; uint8_t bad_crc, boot_version; uint32_t app_crc, uptime_ms, accepted, crc_errors; const input_frame *inputs; const sensor_report *sensors; const trig_report *trigger; int (*saved)(unsigned *,unsigned *); bool (*configure)(trig_settings); } parser_t;
int identity_feed(parser_t *state, uint8_t byte, const uint8_t uid[12], uint8_t response[RESPONSE_LEN]);
