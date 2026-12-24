#pragma once
#include <stdbool.h>
#include <stdint.h>
void baro_init(void);
bool baro_poll(uint32_t now,uint32_t *pressure);
