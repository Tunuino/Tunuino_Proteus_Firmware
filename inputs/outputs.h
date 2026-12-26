#pragma once
#include <stdint.h>
#include <stdbool.h>
// Proteus F427 v0.7. Interleaved LS / IGN, in cylinder order, not firing order.
// Only the isolated single-shot diagnostic may temporarily own one pin. Production binding requires a
// verified harness, active levels and independent hardware shutdown.
#if defined(STM32F427xx) || defined(GPIO_MODEL)
typedef struct {GPIO_TypeDef *port;unsigned pin;} output_pin;
static const output_pin pins[24]={
#define ROUTE(c,t,b,p,j) {GPIO##b,p},
#include "../config/proteus_pins.inc"
#undef ROUTE
};
static uint32_t latched_high;
static void output_init(void){
    RCC->AHB1ENR|=RCC_AHB1ENR_GPIOBEN|RCC_AHB1ENR_GPIOCEN|
                   RCC_AHB1ENR_GPIODEN|RCC_AHB1ENR_GPIOGEN;
    (void)RCC->AHB1ENR;
    // Leave reset pin modes intact, including PB4 debug ownership.
}
static uint32_t output_sample(void){
    uint32_t levels=0;
    for(unsigned k=0;k<24;k++)
        if(pins[k].port->IDR&(1u<<pins[k].pin))levels|=1u<<k;
    latched_high|=levels;
    return levels;
}
static inline uint32_t output_conflicts(void){
    uint32_t mask=0;
    for(unsigned k=0;k<24;k++){
        output_pin p=pins[k];
        if((p.port->MODER>>(2*p.pin))&3u)mask|=1u<<k;
    }
    return mask;
}
// Board layer only. No path from simulated maps or USB to physical enables.
static uint32_t owned;
static inline void output_shutdown(void){
    for(unsigned k=0;k<24;k++)if(owned&(1u<<k))
        pins[k].port->BSRR=1u<<(16+pins[k].pin);
    owned=0;
}
// For an isolated fixture with power independently inhibited. Active-high only.
static inline bool output_prepare(uint32_t selected){
    if(owned || !selected || selected>>24 || ((output_sample()|latched_high)&selected)){
        output_shutdown();return false;
    }
    for(unsigned k=0;k<24;k++)if(selected&(1u<<k)){
        output_pin p=pins[k];
        if((p.port->MODER>>(2*p.pin))&3u)return false;
    }
    for(unsigned k=0;k<24;k++)if(selected&(1u<<k)){
        output_pin p=pins[k];
        p.port->BSRR=1u<<(16+p.pin);
        p.port->OTYPER&=~(1u<<p.pin);
        p.port->MODER|=1u<<(2*p.pin);
    }
    owned=selected;
    return true;
}
static inline bool output_fixture_write(unsigned k,bool high){
    if(k>=24 || !(owned&(1u<<k))){output_shutdown();return false;}
    output_pin p=pins[k];
    if(((p.port->MODER>>(2*p.pin))&3u)!=1){output_shutdown();return false;}
    p.port->BSRR=1u<<(p.pin+(high?0:16));
    return true;
}
// Return the previously checked input to input mode after forcing low.
static inline void fixture_release(unsigned k,unsigned previous_type){
    output_pin p=pins[k];
    output_shutdown();
    p.port->MODER&=~(3u<<(2*p.pin));
    p.port->OTYPER=(p.port->OTYPER&~(1u<<p.pin))|previous_type;
}
// The normal timing engine remains virtual.
static void output_write(unsigned k,bool high){(void)k;(void)high;}
#else
static uint32_t latched_high;
static uint32_t output_sample(void){return 0;}
uint32_t sim_pins;
static inline uint32_t output_conflicts(void){return 0xffffffu;}
static void output_write(unsigned k,bool high){
    if(high)sim_pins|=1u<<k;
    else sim_pins&=~(1u<<k);
}
#endif
