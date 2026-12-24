#include "notes.h"
#include "stm32f4xx.h"
#include <string.h>

static unsigned sector(unsigned bank) {
    return bank>=4?bank+2:8+(bank^2u);
}
const note_t *note_bank(unsigned bank) {
    return (const note_t*)(0x08040000u+(sector(bank)-6u)*0x20000u);
}
#define ERRORS (FLASH_SR_PGSERR|FLASH_SR_PGPERR|FLASH_SR_PGAERR|FLASH_SR_WRPERR|FLASH_SR_SOP|FLASH_SR_RDERR)
static int done(void) {
    while(FLASH->SR & FLASH_SR_BSY) {}
    return !(FLASH->SR & ERRORS);
}
int note_program(unsigned bank,unsigned slot,const note_t *entry,int erase) {
    if(bank>5 || slot>=COUNT || (erase && slot)) return 0;
    volatile uint32_t *dst=(volatile uint32_t*)(note_bank(bank)+slot);
    uint32_t mask=__get_PRIMASK();
    __disable_irq();
    uint32_t acr=FLASH->ACR;
    FLASH->ACR=acr & ~(FLASH_ACR_DCEN|FLASH_ACR_ICEN);
    FLASH->ACR|=FLASH_ACR_DCRST|FLASH_ACR_ICRST;
    FLASH->ACR&=~(FLASH_ACR_DCRST|FLASH_ACR_ICRST);
    FLASH->KEYR=0x45670123;
    FLASH->KEYR=0xcdef89ab;
    int ok=!(FLASH->CR & FLASH_CR_LOCK);
    FLASH->SR=ERRORS|FLASH_SR_EOP;
    if(ok && erase) {
        FLASH->CR=FLASH_CR_PSIZE_1|FLASH_CR_SER|(sector(bank)<<FLASH_CR_SNB_Pos);
        FLASH->CR|=FLASH_CR_STRT;
        __DSB();
        ok=done();
    }
    // Program the validity word last, keeping the previous record intact.
    for(unsigned i=0;ok && i<sizeof *entry/4;i++) {
        uint32_t v;
        memcpy(&v,(const uint8_t*)entry+4*i,4);
        if(dst[i]!=UINT32_MAX) { ok=0; break; }
        if(v==UINT32_MAX) continue;
        FLASH->CR=FLASH_CR_PSIZE_1|FLASH_CR_PG;
        dst[i]=v;
        __DSB();
        ok=done() && dst[i]==v;
    }
    FLASH->CR=FLASH_CR_LOCK;
    FLASH->ACR=acr;
    __DSB(); __ISB();
    __set_PRIMASK(mask);
    return ok;
}

int challenge(uint8_t *dst) {
    RCC->AHB2ENR|=RCC_AHB2ENR_RNGEN;
    (void)RCC->AHB2ENR;
    RNG->CR=RNG_CR_RNGEN;
    for(unsigned i=0;i<4;i++) {
        unsigned wait=100000;
        while(!(RNG->SR & RNG_SR_DRDY) && --wait) {}
        if(!wait || (RNG->SR & (RNG_SR_CECS|RNG_SR_SECS))) return 0;
        uint32_t word=RNG->DR;
        memcpy(dst+4*i,&word,4);
    }
    return 1;
}
