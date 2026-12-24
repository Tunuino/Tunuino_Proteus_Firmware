#include "stm32f4xx.h"
#include "baro.h"

// Dedicated U9 bus. Open drain, external 1k pull-ups. No unbounded waits.
enum { SCL=1u<<10, SDA=1u<<11 };
static void pause_bus(void) {
    for(volatile unsigned i=0;i<80;i++) __NOP();
}
static void drive(unsigned mask,bool release) {
    GPIOB->BSRR=release?mask:mask<<16;
    pause_bus();
}
static bool high(void) {
    drive(SCL,true);
    return (GPIOB->IDR&SCL)!=0;
}
static bool start(void) {
    drive(SDA,true);
    if(!high() || !(GPIOB->IDR&SDA)) return false;
    drive(SDA,false);
    drive(SCL,false);
    return true;
}
static bool send_byte(uint8_t v) {
    for(unsigned bit=128;bit;bit>>=1) {
        drive(SDA,(v&bit)!=0);
        if(!high()) return false;
        drive(SCL,false);
    }
    drive(SDA,true);
    bool ack=high() && !(GPIOB->IDR&SDA);
    drive(SCL,false);
    return ack;
}
static bool receive(uint8_t *v,bool last) {
    *v=0;
    drive(SDA,true);
    for(unsigned i=0;i<8;i++) {
        if(!high()) return false;
        *v=(*v<<1)|!!(GPIOB->IDR&SDA);
        drive(SCL,false);
    }
    drive(SDA,last);
    if(!high()) return false;
    drive(SCL,false);
    return true;
}
static bool transfer(uint8_t reg,uint8_t *buf,unsigned n) {
    bool ok=start() && send_byte(0xb8) && send_byte(reg);
    if(n) {
        ok=ok && start() && send_byte(0xb9);
        for(unsigned i=0;ok && i<n;i++) ok=receive(buf+i,i+1==n);
    } else ok=ok && send_byte(*buf);
    drive(SCL,false);
    drive(SDA,false);
    bool released=high();
    drive(SDA,true);
    return ok && released && (GPIOB->IDR&SDA);
}
void baro_init(void) {
    GPIOB->OTYPER|=SCL|SDA;
    drive(SCL|SDA,true);
    GPIOB->MODER=(GPIOB->MODER&~(15u<<20))|(5u<<20);
}
bool baro_poll(uint32_t now,uint32_t *pressure) {
    static uint32_t last,stamp,raw;
    static bool ready,valid;
    if(now-last>=100) {
        last=now;
        uint8_t bytes[4]={0};
        if(!ready) {
            uint8_t control=0xc4; // active, 25 Hz, block data update
            ready=transfer(0x0f,bytes,1) && bytes[0]==0xbd && transfer(0x20,&control,0);
            valid=false;
        } else if(!transfer(0x80|0x27,bytes,4)) {
            ready=valid=false;
        } else if(bytes[0]&2) {
            raw=bytes[1]|((uint32_t)bytes[2]<<8)|((uint32_t)bytes[3]<<16);
            valid=raw>=260u*4096 && raw<=1260u*4096;
            stamp=now;
        }
    }
    if(now-stamp>300) valid=false;
    *pressure=valid?raw:0;
    return valid;
}
