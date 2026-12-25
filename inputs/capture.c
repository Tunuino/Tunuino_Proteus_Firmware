#include "stm32f4xx.h"
#include "trigger.h"

// D1..D6, VR1, VR2. PC6 is the sole C line, all others are E.
static const unsigned lines[]={0,6,11,12,14,13,15,7,8};
static decoder dec;
static volatile uint32_t mask,cam_bit,home_bit,head,tail;
static volatile uint8_t fault;
static volatile struct { uint32_t at; bool cam,home,falling; } queue[128];

static void irq(void) {
    uint32_t t=TIM2->CNT;
    uint32_t bits=EXTI->PR&mask;
    if(!bits) return;
    EXTI->PR=bits;
    uint32_t next=(head+1)&127;
    if(next==tail || (bits&(bits-1))) {
        EXTI->IMR&=~mask;
        fault=next==tail?TR_OVERFLOW:TR_AMBIGUOUS;
        return;
    }
    queue[head].at=t;
    queue[head].cam=(bits&cam_bit)!=0;
    queue[head].home=(bits&home_bit)!=0;
    queue[head].falling=(((bits&(1u<<6))?GPIOC:GPIOE)->IDR&bits)==0;
    __DMB();
    head=next;
}
void EXTI9_5_IRQHandler(void) {irq();}
void EXTI15_10_IRQHandler(void) {irq();}

void capture_init(void) {
    RCC->APB1ENR|=RCC_APB1ENR_TIM2EN;
    RCC->APB2ENR|=RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;
    TIM2->PSC=47; // APB1 24 MHz, timer clock 48 MHz
    TIM2->ARR=0xffffffff;
    TIM2->EGR=TIM_EGR_UG;
    TIM2->CR1=TIM_CR1_CEN;
    NVIC_SetPriority(EXTI9_5_IRQn,5);
    NVIC_SetPriority(EXTI15_10_IRQn,5);
    NVIC_EnableIRQ(EXTI9_5_IRQn);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
    capture_configure(proteus_default_trigger());
}
static uint32_t route(unsigned source,bool falling) {
    if(!source) return 0;
    unsigned line=lines[source],shift=4*(line%4),port=source==D1?2:4;
    uint32_t bit=1u<<line;
    SYSCFG->EXTICR[line/4]=(SYSCFG->EXTICR[line/4]&~(15u<<shift))|(port<<shift);
    EXTI->RTSR=(EXTI->RTSR&~bit)|(falling?0:bit);
    EXTI->FTSR=(EXTI->FTSR&~bit)|(falling?bit:0);
    return bit;
}
bool capture_configure(trig_settings cfg) {
    decoder next;
    if(!trigger_setup(&next,cfg)) return false;
    uint32_t saved=__get_PRIMASK();
    __disable_irq();
    EXTI->IMR&=~mask;
    EXTI->RTSR&=~mask;
    EXTI->FTSR&=~mask;
    EXTI->PR=mask;
    head=tail=fault=0;
    dec=next;
    home_bit=route(cfg.home,cfg.home_falling || (cfg.missing==255 && (cfg.teeth==178 || cfg.teeth==186)));
    cam_bit=0;
    if(cfg.missing==255){
        if(cfg.teeth==124) cam_bit=route(cfg.extra,false);
        if(cfg.teeth==134) cam_bit=route(cfg.extra>>8,false);
        if(cfg.teeth==130) EXTI->FTSR|=home_bit;
    }
    mask=cam_bit|home_bit|route(cfg.crank,cfg.falling);
    unsigned mode=pattern_edges(cfg);
    if(mode){
        uint32_t selected=mode==3?mask:mask&~home_bit;
        if(mode==2) selected=mask;
        if(mode&2) EXTI->FTSR|=selected;
        if(mode==2) EXTI->RTSR&=~selected;
    }
    EXTI->PR=mask;
    EXTI->IMR|=mask;
    __set_PRIMASK(saved);
    return true;
}
const trig_report *capture_poll(void) {
    if(!mask) return &dec.report;
    for(unsigned i=0;i<128 && tail!=head && !fault;i++) {
        __DMB();
        uint32_t t=queue[tail].at;
        bool cam=queue[tail].cam,home=queue[tail].home,falling=queue[tail].falling;
        tail=(tail+1)&127;
        if(cam) audi_input(&dec,t,2);
        else trigger_sample(&dec,t,home,falling);
    }
    uint32_t now=TIM2->CNT;
    if(fault) {
        uint8_t reason=fault;
        tail=head;
        trigger_drop(&dec,reason);
        fault=0;
        EXTI->PR=mask;
        EXTI->IMR|=mask;
    } else if(tail==head) trigger_tick(&dec,now);
    else trigger_drop(&dec,TR_OVERFLOW);
    return &dec.report;
}

int tdc_idle(void){return !dec.seen && !fault && head==tail && !(EXTI->PR&mask);}
