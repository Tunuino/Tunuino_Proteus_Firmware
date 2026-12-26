#include "stm32f4xx.h"
#include "pg_clock.h"
#include "acquisition.h"
#include "baro.h"
#include "calibration.h"
static sensor_state sensors;
const sensor_report *sensor_latest(void) { return &sensors.report; }

// PC15/14 carry active-low PG faults. Do not silently disable an RTC clock.
unsigned bench_pg_owner(void){
    return ((RCC->BDCR&PG_LSE_MASK)?1u:0u) |
           ((GPIOC->MODER&0xf0000000u)?2u:0u);
}
static input_scan scan;
static uint32_t started;
static bool busy,settling=true;
static ADC_TypeDef *active;

static void mode(GPIO_TypeDef *port,uint32_t mask,uint32_t bits) {
    port->PUPDR &= ~mask;
    port->MODER=(port->MODER & ~mask)|bits;
}
void inputs_init(uint32_t now) {
    RCC->AHB1ENR|=RCC_AHB1ENR_GPIOAEN|RCC_AHB1ENR_GPIOBEN|RCC_AHB1ENR_GPIOCEN|
        RCC_AHB1ENR_GPIOEEN|RCC_AHB1ENR_GPIOFEN;
    (void)RCC->AHB1ENR;
    mode(GPIOA,0xffff,0xffff); // A0..7, leave USB untouched
    mode(GPIOB,15,15);
    pg_release_unused_lse();
    mode(GPIOC,0xf0003fff,0xfff); // C0..5 analog, C6/C14/C15 input
    mode(GPIOE,(3u<<14)|(3u<<16)|(0x3ffu<<22),0);
    mode(GPIOF,0xf00,0xf00);
    RCC->APB2ENR|=RCC_APB2ENR_ADC1EN|RCC_APB2ENR_ADC3EN;
    (void)RCC->APB2ENR;
    ADC->CCR=ADC_CCR_ADCPRE_0; // 48 MHz APB2 / 4
    ADC_TypeDef *adcs[]={ADC1,ADC3};
    for(unsigned i=0;i<2;i++) {
        ADC_TypeDef *a=adcs[i];
        a->CR1=0;
        a->SMPR2=0x3fffffff;
        a->SMPR1=0x3ffff; // channels 10..15, 480 sample cycles
        a->SQR1=0;
        a->CR2=ADC_CR2_ADON;
    }
    baro_init();
    started=now;
}
const input_frame *inputs_latest(void) { return scan.complete?&scan.latest:0; }
void inputs_poll(uint32_t now) {
    if(busy) {
        uint32_t sr=active->SR;
        if(!(sr&(ADC_SR_EOC|ADC_SR_OVR)) && now-started<2) return;
        bool good=(sr&ADC_SR_EOC) && !(sr&ADC_SR_OVR);
        uint32_t sample=active->DR;
        active->SR=0;
        input_push(&scan,good?sample:65535,now,input_levels(GPIOC->IDR,GPIOE->IDR));
        busy=false;
        if(!scan.next && baro_poll(now,&scan.latest.pressure)) scan.latest.valid|=1u<<19;
        if(!scan.next && bench_pg_owner()) scan.latest.valid&=~(1u<<18);
        if(!scan.next) sensors_step(&sensors,&scan.latest,board_profiles);
        if(!good) {
            active->CR2=0;
            active->CR2=ADC_CR2_ADON;
            settling=true;
            started=now;
            return;
        }
    }
    if(settling && now-started<2) return;
    settling=false;

    if(scan.complete && !scan.next && now-scan.latest.ms<10) return;
    active=scan.next<16?ADC1:ADC3;
    active->SQR3=adc_channel(scan.next);
    active->SR=0;
    active->CR2|=ADC_CR2_SWSTART;
    started=now;
    busy=true;
}
