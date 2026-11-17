/* Copyright (c) 2026 Tunuino. Independent second cam controller configuration. */
#ifndef TUNUINO_VVT2_H
#define TUNUINO_VVT2_H
#include "tunuino/vvt.h"
bool tunuino_vvt2_decode(const uint8_t page[256],tunuino_vvt_config *config);
bool tunuino_vvt2_allowed(const uint8_t control[256],const uint8_t header[256],
    const uint8_t auxiliary[256],const uint8_t first_control[256]);
#endif
