/* Copyright (c) 2026 Tunuino. Inputs are calibrated independently before use. */
#include "tunuino/etb.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
static uint16_t u(const uint8_t *p){return (uint16_t)((unsigned)p[0]<<8|p[1]);}
static int16_t s(const uint8_t *p){return (int16_t)u(p);}
static bool zero(const uint8_t *p,unsigned n){for(unsigned i=0;i<n;++i)if(p[i])return false;
 return true;}
static bool calibrated(const tunuino_etb_signal *p){return p->input>=1&&p->input<=11&&p->rest_mv>=125&&p->rest_mv<=4750&&p->full_mv>=125&&p->full_mv<=4750&&abs((int)p->full_mv-p->rest_mv)>=1000;}
static void put(uint8_t *p,unsigned at,unsigned v){p[at]=(uint8_t)(v>>8);p[at+1]=(uint8_t)v;}
void tunuino_etb_defaults(uint8_t p[256]){
 memset(p,0,256);p[0]=1;put(p,32,500);
 for(unsigned i=0;i<6;++i){put(p,8+4*i,i%2?4500:500);put(p,10+4*i,i%2?500:4500);}
 for(unsigned i=0;i<2;++i){uint8_t *b=p+TUNUINO_ETB_BLOCK(i);const unsigned at[]={4,6,8,10,12,14,16,18,20,22,24,26,28,30,32,38};const unsigned value[]={1000,500,0,0,63536,2000,6000,50,0,10000,5000,500,1000,500,10,1000};for(unsigned j=0;j<16;++j)put(b,at[j],value[j]);b[36]=1;}
}
bool tunuino_etb_decode(const uint8_t p[256],tunuino_etb_settings *out){
 if(!p||!out)return false;
 tunuino_etb_settings c={0};
 if(zero(p,256)){*out=c;return true;}
 if(p[0]!=1||p[3]||p[7]||!zero(p+34,14)||!zero(p+208,48))return false;

 for(unsigned i=0;i<6;++i){c.signal[i]=(tunuino_etb_signal){p[1+i],u(p+8+4*i),u(p+10+4*i)};
 if(p[1+i]>11||c.signal[i].rest_mv>5000||c.signal[i].full_mv>5000)return false;
 }
 c.aps_tolerance=u(p+32);
 if(c.aps_tolerance<100||c.aps_tolerance>1000)return false;

 for(unsigned i=0;i<2;++i){const uint8_t *b=p+TUNUINO_ETB_BLOCK(i);tunuino_etb_config *v=&c.controller[i];
  if(b[0]>1||b[1]>2||b[2]>1||b[3]||b[36]>1||b[37]||!zero(b+46,34))return false;

  v->enabled=b[0];v->bridge=b[1];v->invert=b[2];v->no_rpm=b[36];v->hz=u(b+4);v->kp=u(b+6);v->ki=u(b+8);v->kd=u(b+10);v->i_min=s(b+12);v->i_max=s(b+14);v->duty_max=u(b+16);v->deadband=u(b+18);v->target_min=u(b+20);v->target_max=u(b+22);v->slew=u(b+24);v->disagreement=u(b+26);v->tracking_error=u(b+28);v->tracking_ms=u(b+30);v->max_age_ms=u(b+32);v->limp=u(b+38);v->feed_open=s(b+40);v->feed_close=s(b+42);
  if(b[34]||b[35]||b[44]||b[45]||v->hz<100||v->hz>5000||v->kp>20000||v->ki>20000||v->kd>5000||(!v->kp&&!v->ki)||v->i_min< -9500||v->i_min>0||v->i_max<0||v->i_max>9500||v->duty_max<500||v->duty_max>9500||v->deadband>200||v->target_min>v->target_max||v->target_max>10000||v->slew<100||v->slew>50000||v->disagreement<100||v->disagreement>1000||v->tracking_error<100||v->tracking_error>3000||v->tracking_ms<100||v->tracking_ms>2000||v->max_age_ms<2||v->max_age_ms>20||v->limp>3000||abs(v->feed_open)>v->duty_max||abs(v->feed_close)>v->duty_max)return false;

  if(v->enabled&&(!v->bridge||!calibrated(&c.signal[0])||!calibrated(&c.signal[1])||(i&&!calibrated(&c.signal[4]))||!calibrated(&c.signal[3+2*i])||(!i&&(c.signal[2].rest_mv<125||c.signal[2].rest_mv>4750||c.signal[2].full_mv<125||c.signal[2].full_mv>4750||abs((int)c.signal[2].rest_mv-c.signal[2].full_mv)<1000))))return false;

 }
 if(c.controller[0].bridge&&c.controller[1].bridge&&(c.controller[0].bridge==c.controller[1].bridge||c.controller[0].hz!=c.controller[1].hz))return false;

 uint16_t used=0;for(unsigned i=0;i<6;++i)if(c.signal[i].input){uint16_t bit=(uint16_t)(1u<<(c.signal[i].input-1));
 if(used&bit)return false;
 used|=bit;}
 *out=c;return true;
}
bool tunuino_etb_resolve(const uint8_t p[256],const uint8_t a[256],tunuino_etb_settings *out){if(!a||!tunuino_etb_decode(p,out))return false;
 out->signal[2].input=a[0]==1?a[5]:0;return true;}
