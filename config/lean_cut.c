#include "lean_cut.h"
#include <string.h>

static bool valid(const int32_t *v) {
    static const int min[LC_COUNT]={0,0,0,0,0,1,0,0,0,1,0,0,1};
    static const int max[LC_COUNT]={1,10000,30000,1000,1,5000,5000,1,60000,60000,1,1000,1000};
    for(int i=0;i<LC_COUNT;i++) if(v[i]<min[i] || v[i]>max[i]) return false;
    return !v[LC_SOFT] || v[LC_SOFT_MS]<v[LC_TOTAL_MS];
}
bool lean_decode(lean_config *out,const uint8_t *b,unsigned n) {
    if(!out || !b || n!=8+4*LC_COUNT || memcmp(b,"TNLC0001",8)) return false;
    lean_config tmp;
    for(int i=0;i<LC_COUNT;i++) {
        const uint8_t *p=b+8+4*i;
        tmp.v[i]=(int32_t)(p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24));
    }
    if(!valid(tmp.v)) return false;
    *out=tmp;
    return true;
}
bool lean_simulate(const lean_config *cfg,const lean_sample *s,lean_state *st,lean_result *r) {
    if(!r) return false;
    *r=(lean_result){0};
    if(!cfg || !s || !st || !valid(cfg->v)) return false;
    const int32_t *v=cfg->v;
    if(!v[LC_ENABLE]) { *st=(lean_state){0}; return true; }
    if(s->ms>60000 || s->map<0 || s->map>20000 || s->rpm<0 || s->rpm>60000 ||
       s->tps<0 || s->tps>1000 || (v[LC_SOURCE] && (s->target<=0 || s->target>5000))) {
        memset(st->elapsed,0,sizeof st->elapsed);
        return false;
    }
    r->threshold=v[LC_SOURCE]?s->target+v[LC_DEVIATION]:v[LC_MAX];
    bool enabled=s->map>v[LC_MAP] && s->rpm>v[LC_RPM] && s->tps>v[LC_TPS];
    lean_stage request=LEAN_NONE;
    for(unsigned i=0;i<LC_SENSORS;i++) {
        unsigned bit=1u<<i;
        bool usable=(s->connected & s->valid & bit) && s->lambda[i]>0 && s->lambda[i]<=10000;
        if(!usable && (s->connected & bit)) r->unavailable|=bit;
        if(!usable || !enabled || s->lambda[i]<=r->threshold) {
            st->elapsed[i]=0;
            continue;
        }
        r->lean_mask|=bit;
        unsigned total=(unsigned)v[LC_TOTAL_MS];
        unsigned t=st->elapsed[i]+s->ms;
        st->elapsed[i]=t>total?total:t;
        if(t>=total) request=LEAN_TOTAL;
        else if(request==LEAN_NONE && v[LC_SOFT] && t>=(unsigned)v[LC_SOFT_MS]) request=LEAN_SOFT;
    }
    if(!(s->connected & ~r->unavailable)) return false;
    if(st->stage==LEAN_NONE && request!=LEAN_NONE) st->trip_tps=s->tps;
    if(request>st->stage) st->stage=request;
    // Bench assumption: rearm after the qualifying lean event ends and TPS releases.
    if(!r->lean_mask && !r->unavailable && (s->tps<v[LC_BELOW] ||
       (v[LC_REARM] && st->trip_tps-s->tps>=v[LC_DELTA]))) st->stage=LEAN_NONE;
    r->stage=st->stage;
    return true;
}
