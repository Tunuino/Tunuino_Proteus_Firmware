#include "../inputs/trigger.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>

static void rev(decoder *d,uint32_t *t,unsigned us,bool home) {
    for(unsigned i=0;i<d->cfg.teeth-d->cfg.missing;i++) {
        if(i==2 && home) trigger_edge(d,*t+us/2,true);
        *t+=us*(i?1:1+d->cfg.missing);
        trigger_edge(d,*t,false);
    }
}
int main(void) {
    decoder d;
    trig_settings cfg=proteus_default_trigger();
    assert(cfg.crank==D1 && cfg.home==OFF && !cfg.teeth);
    assert(trigger_setup(&d,cfg));
    uint32_t t=UINT32_MAX-90000;
    for(int i=0;i<100;i++) trigger_edge(&d,t+=1000,false);
    assert(d.report.monitor && d.report.edges==100 && !d.report.rpm && !d.report.sync);
    cfg.teeth=60; cfg.missing=2;
    assert(trigger_setup(&d,cfg));
    t=UINT32_MAX-75000;
    rev(&d,&t,1000,false);rev(&d,&t,1000,false);
    assert(!d.report.sync);
    rev(&d,&t,1000,false);
    assert(d.report.sync && !d.report.phase && d.report.rpm==1000 && d.report.period==60000);
    trigger_edge(&d,t+5,false);
    assert(d.report.noise==1 && d.report.sync);
    trigger_edge(&d,t+=1000,false);
    assert(!d.report.sync && d.report.losses==1 && d.report.fault==TR_COUNT);
    for(int i=0;i<3;i++) rev(&d,&t,500,false);
    assert(d.report.rpm==2000);
    trigger_tick(&d,t+500001);
    assert(!d.report.rpm && !d.report.sync && d.report.fault==TR_TIMEOUT);
    cfg=(trig_settings){.crank=VR1,.home=VR2,.teeth=36,.missing=1};
    assert(trigger_setup(&d,cfg));
    for(int i=0;i<4;i++) rev(&d,&t,500,i%2);
    assert(d.report.sync && d.report.phase && d.report.rpm==3333);
    rev(&d,&t,500,false);rev(&d,&t,500,false);
    assert(!d.report.phase && !d.report.sync && d.report.losses==1);
    cfg.home=OFF;cfg.cam_wheel=true;
    assert(trigger_setup(&d,cfg));
    for(int i=0;i<3;i++) rev(&d,&t,1000,false);
    assert(d.report.phase && d.report.rpm==3333);
    cfg=(trig_settings){.crank=D1,.home=D2,.teeth=12};
    assert(trigger_setup(&d,cfg));
    trigger_edge(&d,t,false);
    for(int i=0;i<25;i++){
        if(i%24==0)trigger_edge(&d,t+500,true);
        trigger_edge(&d,t+=1000,false);
    }
    assert(d.report.sync && d.report.phase && d.report.rpm==5000);
    trigger_drop(&d,TR_OVERFLOW);
    assert(!d.report.sync && !d.report.phase && !d.report.rpm);
    cfg.home=D1;
    assert(!trigger_setup(&d,cfg));
    cfg.home=OFF;
    assert(!trigger_setup(&d,cfg));
    puts("PASS: Proteus D1 monitor, 60-2, 36-1, cam wheel, even wheel, home, timeout, lost sync, rollover");
}