bool tunuino_etb_allowed(const uint8_t p[256],const uint8_t h[256],const uint8_t a[256]){
 tunuino_etb_settings c;
 if(!p)return false;
 if(zero(p,256))return true;
 if(!h||!a||!tunuino_etb_resolve(p,a,&c))return false;

 for(unsigned i=0;i<6;++i)if(c.signal[i].input){const uint8_t ch=c.signal[i].input;
  if(ch==h[6]||ch==h[7]||(h[38]==1&&(ch==h[39]||ch==h[48])))return false;

  if(a[0]==1&&ch==a[5]&&i!=2)return false;

  if(a[68]==1){const unsigned f=u(a+70);
 if(ch==a[73]||((f&128)&&ch==a[74])||((f&256)&&ch==a[75]))return false;
 }
 }
 /* Primary fuel TPS and ETB 1 main must use the same physical sensor when enabled. */
 if(c.controller[0].enabled&&!calibrated(&c.signal[2]))return false;

 return true;
}
bool tunuino_etb_position(const tunuino_etb_signal *s0,uint16_t mv,int32_t *position){
 if(!s0||!position||!calibrated(s0)||mv<125||mv>4750)return false;

 int32_t span=(int)s0->full_mv-s0->rest_mv;int32_t value=((int32_t)mv-s0->rest_mv)*10000/span;
 if(value< -200||value>10200)return false;
 *position=value<0?0:value>10000?10000:value;return true;
}
bool tunuino_etb_pair(const tunuino_etb_signal *s0,const uint16_t mv[2],uint16_t tolerance,int32_t *position){
 int32_t a,b;
 if(!s0||!mv||!position||!tunuino_etb_position(s0,mv[0],&a)||!tunuino_etb_position(s0+1,mv[1],&b)||abs(a-b)>tolerance)return false;
 *position=(a+b)/2;return true;
}
static void inhibit(tunuino_etb_state *s0,uint8_t reason,bool latch){s0->active=0;s0->duty=0;s0->integral=0;s0->tracking_us=0;s0->reason=reason;
 if(latch)s0->latched=1;}
