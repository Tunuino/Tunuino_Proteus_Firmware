#pragma once
#include <stdint.h>

// Proteus v0.7 U1501 pins 9/8 are PG1/PG2, not a 32 kHz crystal.
// Called once before acquisition. Never reset the backup domain, change
// RTCSEL, or stop LSE when selected by an enabled RTC or MCO1.
#define PG_LSE_MASK (RCC_BDCR_LSEON|RCC_BDCR_LSERDY|RCC_BDCR_LSEBYP)
static inline void pg_release_unused_lse(void){
    uint32_t bd=RCC->BDCR;
    if(!(bd&PG_LSE_MASK) || (bd&RCC_BDCR_BDRST) ||
       ((bd&RCC_BDCR_RTCEN) && (bd&RCC_BDCR_RTCSEL)==RCC_BDCR_RTCSEL_0) ||
       (RCC->CFGR&RCC_CFGR_MCO1)==RCC_CFGR_MCO1_0)return;
    uint32_t enabled=RCC->APB1ENR&RCC_APB1ENR_PWREN;
    RCC->APB1ENR|=RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    uint32_t unlocked=PWR->CR&PWR_CR_DBP;
    PWR->CR|=PWR_CR_DBP;
    for(unsigned i=0;i<1024 && !(PWR->CR&PWR_CR_DBP);i++){}
    if(PWR->CR&PWR_CR_DBP){
        RCC->BDCR&=~RCC_BDCR_LSEON;
        for(unsigned i=0;i<100000 && (RCC->BDCR&RCC_BDCR_LSERDY);i++){}
        if(!(RCC->BDCR&(RCC_BDCR_LSEON|RCC_BDCR_LSERDY)))
            RCC->BDCR&=~RCC_BDCR_LSEBYP;
        (void)RCC->BDCR;
    }
    if(!unlocked)PWR->CR&=~PWR_CR_DBP;
    (void)PWR->CR;
    if(!enabled)RCC->APB1ENR&=~RCC_APB1ENR_PWREN;
}
