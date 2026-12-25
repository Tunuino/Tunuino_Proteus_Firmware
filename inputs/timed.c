// TIM2 CC1 is interrupt-only. CC1E stays clear. State bits are RAM, never pins.
#include "timed.h"
#ifdef STM32F427xx
#include "stm32f4xx.h"
static unsigned lock(void){unsigned key=__get_PRIMASK();__disable_irq();return key;}
static void release(unsigned key){__set_PRIMASK(key);}
static uint32_t clock_us(void){return TIM2->CNT;}
static void disable_compare(void){TIM2->DIER&=~TIM_DIER_CC1IE;TIM2->SR=~TIM_SR_CC1IF;}
static void compare(uint32_t t){
    TIM2->CCR1=t;
    TIM2->SR=~TIM_SR_CC1IF;
    TIM2->DIER|=TIM_DIER_CC1IE;
    // A close deadline may have passed while programming CCR1.
    if((int32_t)(clock_us()-t)>=0)NVIC_SetPendingIRQ(TIM2_IRQn);
}
void timed_init(void){
    disable_compare();
    NVIC_SetPriority(TIM2_IRQn,5);
    NVIC_EnableIRQ(TIM2_IRQn);
}
#else
static unsigned lock(void){return 0;}
static void release(unsigned key){(void)key;}
uint32_t sim_now,sim_compare;
static uint32_t clock_us(void){return sim_now;}
static void disable_compare(void){sim_compare=0;}
static void compare(uint32_t t){sim_compare=t;}
void timed_init(void){}
#endif
enum { IDLE, RUNNING, DONE, SYNC_LOST, LATE, BAD_PAIR };
typedef struct {uint32_t at,mask;bool end;} event;
static event events[48];
static volatile unsigned state,index_next,count,peak,channels;
static unsigned losses;
static bool need_phase;
static uint32_t edge;
static uint32_t be(const uint8_t *p){
    return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];
}
static void finish(unsigned result){
    disable_compare();
    channels=0;
    state=result;
}
void timed_cancel(void){
    unsigned key=lock();
    if(state==RUNNING)finish(SYNC_LOST);
    release(key);
}
void timed_edge(uint32_t at,const trig_report *r){
    edge=at;
    if(state==RUNNING && (!r->enabled || !r->sync || !r->rpm || r->fault ||
       r->losses!=losses || (need_phase && !r->phase))) timed_cancel();
}
void TIM2_IRQHandler(void){
    disable_compare();
    while(state==RUNNING){
        event e=events[index_next];
        int32_t late=(int32_t)(clock_us()-e.at);
        if(late<0){compare(e.at);return;}
        if((unsigned)late>peak)peak=late;
        if(late>100){finish(LATE);return;}
        if(((channels&e.mask)!=0)!=e.end){finish(BAD_PAIR);return;}
        channels^=e.mask;
        if(++index_next==count){finish(channels?BAD_PAIR:DONE);return;}
    }
}
// Main loop only. Move a missed start and its matching end together to
// the next revolution (two-stroke) or next pair of revolutions (four-stroke).
bool timed_start(const uint8_t *plan,const trig_report *r,bool phase){
    if(state==RUNNING || !r || !r->enabled || !r->sync || !r->rpm || r->fault ||
       (phase&&!r->phase) || plan[0]!=2 || !plan[1] || plan[1]>48)return false;
    uint32_t period=be(plan+4),elapsed=clock_us()-edge;
    if(!period || period>120000000 || elapsed>=period)return false;
    uint32_t moved=0,active=0;
    for(unsigned i=0;i<plan[1];i++){
        const uint8_t *p=plan+24+8*i;
        unsigned cyl=p[4],kind=p[5];
        if(!cyl || cyl>12 || kind>3)return false;
        uint32_t bit=1u<<(2*(cyl-1)+kind/2),dt=be(p);
        if(dt>=2*period || ((active&bit)!=0)!=(bool)(kind&1))return false;
        active^=bit;
        if(!(kind&1) && dt<=elapsed+100)moved|=bit;
        if(moved&bit)dt+=period;
        event e={edge+dt,bit,kind&1};
        unsigned j=i;
        while(j && (int32_t)(events[j-1].at-e.at)>0){events[j]=events[j-1];j--;}
        events[j]=e;
    }
    if(active)return false;
    unsigned key=lock();
    losses=r->losses;need_phase=phase;
    count=plan[1];index_next=peak=channels=0;
    state=RUNNING;
    compare(events[0].at);
    release(key);
    return true;
}
void timed_status(uint8_t *p){
    unsigned key=lock();
    p[0]=state;p[1]=index_next;p[2]=count;p[3]=0;
    for(unsigned i=0;i<4;i++)p[4+i]=peak>>(24-8*i);
    release(key);
}
