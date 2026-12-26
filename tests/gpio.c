#include <assert.h>
#include <stdint.h>
#include <string.h>
#define GPIO_MODEL
typedef struct {uint32_t MODER,OTYPER,IDR,BSRR;} GPIO_TypeDef;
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
int main(void){
    output_init();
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
    assert(!output_prepare(0) && !output_prepare(1u<<24));
}
