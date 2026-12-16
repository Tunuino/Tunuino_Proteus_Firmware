#include "package.h"
#include "stm32f4xx.h"
#include "tusb.h"
#include <string.h>

static uint8_t staging[SLOT_SIZE] __attribute__((aligned(4)));
static uint8_t command[12];
static uint32_t have, need, last;
static int ready;
static const uint8_t *const installed=(const uint8_t*)SLOT;

void boot_abort(void) { have=need=ready=0; }

void boot_start(void) {
    int requested=REQUEST[0]==REQUEST_MAGIC && REQUEST[1]==~REQUEST_MAGIC;
    REQUEST[0]=REQUEST[1]=0;
    if(requested || !image_valid(installed,SLOT_SIZE)) return;
    // Before USB, PLL, SysTick or any peripheral interrupts have been enabled.
    SCB->VTOR=APP;
    __DSB(); __ISB();
    const uint32_t *v=(const uint32_t*)APP;
    __asm volatile("msr msp, %0\n bx %1"::"r"(v[0]),"r"(v[1]):"memory");
    __builtin_unreachable();
}

static int flash_done(void) {
    while(FLASH->SR & FLASH_SR_BSY) {}
    return !(FLASH->SR & (FLASH_SR_PGSERR|FLASH_SR_PGPERR|FLASH_SR_PGAERR|
                          FLASH_SR_WRPERR|FLASH_SR_OPERR|FLASH_SR_RDERR));
}

static int store_word(uint32_t offset) {
    if((offset&3) || offset>SLOT_SIZE-4) return 0;
    uint32_t value;
    memcpy(&value,staging+offset,4);
    if(value==0xffffffffu) return 1;
    volatile uint32_t *dst=(volatile uint32_t*)(SLOT+offset);
    FLASH->CR=FLASH_CR_PSIZE_1|FLASH_CR_PG;
    *dst=value;
    __DSB();
    return flash_done() && *dst==value;
}

// Only sectors 2,3,4 (0x08008000..0x0801ffff). Program magic last.
static int commit(void) {
    if(!ready || need!=have || need>sizeof staging || !image_valid(staging,need)) return 0;
    __disable_irq();
    uint32_t acr=FLASH->ACR;
    FLASH->ACR=acr & ~(FLASH_ACR_DCEN|FLASH_ACR_ICEN);
    FLASH->ACR|=FLASH_ACR_DCRST|FLASH_ACR_ICRST;
    FLASH->ACR&=~(FLASH_ACR_DCRST|FLASH_ACR_ICRST);
    FLASH->KEYR=0x45670123;
    FLASH->KEYR=0xcdef89ab;
    int ok=!(FLASH->CR & FLASH_CR_LOCK);
    FLASH->SR=FLASH_SR_PGSERR|FLASH_SR_PGPERR|FLASH_SR_PGAERR|FLASH_SR_WRPERR|
              FLASH_SR_OPERR|FLASH_SR_RDERR|FLASH_SR_EOP;
    for(unsigned sector=2;ok && sector<=4;sector++) {
        FLASH->CR=FLASH_CR_PSIZE_1|FLASH_CR_SER|(sector<<FLASH_CR_SNB_Pos);
        FLASH->CR|=FLASH_CR_STRT;
        __DSB();
        ok=flash_done();
    }
    for(unsigned i=4;ok && i<need;i+=4) ok=store_word(i);
    if(ok && !memcmp(installed+4,staging+4,need-4)) ok=store_word(0);
    else ok=0;
    FLASH->CR=FLASH_CR_LOCK;
    FLASH->ACR=acr;
    __DSB(); __ISB();
    __enable_irq();
    return ok && image_valid(installed,SLOT_SIZE);
}

void boot_poll(uint32_t now) {
    if((have || need) && now-last>10000u) boot_abort();
    while(tud_cdc_available()) {
        last=now;
        if(need && !ready) {
            uint32_t count=tud_cdc_read(staging+have,need-have);
            if(!count) return;
            have+=count;
            if(have!=need) continue;
            uint32_t n;
            memcpy(&n,staging+16,4);
            if(!image_valid(staging,need) || n!=need-HEADER) {
                boot_abort();
                tud_cdc_write_str("INVALID\n");
            } else {
                ready=1;
                have=0;
                tud_cdc_write_str("READY\n");
            }
        } else {
            int32_t b=tud_cdc_read_char();
            if(b<0) return;
            command[have++]=(uint8_t)b;
            if(have<sizeof command) continue;
            have=0;
            if(!memcmp(command,"TNINFO000001",12)) {
                boot_abort();
                tud_cdc_write_str("TUNUINO F427 0.7 BOOT 1\n");
            } else if(!ready && !memcmp(command,"TNUPDATE",8)) {
                memcpy(&need,command+8,4);
                if(need<HEADER+428 || need>SLOT_SIZE) boot_abort();
                tud_cdc_write_str(need?"SEND\n":"INVALID\n");
            } else if(ready && !memcmp(command,"TNCOMMIT",8) && !memcmp(command+8,staging+20,4)) {
                have=need;
                if(commit()) NVIC_SystemReset();
                boot_abort();
                tud_cdc_write_str("FAILED\n");
            } else boot_abort();
        }
        tud_cdc_write_flush();
    }
}
