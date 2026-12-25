#include "identity.h"
#include <string.h>
#include "../config/maps.h"

static uint32_t crc32(const uint8_t *data,size_t len) {
    uint32_t crc=0xffffffffu;
    while(len--) {
        crc ^= *data++;
        for(unsigned i=0;i<8;i++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}

static void put32(uint8_t *dst,uint32_t value) {
    for(unsigned i=0;i<4;i++) dst[i]=(uint8_t)(value>>(24-8*i));
}

// Diagnostic queries and volatile passive trigger selection.
int identity_feed(parser_t *s,uint8_t byte,const uint8_t uid[12],uint8_t out[RESPONSE_LEN]) {
    const uint8_t query[REQUEST_LEN]={0,8,'T','U','N','U','I','N','O','?',0x5d,0x9d,6,0x68};
    const uint8_t info[REQUEST_LEN]={0,8,'T','N','I','N','F','O','0','1',0x24,0xcf,0x6a,0x28};
    const uint8_t stats[REQUEST_LEN]={0,8,'T','N','S','T','A','T','0','1',33,118,176,222};
    const uint8_t test[REQUEST_LEN]={0,8,'T','N','C','O','R','E','0','1',106,216,37,224};
    s->bad_crc=0;
    s->bytes[s->used++]=byte;
    if(s->used<REQUEST_LEN) return 0;
    int details=!memcmp(s->bytes,info,REQUEST_LEN);
    int health=!memcmp(s->bytes,stats,REQUEST_LEN);
    int core=!memcmp(s->bytes,test,REQUEST_LEN);
    int page=-1;
    bool select=!memcmp(s->bytes+2,"TNTR",4);
    bool extra=!memcmp(s->bytes+2,"TNEX",4),tdc=!memcmp(s->bytes+2,"TNTD",4);
    bool audi=!memcmp(s->bytes+2,"TNAD",4);
    bool trig=audi || extra || tdc || select || !memcmp(s->bytes+2,"TNRPM001",8);
    if(trig) {
        uint8_t expected[4];
        put32(expected,crc32(s->bytes+2,8));
        if(s->bytes[0] || s->bytes[1]!=8 || memcmp(expected,s->bytes+10,4)) {
            s->bad_crc=s->bytes[0]==0 && s->bytes[1]==8;
            trig=false;
        }
    }
    int calibrated=!memcmp(s->bytes+2,"TNCAL00",7);
    if(s->bytes[0]==0 && s->bytes[1]==8 && (calibrated || !memcmp(s->bytes+2,"TNINPUT",7)) &&
       s->bytes[9]>='0' && s->bytes[9]<=(calibrated?'5':'2')) {
        uint8_t expected[4];
        put32(expected,crc32(s->bytes+2,8));
        if(!memcmp(expected,s->bytes+10,4)) page=s->bytes[9]-'0';
        else s->bad_crc=1;
    }
    if(!trig && page<0 && !core && !health && !details && memcmp(s->bytes,query,REQUEST_LEN)) {
        s->bad_crc=s->bad_crc || !memcmp(s->bytes,query,REQUEST_LEN-4) || !memcmp(s->bytes,info,REQUEST_LEN-4) || !memcmp(s->bytes,stats,REQUEST_LEN-4) || !memcmp(s->bytes,test,REQUEST_LEN-4);
        if(s->bad_crc) ++s->crc_errors;
        memmove(s->bytes,s->bytes+1,REQUEST_LEN-1);
        s->used=REQUEST_LEN-1;
        return 0;
    }
    ++s->accepted;
    s->used=0;
    memset(out,0,RESPONSE_LEN);
    out[1]=32;
    uint8_t *body=out+2;
    memcpy(body+1,"TUNUINO",7);
    body[8]=1; // protocol
    body[9]=1; // Proteus
    body[10]=1; // F427
    body[12]=7; // PCB 0.7
    body[14]=1; body[15]=40; // firmware 0.1.40
    memcpy(body+16,"TN01",4); // advertises optional query
    if(trig) {
        memset(body,0,32);
        memcpy(body,s->bytes+2,8);
        if(tdc) {
            unsigned offset=(body[4]<<8)|body[5];
            unsigned flip=body[6];
            if(offset==65535 && !flip && !body[7] && s->saved){
                if(!s->saved(&offset,&flip)) offset=65535;
            }
            const trig_report *r=s->trigger;
            if(offset<7200 && body[6]<=1 && !body[7] && r && r->sync){
                unsigned angle=tdc_position(r,offset,flip);
                body[8]=r->phase?2:1;
                put32(body+12,angle);
                put32(body+16,r->angle10);
                put32(body+20,r->rpm);
                put32(body+24,r->edges);
                put32(body+28,r->homes);
            }
        } else if(audi){
            trig_settings cfg={.crank=body[4],.home=body[5],.extra=body[6],.missing=255,.teeth=124};
            body[8]=!body[7] && s->configure && s->configure(cfg);
        } else if(extra){
            trig_settings cfg={.crank=body[4]&15,.home=body[4]>>4,.teeth=body[5],
                .missing=255,.extra=(body[6]<<8)|body[7]};
                        if(cfg.teeth==125) cfg.home_falling=true;
            body[8]=((cfg.teeth>=113 && cfg.teeth<=120) || (cfg.teeth>=125 && cfg.teeth<=127) || cfg.teeth==129 || cfg.teeth==132 || cfg.teeth==134 || cfg.teeth==140) &&
                s->configure && s->configure(cfg);
        } else if(select) {
            uint8_t c=body[4],h=body[5];
            trig_settings cfg={.crank=c&63,.home=h&127,.teeth=body[6],.missing=body[7],
                .cam_wheel=(c&64)!=0,.falling=(c&128)!=0,.home_falling=(h&128)!=0};
            body[8]=s->configure && s->configure(cfg);
        } else if(s->trigger) {
            const trig_report *r=s->trigger;
            body[8]=r->enabled|(r->sync<<1)|(r->phase<<2)|(r->monitor<<3);
            body[9]=r->fault;
            body[10]=r->tooth>>8;
            body[11]=r->tooth;
            put32(body+12,r->rpm);
            put32(body+16,r->period);
            put32(body+20,r->losses);
            put32(body+24,r->edges);
            put32(body+28,r->homes);
        }
    } else if(page>=0 && calibrated) {
        static sensor_report report;
        if(!page) report=s->sensors?*s->sensors:(sensor_report){0};
        if(!(report.valid|report.missing|report.low|report.high|report.config)) {
            report.missing=(1u<<SENSOR_COUNT)-1;
            report.supply=4;
        }
        memset(body,0,32);
        memcpy(body,s->bytes+2,8);
        put32(body+8,report.ms);
        if(s->uptime_ms-report.ms>MAX_AGE_MS) {
            report.valid=0;
            report.missing=(1u<<SENSOR_COUNT)-1;
            report.supply=4;
        }
        put32(body+12,report.valid);
        if(page==5) {
            put32(body+16,report.missing);
            put32(body+20,report.low);
            put32(body+24,report.high);
            put32(body+28,report.config);
        } else for(unsigned j=0;j<4;j++) {
            unsigned k=4u*page+j;
            put32(body+16+4*j,k==SENSOR_COUNT?report.supply:
                (report.valid&(1u<<k))?(uint32_t)report.value[k]:0);
        }
    } else if(page>=0) {
        static input_frame snapshot;
        if(!page) {
            snapshot=(input_frame){0};
            if(s->inputs) snapshot=*s->inputs;
        }
        memset(body,0,32);
        memcpy(body,s->bytes+2,8);
        put32(body+8,snapshot.ms);
        uint32_t mask=s->uptime_ms-snapshot.ms<=500?snapshot.valid:0;
        put32(body+12,mask);
        for(unsigned i=0;i<8;i++) {
            unsigned k=8u*page+i;
            if(k>=18) break;
            unsigned raw=mask&(1u<<k)?snapshot.raw[k]:65535;
            body[16+i*2]=raw>>8;
            body[17+i*2]=raw;
        }
        if(page==2) {
            put32(body+20,mask&(1u<<18)?snapshot.levels:0);
            put32(body+24,mask&(1u<<19)?snapshot.pressure:0);
        }
    } else if(core) {
        memcpy(body,"TNCORE01",8);
        put32(body+8,63);
        put32(body+12,core_check());
        put32(body+16,s->uptime_ms);
    } else if(health) {
        memcpy(body,"TNSTAT01",8);
        put32(body+8,s->uptime_ms);
        put32(body+12,s->accepted);
        put32(body+16,s->crc_errors);
    } else if(details) {
        memcpy(body,"TNINFO01",8);
        for(unsigned i=0;i<4;i++) body[8+i]=(uint8_t)(s->app_crc>>(24-8*i));
        body[12]=s->boot_version; // zero if unrecognised
        body[13]=0; // no key provisioning in this build
        body[14]=15; // USB identity, USB boot request , Tune notes and page lock
        memset(body+15,0,5);
    }
    if(!trig && page<0) memcpy(body+20,uid,12);
    uint32_t crc=crc32(body,32);
    for(unsigned i=0;i<4;i++) out[34+i]=(uint8_t)(crc>>(24-8*i));
    return 1;
}