void tunuino_etb_update(const tunuino_etb_settings *all,unsigned channel,tunuino_etb_state *s0,uint32_t now,bool armed,bool running,bool adc,bool supply,const uint16_t mv[6]){
 if(!all||!s0||!mv||channel>1)return;
 const tunuino_etb_config *c=&all->controller[channel];
 if(!c->enabled||!armed){const uint8_t fault=s0->latched;memset(s0,0,sizeof(*s0));s0->latched=fault;s0->reason=fault?TUNUINO_ETB_LATCHED:c->enabled?TUNUINO_ETB_DISARMED:TUNUINO_ETB_DISABLED;return;
 }
 if(s0->latched){inhibit(s0,TUNUINO_ETB_LATCHED,false);return;
 }
 uint32_t dt=s0->sampled?now-s0->last_us:0;s0->last_us=now;s0->sampled=1;
 if(dt>(uint32_t)c->max_age_ms*1000u){inhibit(s0,TUNUINO_ETB_CLOCK,true);return;
 }
 if(!adc){inhibit(s0,TUNUINO_ETB_ADC,true);return;
 }if(!supply){inhibit(s0,TUNUINO_ETB_SUPPLY,true);return;
 }
 int32_t pedal,position;
 if(!tunuino_etb_pair(all->signal,mv,all->aps_tolerance,&pedal)){inhibit(s0,TUNUINO_ETB_PEDAL,true);return;
 }
 if(!tunuino_etb_pair(all->signal+2+2*channel,mv+2+2*channel,c->disagreement,&position)){inhibit(s0,TUNUINO_ETB_TPS,true);return;
 }s0->position=position;
 if(!s0->qualified){if(pedal>200){inhibit(s0,TUNUINO_ETB_ARM_PEDAL,false);return;
 }s0->qualified=1;s0->target=position;s0->previous=position;}
 if(c->no_rpm&&!running){inhibit(s0,TUNUINO_ETB_STOPPED,false);return;
 }
 int32_t target=c->target_min+(int32_t)((int64_t)pedal*(c->target_max-c->target_min)/10000);
 const int32_t step=(int32_t)((uint64_t)c->slew*dt/1000000u);
 if(target>s0->target+step)target=s0->target+step;
 if(target<s0->target-step)target=s0->target-step;
 s0->target=target;
 int32_t error=target-position;
 if(abs(error)<=c->deadband)error=0;
 int64_t candidate=s0->integral+(int64_t)c->ki*error*dt/1000;
 if(candidate<(int64_t)c->i_min*1000000)candidate=(int64_t)c->i_min*1000000;
 if(candidate>(int64_t)c->i_max*1000000)candidate=(int64_t)c->i_max*1000000;
 int64_t proportional=(int64_t)c->kp*error/1000,derivative=dt?-(int64_t)c->kd*(position-s0->previous)*1000000/(1000*(int64_t)dt):0;
 int64_t feed=target>=c->limp?c->feed_open:c->feed_close;
 int64_t drive=proportional+candidate/1000000+derivative+feed;
 if(!((drive>c->duty_max&&error>0)||(drive< -(int)c->duty_max&&error<0)))s0->integral=candidate;
 drive=proportional+s0->integral/1000000+derivative+feed;
 s0->duty=(int16_t)(drive>c->duty_max?c->duty_max:drive< -(int)c->duty_max?-(int)c->duty_max:drive);s0->previous=position;
 if(abs(target-position)>c->tracking_error){s0->tracking_us+=dt;
 if(s0->tracking_us>=(uint32_t)c->tracking_ms*1000u){inhibit(s0,TUNUINO_ETB_TRACKING,true);return;
 }}else s0->tracking_us=0;
 s0->active=1;s0->reason=TUNUINO_ETB_ACTIVE;
}
bool tunuino_etb_tune_start(tunuino_etb_tune *t,unsigned channel,uint32_t now,const tunuino_etb_settings *s0){
 if(!t||!s0||channel>1||!s0->controller[channel].bridge||!calibrated(s0->signal)||!calibrated(s0->signal+1)||!calibrated(s0->signal+2+2*channel)||!calibrated(s0->signal+3+2*channel))return false;

 memset(t,0,sizeof(*t));t->channel=(uint8_t)channel;t->phase=TUNUINO_ETB_TUNE_SETTLE;t->start_us=t->last_us=t->host_us=now;t->minimum=10000;t->relay=s0->controller[channel].duty_max<1500?s0->controller[channel].duty_max:1500;return true;
}
void tunuino_etb_tune_stop(tunuino_etb_tune *t,bool fault,uint8_t reason){if(!t)return;
 t->duty=0;t->reason=reason;t->phase=fault?TUNUINO_ETB_TUNE_ERROR:TUNUINO_ETB_TUNE_ABORTED;}
