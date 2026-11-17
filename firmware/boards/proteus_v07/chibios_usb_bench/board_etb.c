/* Copyright (c) 2026 Tunuino. PCB v0.7 383558bf: TLE9201SG x2.
 * PWM PD12/PD13 TIM4 CH1/CH2 AF2; DIR PD10/PD9; DIS PD11/PD8.
 * SPI/SO are not connected: no claimed current or driver fault telemetry.
 * GPT6 expires independently of the main loop and disables both bridges. */
#include "ch.h"
#include "hal.h"
#include "board_etb.h"
#include "board_io.h"
#include "board_outputs.h"
#include "tunuino/etb.h"
#include <string.h>
static tunuino_etb_settings settings;
static tunuino_etb_state state[2];
static tunuino_etb_tune tune;
static uint32_t generation,last_sample=UINT32_MAX;
static bool timer_ready,configured;
static volatile bool watchdog_fault;
static uint16_t mv[6];
static const unsigned dirs[2]={10,9},disables[2]={11,8};
static int last_direction[2];static uint32_t reverse_since[2];static bool reversing[2];
static void disable_bridge(unsigned i){palSetPad(GPIOD,disables[i]);if(i==0)TIM4->CCR1=0;else TIM4->CCR2=0;}
static void disable_all(void){disable_bridge(0);disable_bridge(1);}
static void expiry(GPTDriver *driver){(void)driver;chSysLockFromISR();disable_all();watchdog_fault=true;chSysUnlockFromISR();}
static const GPTConfig lease_config={.frequency=1000000,.callback=expiry,.cr2=0,.dier=0};
static void lease(bool drive){
 if(!timer_ready)return;
 if(GPTD6.state!=GPT_READY)gptStopTimerI(&GPTD6);
 if(drive)gptStartOneShotI(&GPTD6,20000);
}
static void drive(unsigned physical,int16_t requested,bool invert,uint32_t now){
 if(physical>1)return;
 if(!requested){disable_bridge(physical);reversing[physical]=false;return;}
 int direction=(requested>0)^invert;
 if(last_direction[physical]!=direction){
  disable_bridge(physical);
  if(!reversing[physical]){reversing[physical]=true;reverse_since[physical]=now;return;}
  if(now-reverse_since[physical]<2000)return;
  if(direction)palSetPad(GPIOD,dirs[physical]);else palClearPad(GPIOD,dirs[physical]);
  last_direction[physical]=direction;reversing[physical]=false;
 }
 const uint32_t magnitude=(uint32_t)(requested<0?-(int)requested:requested);
 const uint32_t width=((TIM4->ARR+1u)*magnitude)/10000u;
 if(physical==0)TIM4->CCR1=width;else TIM4->CCR2=width;
 palClearPad(GPIOD,disables[physical]);
}
void board_etb_start(void){
 RCC->AHB1ENR|=RCC_AHB1ENR_GPIODEN;RCC->APB1ENR|=RCC_APB1ENR_TIM4EN;(void)RCC->APB1ENR;
 for(unsigned i=0;i<2;++i){palSetPad(GPIOD,disables[i]);palSetPadMode(GPIOD,disables[i],PAL_MODE_OUTPUT_PUSHPULL);palClearPad(GPIOD,dirs[i]);palSetPadMode(GPIOD,dirs[i],PAL_MODE_OUTPUT_PUSHPULL);last_direction[i]=0;}
 TIM4->CR1=0;TIM4->PSC=STM32_TIMCLK1/1000000u-1u;TIM4->ARR=999;TIM4->CCR1=TIM4->CCR2=0;
 TIM4->CCMR1=(6u<<4)|(1u<<3)|(6u<<12)|(1u<<11);TIM4->CCER=TIM_CCER_CC1E|TIM_CCER_CC2E;TIM4->EGR=TIM_EGR_UG;
 palSetPadMode(GPIOD,12,PAL_MODE_ALTERNATE(2));palSetPadMode(GPIOD,13,PAL_MODE_ALTERNATE(2));TIM4->CR1=TIM_CR1_ARPE|TIM_CR1_CEN;
 timer_ready=gptStart(&GPTD6,&lease_config)==MSG_OK;disable_all();
}
void board_etb_stop(void){disable_all();lease(false);if(tune.phase==TUNUINO_ETB_TUNE_SETTLE||tune.phase==TUNUINO_ETB_TUNE_RELAY)tunuino_etb_tune_stop(&tune,false,TUNUINO_ETB_DISARMED);for(unsigned i=0;i<2;++i){state[i].active=0;state[i].duty=0;}}
void board_etb_arm(void){board_etb_stop();memset(state,0,sizeof(state));watchdog_fault=false;}
void board_etb_restore(const tunuino_device *d){
 board_etb_stop();memset(state,0,sizeof(state));memset(&tune,0,sizeof(tune));memset(&settings,0,sizeof(settings));generation=d->generation;
 last_sample=UINT32_MAX;
 configured=!d->dirty&&tunuino_etb_allowed(d->active+TUNUINO_IO_ETB_OFFSET,d->active,d->active+TUNUINO_IO_AUX_OFFSET)&&tunuino_etb_resolve(d->active+TUNUINO_IO_ETB_OFFSET,d->active+TUNUINO_IO_AUX_OFFSET,&settings);
 unsigned hz=settings.controller[0].bridge?settings.controller[0].hz:settings.controller[1].bridge?settings.controller[1].hz:1000;
 TIM4->ARR=1000000u/hz-1u;TIM4->EGR=TIM_EGR_UG;watchdog_fault=false;
}
bool board_etb_idle(void){return !state[0].active&&!state[1].active&&tune.phase!=TUNUINO_ETB_TUNE_SETTLE&&tune.phase!=TUNUINO_ETB_TUNE_RELAY;}
static bool supply(const tunuino_device *d){const uint32_t voltage=(uint32_t)((uint64_t)d->raw[11]*tunuino_device_u16(d->active+100)*92u/(4095u*10u));return d->adc_valid&&voltage>=9000&&voltage<=18000;}
static void sample(const tunuino_device *d){
 for(unsigned i=0;i<6;++i){unsigned ch=settings.signal[i].input;mv[i]=ch>=1&&ch<=11?(uint16_t)((uint64_t)d->etb_raw[ch-1]*tunuino_device_u16(d->active+100)*156u/(4095u*100u)):0;}
}
bool board_etb_enabled(void){return settings.controller[0].enabled||settings.controller[1].enabled;}
bool board_etb_primary_tps(const tunuino_device *d,uint16_t *position){
 if(!position||!d->etb_adc_fresh||d->dirty||generation!=d->generation)return false;
 sample(d);int32_t measured;unsigned offset=settings.controller[0].enabled?2u:4u;unsigned channel=offset==2?0:1;
 if(!tunuino_etb_pair(settings.signal+offset,mv+offset,settings.controller[channel].disagreement,&measured))return false;
 *position=(uint16_t)measured;return true;
}
bool board_etb_update(tunuino_device *d,uint32_t now,bool armed,bool running){
 if(generation!=d->generation)board_etb_restore(d);
 sample(d);
 if(!configured||d->dirty||!timer_ready){board_etb_stop();return !armed||(!settings.controller[0].enabled&&!settings.controller[1].enabled);}
 const bool tuning=tune.phase==TUNUINO_ETB_TUNE_SETTLE||tune.phase==TUNUINO_ETB_TUNE_RELAY;
 if(watchdog_fault){board_etb_stop();if(tuning)tunuino_etb_tune_stop(&tune,true,TUNUINO_ETB_CLOCK);for(unsigned i=0;i<2;++i)if(settings.controller[i].enabled){state[i].latched=1;state[i].reason=TUNUINO_ETB_CLOCK;}return false;}
 /* Compute derivative and relay timing once per real ADC conversion, never
  * turn a held sample into a zero derivative followed by a doubled step. */
 if(!armed&&!tuning){
  disable_all();lease(false);for(unsigned i=0;i<2;++i)tunuino_etb_update(&settings,i,&state[i],now,false,running,d->etb_adc_fresh,supply(d),mv);
  return !state[0].latched&&!state[1].latched;
 }
 if(d->etb_adc_fresh&&last_sample==d->etb_adc_stamp){lease(tuning||state[0].active||state[1].active);return !state[0].latched&&!state[1].latched;}
 last_sample=d->etb_adc_stamp;
 if(tuning){
  tunuino_etb_tune_update(&tune,&settings,now,!armed&&!d->trigger_valid&&d->live.rpm_milli==0,d->etb_adc_fresh,supply(d),mv);
  const bool active=tune.phase==TUNUINO_ETB_TUNE_SETTLE||tune.phase==TUNUINO_ETB_TUNE_RELAY;
  if(active){const tunuino_etb_config *c=&settings.controller[tune.channel];disable_bridge(c->bridge==1?1:0);drive(c->bridge-1,tune.duty,c->invert,now);}else disable_all();lease(active);return true;
 }
 bool active=false,healthy=true;
 for(unsigned i=0;i<2;++i){
  tunuino_etb_update(&settings,i,&state[i],now,armed,running,d->etb_adc_fresh,supply(d),mv);
  const tunuino_etb_config *c=&settings.controller[i];if(c->bridge)drive(c->bridge-1,state[i].active?state[i].duty:0,c->invert,now);
  active|=state[i].active!=0;healthy&=!state[i].latched;
 }
 if(!healthy){disable_all();active=false;}lease(active);return healthy;
}
static void put16(uint8_t *p,uint16_t v){p[0]=(uint8_t)(v>>8);p[1]=(uint8_t)v;}
static void put32(uint8_t *p,uint32_t v){put16(p,(uint16_t)(v>>16));put16(p+2,(uint16_t)v);}
static uint32_t u32(const uint8_t *p){return (uint32_t)tunuino_device_u16(p)<<16|tunuino_device_u16(p+2);}
bool board_etb_command(tunuino_device *d,const uint8_t *q,size_t n,uint8_t *out,size_t cap,size_t *written){
 if(!q||!out||!written||n<2||q[1]>1)return false;
 unsigned channel=q[1];uint32_t now=TIM2->CNT;
 if(generation!=d->generation){chSysLock();board_etb_restore(d);chSysUnlock();}
 if(n==2&&q[0]==12&&cap>=64){
  const bool capture_safe=board_outputs_idle()&&!d->trigger_valid&&d->live.rpm_milli==0;
  chSysLock();const tunuino_etb_config *c=&settings.controller[channel];const tunuino_etb_state *s0=&state[channel];sample(d);int32_t pedal=0;(void)tunuino_etb_pair(settings.signal,mv,settings.aps_tolerance,&pedal);
  memset(out,0,64);out[1]=1;out[2]=(uint8_t)channel;out[3]=c->enabled;out[4]=c->bridge;out[5]=s0->active;out[6]=s0->latched;out[7]=s0->reason;put32(out+8,d->generation);put16(out+12,(uint16_t)s0->target);put16(out+14,(uint16_t)s0->position);put16(out+16,(uint16_t)s0->duty);put16(out+18,(uint16_t)pedal);int32_t measured=0;bool pedal_valid=tunuino_etb_pair(settings.signal,mv,settings.aps_tolerance,&pedal);bool tps_valid=tunuino_etb_pair(settings.signal+2+2*channel,mv+2+2*channel,c->disagreement,&measured);out[51]=(uint8_t)((pedal_valid?1:0)|(tps_valid?2:0));if(tps_valid)put16(out+14,(uint16_t)measured);put16(out+20,mv[2+2*channel]);put16(out+22,mv[3+2*channel]);put16(out+24,mv[0]);put16(out+26,mv[1]);
  if(tune.channel==channel){out[28]=tune.phase;out[29]=tune.reason;out[30]=tune.cycles;put16(out+32,tune.kp);put16(out+34,tune.ki);put16(out+36,tune.kd);put32(out+44,(now-tune.start_us)/1000u);if(tune.phase==TUNUINO_ETB_TUNE_SETTLE||tune.phase==TUNUINO_ETB_TUNE_RELAY){put16(out+16,(uint16_t)tune.duty);put16(out+12,4000);}}
  put16(out+38,c->duty_max);put32(out+40,now);out[48]=(uint8_t)(!d->dirty&&configured);out[49]=(uint8_t)d->etb_adc_fresh;out[50]=(uint8_t)capture_safe;chSysUnlock();*written=64;return true;
 }
 if(n>=6&&u32(q+2)==d->generation&&!d->dirty&&configured){
  if(q[0]==13&&n==10&&!memcmp(q+6,"ETB!",4)&&!d->trigger_valid&&d->live.rpm_milli==0&&board_outputs_idle()&&d->etb_adc_fresh&&supply(d)&&timer_ready){
   chSysLock();sample(d);bool okay=tunuino_etb_tune_start(&tune,channel,now,&settings);if(okay){watchdog_fault=false;last_sample=UINT32_MAX;tunuino_etb_tune_update(&tune,&settings,now,true,d->etb_adc_fresh,supply(d),mv);okay=tune.phase==TUNUINO_ETB_TUNE_SETTLE;}chSysUnlock();if(!okay)return false;
  }else if(q[0]==14&&n==6&&tune.channel==channel){chSysLock();board_etb_stop();chSysUnlock();}
  else if(q[0]==15&&n==6&&tune.channel==channel&&(tune.phase==TUNUINO_ETB_TUNE_SETTLE||tune.phase==TUNUINO_ETB_TUNE_RELAY)){chSysLock();tune.host_us=now;chSysUnlock();}
  else return false;
  out[0]=0;*written=1;return true;
 }
 return false;
}
