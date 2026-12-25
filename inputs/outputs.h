#pragma once
#include <stdint.h>
#include <stdbool.h>
// Proteus F427 v0.7. Interleaved LS / IGN, in cylinder order, not firing order.
// No USB command configures physical pins. Production binding requires a
// verified harness, active levels and independent hardware shutdown.
#ifdef STM32F427xx
typedef struct {GPIO_TypeDef *port;unsigned pin;} output_pin;
static const output_pin pins[24]={
    {GPIOD,7},{GPIOD,4},{GPIOG,9},{GPIOD,3},{GPIOG,10},{GPIOC,9},
    {GPIOG,11},{GPIOC,8},{GPIOG,12},{GPIOC,7},{GPIOG,13},{GPIOG,8},
    {GPIOG,14},{GPIOG,7},{GPIOB,4},{GPIOG,6},{GPIOB,5},{GPIOG,5},
    {GPIOB,6},{GPIOG,4},{GPIOB,7},{GPIOG,3},{GPIOB,8},{GPIOG,2}
};
static const uint32_t verified_mask=0;
static const uint32_t active_low_mask=0;
static void output_write(unsigned k,bool high){
    if(k>=24 || !(verified_mask&(1u<<k)))return;
    output_pin p=pins[k];
    bool level=high!=((active_low_mask&(1u<<k))!=0);
    p.port->BSRR=1u<<(p.pin+(level?0:16));
}
#else
uint32_t sim_pins;
static void output_write(unsigned k,bool high){
    if(high)sim_pins|=1u<<k;
    else sim_pins&=~(1u<<k);
}
#endif
