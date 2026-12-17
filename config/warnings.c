#include "warnings.h"
#include <string.h>

static bool valid(const warning_limits *w) {
    static const int lo[]={0,0,-600,0,0,0,0};
    static const int hi[]={30000,10000,2000,5000,1000,2000,6000};
    for(int i=0;i<WARN_COUNT;i++) if(w->value[i]<lo[i] || w->value[i]>hi[i]) return false;
    return true;
}

bool warnings_decode(warning_limits *out,const uint8_t *b,size_t n) {
    if(!out || !b || n!=8+4*WARN_COUNT || memcmp(b,"TNWN0001",8)) return false;
    warning_limits tmp;
    for(int i=0;i<WARN_COUNT;i++) {
        const uint8_t *p=b+8+4*i;
        tmp.value[i]=(int32_t)(p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24));
    }
    if(!valid(&tmp)) return false;
    *out=tmp;
    return true;
}

// Host bench simulation. The result is a request only, never a GPIO operation.
bool warnings_evaluate(const warning_limits *w,const warning_sample *s,warning_result *r) {
    if(!r) return false;
    *r=(warning_result){0};
    if(!w || !s || !valid(w)) return false;
    const int32_t *v=w->value;
    uint8_t mask=s->valid;
    if((mask&1) && s->rpm>v[WARN_RPM]) r->flags|=1;
    if((mask&2) && s->map>v[WARN_MAP]) r->flags|=2;
    if((mask&4) && s->clt>v[WARN_CLT]) r->flags|=4;
    if((mask&11)==11 && s->rpm>1200 && s->map>900 && s->target_valid && s->target>0 &&
       (int64_t)s->lambda-s->target>v[WARN_LAMBDA]) r->flags|=8;
    if((mask&16) && s->duty>v[WARN_DUTY]) r->flags|=16;
    int16_t peak;
    if(s->running && egt_highest(s->external,s->count,EGT_EXTERNAL_ANALOG,&peak) &&
       peak>10*v[WARN_EGT]) r->flags|=32;
    if((mask&64) && s->voltage>v[WARN_VOLTAGE]) r->flags|=64;
    r->lamp_requested=r->flags!=0;
    return true;
}
