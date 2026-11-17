/* Copyright (c) 2026 Tunuino. Simulated redundant sensors and actuator plant. */
#include "tunuino/etb.h"
#include "tunuino/device.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static void put(uint8_t *p,unsigned at,unsigned v){p[at]=(uint8_t)(v>>8);p[at+1]=(uint8_t)v;}
static void signals(uint16_t mv[6],int pedal,int first,int second){const int v[]={pedal,first,second};for(unsigned i=0;i<3;++i){mv[2*i]=(uint16_t)(500+v[i]*4/10);mv[2*i+1]=(uint16_t)(4500-v[i]*4/10);}}
int main(void){
 uint8_t p[256];tunuino_etb_defaults(p);tunuino_etb_settings c;assert(tunuino_etb_decode(p,&c));
 for(unsigned i=0;i<6;++i){p[i+1]=(uint8_t)(i+1);}
 p[3]=0;p[48]=p[128]=1;p[49]=1;p[129]=2;p[84]=p[164]=0;assert(tunuino_etb_decode(p,&c));
 uint8_t bad[256];memcpy(bad,p,256);bad[129]=1;assert(!tunuino_etb_decode(bad,&c));memcpy(bad,p,256);bad[2]=1;assert(!tunuino_etb_decode(bad,&c));memcpy(bad,p,256);put(bad,132,2000);assert(!tunuino_etb_decode(bad,&c));memcpy(bad,p,256);put(bad,10,1000);assert(!tunuino_etb_decode(bad,&c));assert(tunuino_etb_decode(p,&c));c.signal[2].input=3;
 tunuino_etb_state a={0},b={0};uint16_t mv[6];signals(mv,0,1000,1000);
 tunuino_etb_update(&c,0,&a,0,true,false,true,true,mv);tunuino_etb_update(&c,1,&b,0,true,false,true,true,mv);assert(a.active&&b.active);
 double position=1000;
 for(unsigned i=1;i<3000;++i){int pedal=i<200?0:5000;signals(mv,pedal,(int)position,1000);tunuino_etb_update(&c,0,&a,i*1000,true,true,true,true,mv);assert(!a.latched);position+=a.duty*.01;position=fmin(10000,fmax(0,position));}
 assert(fabs(position-5000)<200&&a.active);mv[1]=500; // Pedal inverse check disagrees.
 tunuino_etb_update(&c,0,&a,3000000,true,true,true,true,mv);assert(a.latched&&!a.active&&a.duty==0);assert(b.active&&!b.latched);
 signals(mv,0,1000,1000);memset(&a,0,sizeof(a));tunuino_etb_update(&c,0,&a,UINT32_MAX-500,true,true,true,true,mv);tunuino_etb_update(&c,0,&a,499,true,true,true,true,mv);assert(a.active&&!a.latched);tunuino_etb_update(&c,0,&a,20000,true,true,true,true,mv);assert(a.latched&&a.reason==TUNUINO_ETB_CLOCK);
 memset(&a,0,sizeof(a));tunuino_etb_update(&c,0,&a,0,true,true,false,true,mv);assert(a.latched&&a.reason==TUNUINO_ETB_ADC);memset(&a,0,sizeof(a));tunuino_etb_update(&c,0,&a,0,true,true,true,false,mv);assert(a.latched&&a.reason==TUNUINO_ETB_SUPPLY);
 memset(&a,0,sizeof(a));signals(mv,3000,1000,1000);tunuino_etb_update(&c,0,&a,0,true,true,true,true,mv);assert(!a.active&&!a.qualified&&a.reason==TUNUINO_ETB_ARM_PEDAL);
 // A stuck plant cuts independently rather than continuing to command.
 signals(mv,0,1000,1000);memset(&a,0,sizeof(a));tunuino_etb_update(&c,0,&a,0,true,true,true,true,mv);
 for(unsigned i=1;i<2500&&!a.latched;++i){signals(mv,10000,1000,1000);tunuino_etb_update(&c,0,&a,i*1000,true,true,true,true,mv);}assert(a.latched&&a.reason==TUNUINO_ETB_TRACKING);
 tunuino_etb_tune t={0};assert(tunuino_etb_tune_start(&t,1,0,&c));signals(mv,0,1000,4000);tunuino_etb_tune_update(&t,&c,0,true,true,true,mv);assert(t.phase==TUNUINO_ETB_TUNE_RELAY);
 // Actual synthetic sensor oscillations, with a fresh lease; no time-based fabricated result.
 for(unsigned i=1;i<4000&&t.phase!=TUNUINO_ETB_TUNE_DONE;++i){uint32_t now=i*1000;t.host_us=now;int pos=4000+(int)(500*sin(2*3.141592653589793*i/500.0));signals(mv,0,1000,pos);tunuino_etb_tune_update(&t,&c,now,true,true,true,mv);assert(t.phase!=TUNUINO_ETB_TUNE_ERROR);}
 assert(t.phase==TUNUINO_ETB_TUNE_DONE&&t.kp&&t.ki&&t.kd&&t.duty==0);
 assert(tunuino_etb_tune_start(&t,0,0,&c));signals(mv,0,1000,1000);tunuino_etb_tune_update(&t,&c,600000,true,true,true,mv);assert(t.phase==TUNUINO_ETB_TUNE_ERROR&&t.duty==0);
 assert(tunuino_etb_tune_start(&t,0,0,&c));tunuino_etb_tune_update(&t,&c,0,false,true,true,mv);assert(t.phase==TUNUINO_ETB_TUNE_ERROR&&t.duty==0);
 c.controller[0].duty_max=500;assert(tunuino_etb_tune_start(&t,0,0,&c)&&t.relay==500);signals(mv,0,0,1000);tunuino_etb_tune_update(&t,&c,0,true,true,true,mv);assert(t.duty<=500&&t.duty>=-500);
 puts("ETB independent PID, shared timer/bridge/input validation, redundant sensors, clock wrap, stale ADC, supply, stuck throttle and measured relay tuning passed (host simulation)");return 0;
}
