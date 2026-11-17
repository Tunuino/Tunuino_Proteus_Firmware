/* Independent cam acquisition and controller isolation; host simulation. */
#include "tunuino/capture_processor.h"
#include "tunuino/device.h"
#include "tunuino/vvt2.h"
#include "tunuino/trigger_scope.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static tunuino_capture_processor capture;
static void edge(uint64_t time,tunuino_capture_kind kind){
 assert(tunuino_capture_processor_push(&capture,(tunuino_capture_event){time,kind})==TUNUINO_CAPTURE_OK);
 size_t n;assert(tunuino_capture_processor_drain(&capture,time,64,&n)!=TUNUINO_PROCESS_QUEUE_FAULT);assert(n==1);
}
static void put(uint8_t *p,unsigned at,unsigned value){p[at]=(uint8_t)(value>>8);p[at+1]=(uint8_t)value;}
static void controller(uint8_t *p){
 memset(p,0,256);p[0]=2;p[64]=3;p[65]=1;p[66]=10;
 const unsigned at[]={68,70,72,74,76,84,86,88,90,94,96,98,100,104,106,108,132,134,136,138,140};
 const unsigned v[]={100,2000,8000,5000,1000,25000,0,3000,1500,1500,100,7000,500,250,1000,500,65036,500,64036,1500,50};
 for(unsigned i=0;i<sizeof(at)/sizeof(*at);++i)put(p,at[i],v[i]);
 p[116]=36;p[117]=1;p[118]=20;p[119]=30;
}
int main(void){
 const tunuino_position_config source={{36,1,30,12000,500000},0,12,0};
 assert(tunuino_capture_processor_init(&capture,&source,0)==TUNUINO_PROCESS_NO_SIGNAL);
 // Pulses are measured even before crank/engine synchronization.
 edge(1000,TUNUINO_CAPTURE_CAM);edge(11000,TUNUINO_CAPTURE_CAM);
 tunuino_vss_reading pulses;assert(tunuino_capture_processor_pulses(&capture,0,11000,1000,&pulses)&&pulses.valid==1&&pulses.period_us==10000&&pulses.count==2);
 assert(tunuino_capture_processor_init(&capture,&source,0)==TUNUINO_PROCESS_NO_SIGNAL);
 uint64_t end=0;
 for(unsigned revolution=0;revolution<10;++revolution)for(unsigned tooth=0;tooth<35;++tooth){
  uint64_t time=1000u+(revolution*36u+tooth)*1000u;edge(time,TUNUINO_CAPTURE_CRANK);end=time;
  if(revolution>=2&&!(revolution%2)&&tooth==9)edge(time,TUNUINO_CAPTURE_CAM);
  if(revolution>=4&&!(revolution%2)&&tooth==25){
   edge(time+250,TUNUINO_CAPTURE_CAM2);end=time+250;tunuino_cam_reading phase;
   assert(tunuino_capture_processor_cam2(&capture,end,&phase)==TUNUINO_PROCESS_READY);
   if(revolution>=6)assert(phase.valid&&phase.angle_centi==25250);else assert(!phase.valid);
  }
 }
 tunuino_cam_reading first,second;tunuino_position_reading position;
 assert(tunuino_capture_processor_cam(&capture,end,&first)==TUNUINO_PROCESS_READY&&first.valid);
 assert(tunuino_capture_processor_cam2(&capture,end,&second)==TUNUINO_PROCESS_READY&&second.valid);
 // An extra CAM2 edge invalidates only its own phase, never CAM1 synchronization.
 edge(end+250,TUNUINO_CAPTURE_CAM2);end+=250;
 assert(tunuino_capture_processor_cam2(&capture,end,&second)==TUNUINO_PROCESS_READY&&!second.valid);
 assert(tunuino_capture_processor_read(&capture,end,&position)==TUNUINO_PROCESS_READY&&position.cycle_valid);
 assert(tunuino_capture_processor_cam(&capture,end,&first)==TUNUINO_PROCESS_READY&&first.valid);
 // Backlog and producer fault never expose cached feedback.
 assert(tunuino_capture_processor_push(&capture,(tunuino_capture_event){end+1000,TUNUINO_CAPTURE_CRANK})==TUNUINO_CAPTURE_OK);
 assert(tunuino_capture_processor_cam2(&capture,end+1000,&second)==TUNUINO_PROCESS_BACKLOG&&!second.valid);
 assert(tunuino_capture_abort(&capture.queue)==TUNUINO_CAPTURE_SOURCE_FAULT);
 assert(tunuino_capture_processor_cam2(&capture,end+2000,&second)==TUNUINO_PROCESS_QUEUE_FAULT&&!second.valid);
 uint8_t control[256];controller(control);tunuino_vvt_config config;assert(tunuino_vvt2_decode(control,&config));
 control[1]=1;assert(!tunuino_vvt2_decode(control,&config));control[1]=0;
 tunuino_device d;tunuino_device_init(&d,NULL,NULL,NULL);uint8_t all[TUNUINO_IO_SETTINGS_SIZE];memcpy(all,d.active,sizeof(all));
 // Disabled new extension migrates from the previous eight-page settings unchanged.
 assert(tunuino_device_restore(&d,all,TUNUINO_IO_V9_SIZE));assert(!memcmp(d.active,all,sizeof(all)));
 all[2]=1;all[8]=1;all[57]=all[58]=1;put(all,61,1000);put(all,64,63536);put(all,66,4000);put(all,68,10000);
 uint8_t *profile=all+128;profile[0]=1;profile[1]=1;put(profile,2,5000);put(profile,4,2000);put(profile,6,1000);put(profile,8,15000);put(profile,12,9000);put(profile,14,8500);profile[26]=12;
 memcpy(all+TUNUINO_IO_VVT2_CONTROL_OFFSET,control,256);
 assert(tunuino_vvt2_allowed(control,all,all+TUNUINO_IO_AUX_OFFSET,all+TUNUINO_IO_VTEC_OFFSET));
 assert(tunuino_device_validate(all,sizeof(all)));
 all[TUNUINO_IO_VVT2_CONTROL_OFFSET+66]=1;assert(!tunuino_device_validate(all,sizeof(all)));all[TUNUINO_IO_VVT2_CONTROL_OFFSET+66]=10;
 // Runtime state and faults are independent, even with the same generic PID algorithm.
 assert(tunuino_vvt2_decode(control,&config));tunuino_vvt_state one={0},two={0};
 tunuino_vvt_update(&config,&one,0,true,true,2000000,true,80000,false,0,true,100000,100000,24000);
 tunuino_vvt_update(&config,&two,0,true,true,2000000,true,80000,false,0,true,100000,100000,25000);
 assert(one.active&&two.active&&one.duty!=two.duty);
 tunuino_vvt_update(&config,&two,1000,true,true,2000000,true,80000,false,0,false,101000,100000,25000);
 assert(!two.active&&two.latched&&one.active);
 tunuino_trigger_scope scope={0};tunuino_scope_reset(&scope,1);tunuino_scope_record(&scope,(tunuino_capture_event){1,TUNUINO_CAPTURE_CRANK});tunuino_scope_record(&scope,(tunuino_capture_event){2,TUNUINO_CAPTURE_CAM});tunuino_scope_record(&scope,(tunuino_capture_event){3,TUNUINO_CAPTURE_CAM2});
 uint8_t out[64],q=0;size_t n;assert(tunuino_scope_reply(&scope,true,&q,1,out,sizeof(out),&n)&&out[1]==1&&out[4]==2);q=2;assert(tunuino_scope_reply(&scope,true,&q,1,out,sizeof(out),&n)&&out[1]==2&&out[4]==3);
 puts("Dual cam measured phase, independent pulses/PID/faults, duplicate rejection, backlog isolation, legacy migration, output conflicts and three-channel scope passed (host simulation)");
}
