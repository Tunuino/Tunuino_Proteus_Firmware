#include "../src/identity.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void page(parser_t *p,unsigned n,uint8_t *out) {
    uint8_t cmd[14]={0,8,'T','N','C','A','L','0','0','0'+n},uid[12]={0};
    uint32_t crc=0xffffffff;
    for(unsigned i=2;i<10;i++) {
        crc^=cmd[i];
        for(unsigned j=0;j<8;j++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    for(unsigned i=0;i<4;i++) cmd[10+i]=(~crc)>>(24-8*i);
    for(unsigned i=0;i<14;i++) assert(identity_feed(p,cmd[i],uid,out)==(i==13));
}
int main(void) {
    sensor_profile profiles[SENSOR_COUNT];
    memcpy(profiles,board_profiles,sizeof profiles);
    for(unsigned fault=0;fault<4;fault++){
        sensor_state t={0};
        unsigned pc=(fault&1?0:1u<<15)|(fault&2?0:1u<<14);
        input_frame pg={.valid=1u<<18,.levels=input_levels(pc,0)};
        sensors_step(&t,&pg,profiles);
        assert(t.report.supply==fault);
        pg.valid=0;
        sensors_step(&t,&pg,profiles);
        assert(t.report.supply==4);
    }
    sensor_state s={0};
    input_frame f={.ms=UINT32_MAX-9,.valid=0xfffff,.levels=768,.pressure=1000*4096};
    for(unsigned i=0;i<18;i++) f.raw[i]=2048;
    f.raw[0]=0;
    sensors_step(&s,&f,profiles);
    sensor_report *r=&s.report;
    assert(r->valid==0x7ffff && !r->supply && r->value[0]==0);
    assert(r->value[15]==15184 && r->value[18]==100000 && r->value[16]==1650);
    assert(r->value[11]>2850 && r->value[11]<2880);
    f.raw[0]=2048; f.ms=10;
    sensors_step(&s,&f,profiles);
    assert(r->value[0]==1288);
    f.raw[0]=65535; f.raw[11]=0; f.raw[12]=4010;
    f.valid&=~(1u<<19); f.ms+=10;
    sensors_step(&s,&f,profiles);
    assert((r->missing&0x40001)==0x40001 && (r->low&2048) && (r->high&4096));
    f.levels=512; f.raw[0]=2048; f.ms+=10;
    sensors_step(&s,&f,profiles);
    assert(r->supply==1 && !(r->valid&0x7800) && r->value[0]==2575);
    int32_t x[]={1000,2575,4000},y[]={800,-50,-300};
    profiles[1]=(sensor_profile){x,y,3,2,0};
    f.ms+=10;
    sensors_step(&s,&f,profiles);
    assert(r->value[1]==-50);
    parser_t p={.sensors=r,.uptime_ms=f.ms};
    uint8_t out[38];
    page(&p,0,out);
    assert(out[22]==255 && out[25]==206);
    x[1]=1000;
    f.levels=768; f.ms+=10;
    sensors_step(&s,&f,profiles);
    assert(r->config==2 && !(r->valid&2));
    page(&p,4,out);
    assert(out[33]==1);
    p.uptime_ms+=501;
    page(&p,5,out);
    assert(out[15]==0 && out[16]==0 && out[17]==0 && out[19]==7 && out[21]==255);
    x[1]=2575; f.raw[1]=1; f.ms+=10;
    sensors_step(&s,&f,profiles);
    assert(r->low&2);
    f.raw[1]=4000; f.ms+=10;
    sensors_step(&s,&f,profiles);
    assert(r->high&2);
    puts("PASS: calibration, filtering, rollover, recovery, rails, sensor curves and USB pages");
}
