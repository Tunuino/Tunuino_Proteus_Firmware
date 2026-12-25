// TIM2 CC1 is interrupt-only. CC1E stays clear. State bits are RAM, never pins.
#include "timed.h"
#include "../config/routes.h"
#ifdef STM32F427xx
#include "stm32f4xx.h"
#endif
#include "outputs.h"
#ifdef STM32F427xx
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
    output_init();
    output_sample();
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
#include <string.h>
static void finish(unsigned result);
void timed_cancel(void);
#include "../config/schedule.h"

typedef struct { uint32_t start,width,stop; } slot;
static slot slots[24],prediction[24];
static struct engine_settings engine;
static uint8_t inputs[LIVE_PLAN],image[408];
static unsigned zero,reverse,nslots;
static bool use_sensors;
static volatile uint32_t interval,deadline,expiry,updates,executed;
static volatile bool stream;
static void service(void);
static bool calculate(const trig_report *r){
    if(use_sensors && !schedule_resolve(inputs))return false;
    if(!schedule_preview(inputs,image,&engine,r,zero,reverse))return false;
    for(unsigned i=0;i<image[1];i++){
        const uint8_t *p=image+24+8*i;
        if(p[5]&1)continue;
        unsigned k=route_slot(p[4],p[5]);
        if(k>=2u*engine.cylinders)return false;
        prediction[k].start=edge+be(p);
        prediction[k].width=be(image+(p[5]?12:8));
    }
    return true;
}
static bool publish(const trig_report *r,bool initial){
    if(!calculate(r)){timed_cancel();return false;}
    unsigned key=lock();
    uint32_t now=clock_us(),period=be(image+4);
    if((!initial && (state!=RUNNING || !stream)) || now-edge>=20000 ||
       (!initial && ((int32_t)(now-deadline)>=0 || (int32_t)(now-expiry)>=0))){
        if(state==RUNNING)finish(SYNC_LOST);
        release(key);return false;
    }
    if(initial){
        nslots=2*engine.cylinders;
        need_phase=engine.type==PISTON_4_STROKE;
        losses=r->losses;
        channels=count=index_next=updates=executed=peak=0;
        stream=true;state=RUNNING;
    }
    interval=period;deadline=edge+20000;if(initial)expiry=now+500000;
    for(unsigned k=0;k<nslots;k++){
        slot *s=slots+k;
        uint32_t target=prediction[k].start;
        if(initial){
            if((int32_t)(target-now)<=100)target+=period;
        }else{
            // Match the nearest cycle to the outstanding start. Do not replay
            // an already dispatched event when an angle crosses zero.
            int32_t diff=(int32_t)(target-s->start);
            if(diff>(int32_t)(period/2))target-=period;
            if(diff<-(int32_t)(period/2))target+=period;
            if((int32_t)(s->start-now)<=100)continue;
            if((int32_t)(target-now)<-100){finish(LATE);release(key);return false;}
        }
        s->start=target;s->width=prediction[k].width;
        if((channels&(1u<<k)) && (k&1)){
            // Advance can shorten a charge, never extend the original dwell.
            uint32_t spark=target-period+s->width;
            if((int32_t)(spark-s->stop)<0)s->stop=spark;
        }
    }
    updates++;
    service();
    release(key);
    return state==RUNNING;
}
bool continuous_start(const uint8_t *data,const struct engine_settings *e,
                      const trig_report *r,unsigned offset,unsigned flip){
    if(state==RUNNING)return false;
    engine=*e;zero=offset;reverse=flip;
    use_sensors=(data[39]&1)!=0;
    memcpy(inputs,data,use_sensors?LIVE_PLAN:BASE_PLAN);
    inputs[39]&=2;
    return publish(r,true);
}
static void service(void){
    disable_compare();
    uint32_t now=clock_us(),next=deadline;
    if((int32_t)(now-deadline)>=0 || (int32_t)(now-expiry)>=0){finish(SYNC_LOST);return;}
    if((int32_t)(expiry-next)<0)next=expiry;
    for(unsigned k=0;k<nslots;k++){
        slot *s=slots+k;
        uint32_t mask=1u<<k;
        bool on=(channels&mask)!=0;
        uint32_t at=on?s->stop:s->start;
        int32_t late=(int32_t)(clock_us()-at);
        if(late>=0){
            if((unsigned)late>peak)peak=late;
            if(late>100){finish(LATE);return;}
            if(!on){
                s->stop=at+s->width;
                s->start+=interval;
                if((int32_t)(s->stop-clock_us())<=0){finish(LATE);return;}
            }else if((int32_t)(s->start-at)<=0){finish(BAD_PAIR);return;}
            output_write(k,!on);
            channels^=mask;executed++;
            at=on?s->start:s->stop;
        }
        if((int32_t)(at-next)<0)next=at;
    }
    compare(next);
}
static void finish(unsigned result){
    if(stream)for(unsigned k=0;k<nslots;k++)output_write(k,false);
    stream=false;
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
    bool changed=at!=edge;
    edge=at;
    if(state==RUNNING && (!r->enabled || !r->sync || !r->rpm || r->fault ||
       r->losses!=losses || (need_phase && !r->phase))) timed_cancel();
    else if(changed && stream && state==RUNNING)publish(r,false);
}
void TIM2_IRQHandler(void){
    if(stream){service();return;}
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
        unsigned slot_id=route_slot(cyl,kind);
        if(slot_id>=24)return false;
        uint32_t bit=1u<<slot_id,dt=be(p);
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
    updates=executed=0;
    count=plan[1];index_next=peak=channels=0;
    state=RUNNING;
    compare(events[0].at);
    release(key);
    return true;
}
void timed_status(uint8_t *p){
    uint32_t levels=output_sample();
    p[16]=1; // read-only MCU pad sample
    for(unsigned i=0;i<3;i++){
        p[17+i]=levels>>(16-8*i);
        p[20+i]=latched_high>>(16-8*i);
    }
    unsigned key=lock();
    if(stream && (int32_t)(clock_us()-expiry)<0)expiry=clock_us()+500000;
    for(unsigned i=0;i<4;i++){
        p[8+i]=updates>>(24-8*i);
        p[12+i]=executed>>(24-8*i);
    }
    p[0]=state;p[1]=index_next;p[2]=count;p[3]=0;
    for(unsigned i=0;i<4;i++)p[4+i]=peak>>(24-8*i);
    release(key);
}

bool timed_busy(void){return state==RUNNING;}
