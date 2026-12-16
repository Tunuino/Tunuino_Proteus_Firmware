#include "stm32f4xx.h"
#include "tusb.h"
#include "identity.h"
#include "package.h"
#ifdef LOADER
void boot_start(void);
void boot_poll(uint32_t now);
void boot_abort(void);
#define USB_PID 0x4002
#define USB_NAME "Tunuino F427 Bootloader"
#else
#define USB_PID 0x4001
#define USB_NAME "Tunuino Proteus F4"
static uint8_t enter[18];
static unsigned used;
static void check_request(uint8_t b) {
    static const uint8_t cmd[]={0,12,'T','U','N','U','I','N','O',':','B','O','O','T',0x93,0xb2,0xb6,0x40};
    enter[used++]=b;
    if(used<sizeof enter) return;
    if(!memcmp(enter,cmd,sizeof enter)) {
        tud_disconnect();
        REQUEST[0]=REQUEST_MAGIC;
        REQUEST[1]=~REQUEST_MAGIC;
        __DSB();
        NVIC_SystemReset();
    }
    memmove(enter,enter+1,--used);
}
#endif
#include <string.h>

static volatile uint32_t ticks;
static uint8_t uid[12];
static char serial[25];
#ifndef LOADER
static parser_t parser;
static uint8_t reply[RESPONSE_LEN];
static size_t pending;
#endif

void SysTick_Handler(void) { ++ticks; }
uint32_t tusb_time_millis_api(void) { return ticks; }
void OTG_FS_IRQHandler(void) { tud_int_handler(0); }
void tud_umount_cb(void) {
#ifdef LOADER
    boot_abort();
#else
    used=parser.used=pending=0;
#endif
}
void tud_mount_cb(void) { tud_umount_cb(); }

static const tusb_desc_device_t device={
    .bLength=sizeof(tusb_desc_device_t),.bDescriptorType=TUSB_DESC_DEVICE,
    .bcdUSB=0x0200,.bDeviceClass=TUSB_CLASS_MISC,.bDeviceSubClass=MISC_SUBCLASS_COMMON,
    .bDeviceProtocol=MISC_PROTOCOL_IAD,.bMaxPacketSize0=64,
    .idVendor=0xcafe,.idProduct=USB_PID,.bcdDevice=0x0100,
    .iManufacturer=1,.iProduct=2,.iSerialNumber=3,.bNumConfigurations=1
};
static const uint8_t config[]={
    TUD_CONFIG_DESCRIPTOR(1,2,0,TUD_CONFIG_DESC_LEN+TUD_CDC_DESC_LEN,0,100),
    TUD_CDC_DESCRIPTOR(0,0,0x81,8,0x02,0x82,64)
};
const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t*)&device; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t index) { return index?NULL:config; }
const uint16_t *tud_descriptor_string_cb(uint8_t index,uint16_t language) {
    (void)language;
    static uint16_t result[32];
    const char *names[]={"","Tunuino",USB_NAME,serial};
    if(index>=4) return NULL;
    unsigned n=1;
    if(!index) result[1]=0x409;
    else {
        n=strlen(names[index]);
        for(unsigned i=0;i<n;i++) result[1+i]=names[index][i];
    }
    result[0]=(TUSB_DESC_STRING<<8)|(2*n+2);
    return result;
}

static void usb_clock(void) {
    // PCB 0.7 Y1501: 8 MHz. VCO 192 MHz, SYSCLK 96 MHz, USB 48 MHz.
    RCC->CR|=RCC_CR_HSEON;
    while(!(RCC->CR&RCC_CR_HSERDY)) {}
    FLASH->ACR=FLASH_ACR_LATENCY_3WS|FLASH_ACR_ICEN|FLASH_ACR_DCEN;
    RCC->CFGR=RCC_CFGR_PPRE1_DIV4|RCC_CFGR_PPRE2_DIV2;
    RCC->PLLCFGR=8u|(192u<<6)|RCC_PLLCFGR_PLLSRC_HSE|(4u<<24);
    RCC->CR|=RCC_CR_PLLON;
    while(!(RCC->CR&RCC_CR_PLLRDY)) {}
    RCC->CFGR|=RCC_CFGR_SW_PLL;
    while((RCC->CFGR&RCC_CFGR_SWS)!=RCC_CFGR_SWS_PLL) {}
    SystemCoreClock=96000000;
    SysTick_Config(SystemCoreClock/1000);
    RCC->AHB1ENR|=RCC_AHB1ENR_GPIOAEN;
    RCC->AHB2ENR|=RCC_AHB2ENR_OTGFSEN;
    (void)RCC->AHB2ENR;
    // Configure only PA11 and PA12, USB FS AF10.
    GPIOA->AFR[1]=(GPIOA->AFR[1]&~(0xffu<<12))|(0xaau<<12);
    GPIOA->OSPEEDR|=15u<<22;
    GPIOA->MODER=(GPIOA->MODER&~(15u<<22))|(10u<<22);
    USB_OTG_FS->GCCFG|=USB_OTG_GCCFG_NOVBUSSENS;
}

int main(void) {
#ifdef LOADER
    boot_start();
#else
    SCB->VTOR=APP;
    __DSB(); __ISB();
#endif
    usb_clock();
    for(unsigned i=0;i<12;i++) {
        const char hex[]="0123456789ABCDEF";
        uid[i]=((volatile const uint8_t*)UID_BASE)[i];
        serial[2*i]=hex[uid[i]>>4];
        serial[2*i+1]=hex[uid[i]&15];
    }
    tusb_init();
    for(;;) {
        tud_task();
        if(!tud_mounted()) continue;
#ifdef LOADER
        boot_poll(ticks);
#else
        while(!pending && tud_cdc_available()) {
            int32_t b=tud_cdc_read_char();
            if(b<0) break;
            check_request((uint8_t)b);
            if(identity_feed(&parser,(uint8_t)b,uid,reply)) pending=RESPONSE_LEN;
        }
        if(pending) {
            pending-=tud_cdc_write(reply+RESPONSE_LEN-pending,pending);
            tud_cdc_write_flush();
        }
#endif
    }
}
