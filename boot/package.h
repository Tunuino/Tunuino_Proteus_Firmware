#pragma once
#include <stdint.h>
#include <stddef.h>

#define SLOT 0x08008000u
#define SLOT_SIZE (96u*1024u)
#define HEADER 512u
#define APP (SLOT+HEADER)
#define RAM_TOP 0x2002fff0u
#define REQUEST_MAGIC 0x544e4254u
#define REQUEST ((volatile uint32_t *)RAM_TOP)

uint32_t image_crc(const uint8_t *p,size_t n);
int image_valid(const uint8_t *p,size_t available);
