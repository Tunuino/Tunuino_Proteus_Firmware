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
