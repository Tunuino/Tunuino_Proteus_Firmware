#pragma once
#include "../inputs/acquisition.h"
#include <stdint.h>
#include <stddef.h>

enum { REQUEST_LEN=14, RESPONSE_LEN=38 };
typedef struct { uint8_t bytes[REQUEST_LEN]; size_t used; uint8_t bad_crc, boot_version; uint32_t app_crc, uptime_ms, accepted, crc_errors; const input_frame *inputs; } parser_t;
int identity_feed(parser_t *state, uint8_t byte, const uint8_t uid[12], uint8_t response[RESPONSE_LEN]);
