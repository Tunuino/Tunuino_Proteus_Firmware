/* Copyright (c) 2026 Tunuino. Dedicated Proteus H-bridge adapter. */
#ifndef TUNUINO_BOARD_ETB_H
#define TUNUINO_BOARD_ETB_H
#include "tunuino/device.h"
void board_etb_start(void);
void board_etb_restore(const tunuino_device *device);
void board_etb_arm(void);
void board_etb_stop(void);
bool board_etb_idle(void);
bool board_etb_enabled(void);
bool board_etb_primary_tps(const tunuino_device *device,uint16_t *position);
/* Called with the system lock held, from the same loop as engine outputs. */
bool board_etb_update(tunuino_device *device,uint32_t now,bool armed,bool running);
bool board_etb_command(tunuino_device *device,const uint8_t *request,size_t length,
 uint8_t *out,size_t capacity,size_t *written);
#endif
