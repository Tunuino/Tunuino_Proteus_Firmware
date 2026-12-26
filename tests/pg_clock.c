#include <assert.h>
#include <stdint.h>
static volatile struct {uint32_t BDCR,CFGR,APB1ENR;} r;
static volatile struct {uint32_t CR;} p;
#define RCC (&r)
#define PWR (&p)
#define RCC_BDCR_LSEON 1u
#define RCC_BDCR_LSERDY 2u
#define RCC_BDCR_LSEBYP 4u
#define RCC_BDCR_RTCSEL_0 256u
#define RCC_BDCR_RTCSEL 768u
#define RCC_BDCR_RTCEN 32768u
#define RCC_BDCR_BDRST 65536u
#define RCC_CFGR_MCO1 (3u<<21)
#define RCC_CFGR_MCO1_0 (1u<<21)
#define RCC_APB1ENR_PWREN (1u<<28)
#define PWR_CR_DBP 256u
#include "../inputs/pg_clock.h"
int main(void){
    for(unsigned n=0;n<4;n++){
        unsigned apb=8u|((n&1)?RCC_APB1ENR_PWREN:0);
        unsigned cr=16u|((n&2)?PWR_CR_DBP:0);
        r.APB1ENR=apb;p.CR=cr;
        for(unsigned sel=0;sel<4;sel++)for(unsigned on=0;on<2;on++){
            unsigned base=(sel<<8)|(on<<15);
            r.BDCR=base|5;
            pg_release_unused_lse();
            assert(r.BDCR==(base|((on&&sel==1)?5u:0u)));
            assert(p.CR==cr && r.APB1ENR==apb);
        }
    }
    r.BDCR=7;
    pg_release_unused_lse();
    assert(r.BDCR==6); // stuck ready: keep bypass, PG remains invalid
    r.CFGR=RCC_CFGR_MCO1_0;r.BDCR=1;
    pg_release_unused_lse();
    assert(r.BDCR==1);
    r.CFGR=0;r.BDCR=RCC_BDCR_BDRST|1;
    pg_release_unused_lse();
    assert(r.BDCR==(RCC_BDCR_BDRST|1));
}
