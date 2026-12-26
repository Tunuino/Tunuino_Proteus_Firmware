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
// PB4 / LS8 (J102-19) shares the reset NJTRST function. Only release
// the reset AF0 + pull-up configuration, never a configured peripheral.
static inline void ls8_release_reset(bool debugging){
    if(debugging || ((GPIOB->MODER>>8)&3u)!=2u ||
       ((GPIOB->PUPDR>>8)&3u)!=1u || ((GPIOB->AFR[0]>>16)&15u))return;
    GPIOB->BSRR=1u<<20;
    GPIOB->PUPDR=(GPIOB->PUPDR&~(3u<<8))|(2u<<8);
    GPIOB->MODER&=~(3u<<8); // passive input, no driver enabled
}
static void output_init(void){
    RCC->AHB1ENR|=RCC_AHB1ENR_GPIOBEN|RCC_AHB1ENR_GPIOCEN|
                   RCC_AHB1ENR_GPIODEN|RCC_AHB1ENR_GPIOGEN;
    (void)RCC->AHB1ENR;
#ifdef STM32F427xx
    ls8_release_reset((CoreDebug->DHCSR&CoreDebug_DHCSR_C_DEBUGEN_Msk)!=0);
#else
    ls8_release_reset(false);
#endif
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
// Separate from diagnostic GPIO ownership. No USB/profile switch can arm
// this backend. No qualified harness or independent cutout on this build.
typedef struct {
    uint32_t active_high, max_us[24], min_off_us[24];
    bool (*inhibit_ok)(void);
} engine_binding;
static const engine_binding *binding;
static uint32_t engine_mask,engine_on,last_off[24],on_since[24];
static inline void engine_release(void){
    if(engine_mask)output_shutdown();
    engine_mask=engine_on=0;
    binding=0;
}
static inline bool engine_claim(const engine_binding *profile,unsigned count,uint32_t now){
    if(engine_mask||owned||!profile||!count||count>12||!profile->inhibit_ok||
       !profile->inhibit_ok())return false;
    uint32_t mask=(1u<<(2*count))-1;
    if(profile->active_high!=mask)return false;
    for(unsigned i=0;i<2*count;i++){
        if(!profile->max_us[i]||!profile->min_off_us[i]||
           profile->max_us[i]>0x7fffffffu||profile->min_off_us[i]>0x7fffffffu)return false;
        last_off[i]=now;
    }
    if(!output_prepare(mask))return false;
    engine_mask=mask;binding=profile;engine_on=0;
    return true;
}
static inline bool engine_edge(unsigned k,bool high,uint32_t now,uint32_t width){
    if(!binding||k>=24||owned!=engine_mask||!(engine_mask&(1u<<k))||
       !binding->inhibit_ok()||high==((engine_on&(1u<<k))!=0)||
       (high && (!width||width>binding->max_us[k]||now-last_off[k]<binding->min_off_us[k]))||
       (!high && now-on_since[k]>binding->max_us[k])||
       !output_fixture_write(k,high)){
        engine_release();return false;
    }
    if(high)on_since[k]=now;else last_off[k]=now;
    engine_on^=1u<<k;
    return true;
}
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