void tunuino_etb_tune_update(tunuino_etb_tune *t,const tunuino_etb_settings *all,uint32_t now,bool stopped,bool adc,bool supply,const uint16_t mv[6]){
 if(!t||!all||!mv||(t->phase!=TUNUINO_ETB_TUNE_SETTLE&&t->phase!=TUNUINO_ETB_TUNE_RELAY))return;

 const tunuino_etb_config *c=&all->controller[t->channel];uint32_t dt=now-t->last_us;t->last_us=now;
 if(dt>(uint32_t)c->max_age_ms*1000u||now-t->host_us>500000u||now-t->start_us>30000000u||!stopped||!adc||!supply){tunuino_etb_tune_stop(t,true,TUNUINO_ETB_TUNE_FAILED);return;
 }
 int32_t pedal,position;
 if(!tunuino_etb_pair(all->signal,mv,all->aps_tolerance,&pedal)||pedal>200||!tunuino_etb_pair(all->signal+2+2*t->channel,mv+2+2*t->channel,c->disagreement,&position)||position>8000){tunuino_etb_tune_stop(t,true,TUNUINO_ETB_TPS);return;
 }
 if(t->phase==TUNUINO_ETB_TUNE_SETTLE){
  /* Approach the 40% test point under the existing bounded controller. */
  int32_t demand=(4000-position)*2;const int32_t limit=c->duty_max<2000?c->duty_max:2000;t->duty=(int16_t)(demand>limit?limit:demand< -limit?-limit:demand);
  if(abs(4000-position)<200){t->phase=TUNUINO_ETB_TUNE_RELAY;t->high=1;t->last_cross_us=now;t->minimum=t->maximum=position;}
  else if(now-t->start_us>5000000u)tunuino_etb_tune_stop(t,true,TUNUINO_ETB_TRACKING);
  return;

 }
 if(position<t->minimum)t->minimum=position;
 if(position>t->maximum)t->maximum=position;
 if((t->high&&position>=4200)||(!t->high&&position<=3800)){
  t->high=(uint8_t)!t->high;++t->crossings;
  if(t->high){uint32_t period=now-t->last_cross_us;t->last_cross_us=now;
   if(period<100000u||period>4000000u||t->maximum-t->minimum<400){tunuino_etb_tune_stop(t,true,TUNUINO_ETB_TUNE_FAILED);return;
 }
   if(t->cycles){t->period_sum+=period;t->amplitude_sum+=(uint32_t)(t->maximum-t->minimum)/2u;}++t->cycles;t->minimum=t->maximum=position;
   if(t->cycles>=6){
    double amplitude=(double)t->amplitude_sum/(t->cycles-1),period_s=(double)t->period_sum/(t->cycles-1)/1000000.0;
    double ku=4.0*t->relay/(3.141592653589793*amplitude),kp=.3*ku,ki=kp/(2.2*period_s),kd=kp*period_s/6.3;
    if(!isfinite(kp)||!isfinite(ki)||!isfinite(kd)||kp<.05||kp>20||ki>20||kd>5){tunuino_etb_tune_stop(t,true,TUNUINO_ETB_TUNE_FAILED);return;
 }
    t->kp=(uint16_t)(kp*1000+.5);t->ki=(uint16_t)(ki*1000+.5);t->kd=(uint16_t)(kd*1000+.5);t->duty=0;t->phase=TUNUINO_ETB_TUNE_DONE;return;

   }
  }
 }
 if(now-t->last_cross_us>4000000u){tunuino_etb_tune_stop(t,true,TUNUINO_ETB_TRACKING);return;
 }
 t->duty=(int16_t)(t->high?t->relay:-(int)t->relay);
 if(abs(t->duty)>c->duty_max)t->duty=t->duty<0?-(int16_t)c->duty_max:(int16_t)c->duty_max;
}
