#pragma once
#include <stdint.h>
#include <stddef.h>

enum { TEXT_SIZE=2032, NOTE_BODY=24+TEXT_SIZE, NOTE_PACKET=NOTE_BODY+6 };
typedef struct {
    uint32_t magic, seq;
    uint8_t text[TEXT_SIZE];
    uint32_t crc, valid;
} note_t;
_Static_assert(sizeof(note_t)==2048, "note layout");
enum { COUNT=64 };
const note_t *note_bank(unsigned bank);
int note_program(unsigned bank,unsigned slot,const note_t *entry,int erase);
int note_feed(uint8_t b,uint32_t now,const uint8_t *uid,uint8_t *out);
void note_reset(void);

void tdc_select(const uint8_t *key);
int tdc_saved(unsigned *offset,unsigned *flip);

int tdc_idle(void);

#include "../inputs/trigger.h"
void tdc_snapshot(const trig_report *report);
