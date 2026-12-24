#pragma once
#include <stdint.h>
#include <stdbool.h>

// AV1..11, AT1..4, battery divider, knock 1/2.
typedef struct {
    uint16_t raw[18], levels;
    uint32_t ms, valid, pressure;
} input_frame;
typedef struct {
    input_frame work, latest;
    unsigned next;
    bool complete;
} input_scan;

static inline unsigned adc_channel(unsigned index) {
    static const uint8_t channels[]={10,11,12,13,0,1,2,3,4,5,6,14,15,8,9,7,14,15};
    return index<18?channels[index]:255;
}
static inline uint16_t input_levels(uint32_t c,uint32_t e) {
    return ((c>>6)&1) | ((e>>10)&6) | ((e>>11)&8) | ((e>>9)&16) |
        ((e>>10)&32) | ((e>>1)&192) | ((c>>7)&256) | ((c>>5)&512);
}
static inline void input_push(input_scan *s,uint32_t value,uint32_t now,uint16_t pins) {
    unsigned i=s->next;
    if(i==0) s->work.valid=0;
    s->work.raw[i]=value<=4095?value:0xffff;
    if(value<=4095) s->work.valid|=1u<<i;
    if(++s->next==18) {
        s->work.ms=now;
        s->work.levels=pins;
        s->work.valid|=1u<<18;
        s->latest=s->work;
        s->next=0;
        s->complete=true;
    }
}
void inputs_init(uint32_t now);
void inputs_poll(uint32_t now);
const input_frame *inputs_latest(void);
