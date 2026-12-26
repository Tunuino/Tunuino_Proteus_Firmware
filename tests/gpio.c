#include <assert.h>
#include <stdint.h>
#include <string.h>
#define GPIO_MODEL
typedef struct {uint32_t MODER,OTYPER,IDR,BSRR,PUPDR,AFR[2];} GPIO_TypeDef;
static GPIO_TypeDef ports[4];
static struct {uint32_t AHB1ENR;} clocks;
#define GPIOB (ports+0)
#define GPIOC (ports+1)
#define GPIOD (ports+2)
#define GPIOG (ports+3)
#define RCC (&clocks)
#define RCC_AHB1ENR_GPIOBEN 2
#define RCC_AHB1ENR_GPIOCEN 4
#define RCC_AHB1ENR_GPIODEN 8
#define RCC_AHB1ENR_GPIOGEN 64
#include "../inputs/outputs.h"
static bool interlock;
static bool permit(void){return interlock;}
int main(void){
    GPIOB->MODER=0x280;
    GPIOB->PUPDR=0x100;
    ls8_release_reset(true);
    assert(output_conflicts()==(1u<<14));
    GPIOB->AFR[0]=1u<<16;
    output_init();
    assert(GPIOB->MODER==0x280 && GPIOB->BSRR==0);
    GPIOB->AFR[0]=0;
    output_init();
    assert(GPIOB->MODER==0x80 && GPIOB->PUPDR==0x200 && GPIOB->BSRR==(1u<<20));
    assert(!output_conflicts());
    assert(clocks.AHB1ENR==78);
    const char *letters="BCDG";
    const char *bank="DDGDGCGCGCGGGGBGBGBGBGBG";
    unsigned pin[]={7,4,9,3,10,9,11,8,12,7,13,8,14,7,4,6,5,5,6,4,7,3,8,2};
    for(unsigned k=0;k<24;k++){
        GPIO_TypeDef *p=ports+(strchr(letters,bank[k])-letters);
        assert(pins[k].port==p && pins[k].pin==pin[k]);
        unsigned bit=1u<<k;
        memset(ports,0,sizeof ports);
        latched_high=0;
        output_write(k,true);
        assert(!p->BSRR && !p->MODER);
        p->IDR=1u<<pin[k];
        assert(output_sample()==bit);
        p->IDR=0;
        assert(!output_prepare(bit));
        latched_high=0;
        p->MODER=2u<<(2*pin[k]);
        assert(!output_prepare(bit));
        assert(output_conflicts()==bit);
        p->MODER=0;
        assert(!output_conflicts());
        assert(output_prepare(bit));
        assert(output_conflicts()==bit);
        assert(p->BSRR==(1u<<(16+pin[k])));
        assert(output_fixture_write(k,true) && p->BSRR==(1u<<pin[k]));
        fixture_release(k,1u<<pin[k]);
        assert(!owned && !p->MODER && p->OTYPER==(1u<<pin[k]) && p->BSRR==(1u<<(16+pin[k])));
        assert(output_prepare(bit));
        assert(!output_fixture_write(24,true) && !owned && p->BSRR==(1u<<(16+pin[k])));
    }
    memset(ports,0,sizeof ports);
    latched_high=0;
    engine_binding hw={.active_high=3,.inhibit_ok=permit};
    hw.max_us[0]=hw.max_us[1]=100;
    hw.min_off_us[0]=hw.min_off_us[1]=50;
    assert(!engine_claim(NULL,1,0) && !engine_claim(&hw,1,0));
    interlock=true;
    assert(engine_claim(&hw,1,0));
    assert(engine_edge(0,true,50,80) && engine_edge(1,true,60,90));
    assert(engine_edge(0,false,130,0));
    interlock=false;
    assert(!engine_edge(1,false,150,0)&&!owned&&!engine_on);
    assert(GPIOD->BSRR==(1u<<20));
    interlock=true;
    memset(ports,0,sizeof ports);
    assert(engine_claim(&hw,1,0xfffffff0u));
    assert(!engine_edge(1,true,0x30,101) && !owned);
    memset(ports,0,sizeof ports);
    assert(engine_claim(&hw,1,0));
    assert(!engine_edge(0,true,49,10)&&!owned);
    memset(ports,0,sizeof ports);
    assert(engine_claim(&hw,1,0));
    assert(engine_edge(1,true,60,99));
    assert(!engine_edge(1,false,161,0)&&!owned);
    assert(!output_prepare(0) && !output_prepare(1u<<24));
}
