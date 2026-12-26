#include "notes.h"
#include <string.h>
static note_t banks[6][COUNT];
int interrupted;
const note_t *note_bank(unsigned bank) { return banks[bank]; }
int note_program(unsigned bank,unsigned slot,const note_t *entry,int erase) {
    if(erase) memset(banks[bank],255,sizeof banks[bank]);
    memcpy(&banks[bank][slot],entry,sizeof *entry-(interrupted?4:0));
    return !interrupted;
}
void setup(void) { memset(banks,255,sizeof banks); }
void foreign(void) { banks[1][12].magic=0; }

int challenge(uint8_t *dst) { static unsigned char n; memset(dst,++n,16); return 1; }
void unknown_policy(void) { banks[3][0].magic=0; }

void foreign_tdc(void) { banks[5][1].magic=0; }

int busy_tdc;
int tdc_idle(void){return !busy_tdc;}

void fake_edge(unsigned angle,unsigned phase,unsigned sync){
    static trig_report r;
    r=(trig_report){.angle10=angle,.phase=phase,.sync=sync,.rpm=1000,.enabled=true};
    tdc_snapshot(&r);
}

#include "../inputs/timed.h"
void sim_anchor(void){
    trig_report r={.enabled=true,.sync=true,.phase=true,.rpm=1000};
    timed_edge(0xfffff000u,&r);
}

void sim_tooth(uint32_t t,unsigned pos,unsigned rpm,int phase){
    trig_report r={.enabled=true,.sync=true,.phase=phase,.rpm=rpm,.angle10=pos};
    timed_edge(t,&r);
}

#include "../config/schedule.h"
static trig_report actual;
void observe_test(unsigned edge,unsigned losses,unsigned sync){
    actual=(trig_report){.enabled=true,.sync=sync,.phase=sync,.rpm=1000,.edges=edge,.losses=losses};
    autotune_capture(&actual);
    tdc_snapshot(&actual);
}
void cycle_test(unsigned adc,unsigned flags,unsigned trim,unsigned mode){
    control_cycle cycle={.timestamp=mode==4?1:500,.adc_ms=adc,.edge=actual.edges+(mode==3),
        .losses=actual.losses,.correction_milli=trim,.running=flags&AT_RUNNING,
        .wideband_ready=flags&AT_SENSOR_OK,.warm=flags&AT_WARM,
        .fuel_cut=flags&AT_CUT,.spark_cut=mode==5,.enrichment=flags&AT_ACCEL,
        .fuel_confirmed=mode!=1,.spark_confirmed=mode!=2};
    autotune_applied(&cycle);
}

void legacy_config(unsigned bank,unsigned slot){
    memset(&banks[bank+4][slot],0x68,sizeof(note_t));
}
int legacy_intact(unsigned bank,unsigned slot){
    const unsigned char *p=(const unsigned char*)&banks[bank+4][slot];
    for(size_t i=0;i<sizeof(note_t);i++)if(p[i]!=0x68)return 0;
    return 1;
}

unsigned fixture_count,fixture_slot;
