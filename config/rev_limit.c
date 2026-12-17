#include "rev_limit.h"
#include <math.h>
#include <string.h>

static float clamp(float x,float high) { return x<0?0:x>high?high:x; }
static bool valid(const int32_t *v) {
    static const int lo[X0]={0,1,1,0,0,0,0,0,1,-90,0,0,1,-90,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
    static const int hi[X0]={2,30000,30000,1,1,1,1,3,10000,0,1000,3,10000,0,1000,1,1,10000,10000,1,100,1000,1000,10000,1,10000,1000,2};
    for(int i=0;i<X0;i++) if(v[i]<lo[i] || v[i]>hi[i]) return false;
    for(int i=0;i<6;i++) {
        if(v[X0+i]<-100 || v[X0+i]>1000 || v[Y0+i]<1 || v[Y0+i]>30000) return false;
        if(i && v[X0+i]<=v[X0+i-1]) return false;
    }
    return true;
}
bool rev_decode(rev_config *cfg,const uint8_t *file,unsigned size) {
    if(!cfg || !file || size!=8+4*FIELDS || memcmp(file,"TNREV001",8)) return false;
    rev_config tmp;
    for(int i=0;i<FIELDS;i++) {
        const uint8_t *p=file+8+4*i;
        tmp.v[i]=(int32_t)(p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24));
    }
    if(!valid(tmp.v)) return false;
    *cfg=tmp;
    return true;
}
static float table(const int32_t *v,float x) {
    if(x<=v[X0]) return v[Y0];
    for(int i=1;i<6;i++) if(x<=v[X0+i])
        return v[Y0+i-1]+(v[Y0+i]-v[Y0+i-1])*(x-v[X0+i-1])/(v[X0+i]-v[X0+i-1]);
    return v[Y0+5];
}
bool rev_simulate(const rev_config *cfg,const rev_sample *s,rev_state *st,rev_result *r) {
    if(!cfg || !s || !st || !r) return false;
    *r=(rev_result){0};
    const int32_t *v=cfg->v;
    if(!valid(v) || !isfinite(s->rpm_fast) || !isfinite(s->rpm) || !isfinite(s->accel)
        || !isfinite(s->axis[v[AXIS]]) || !(s->dt>0 && s->dt<=1) || s->rpm<0 || s->rpm_fast<0
        || !isfinite(st->integral) || !isfinite(st->closure)) return false;
    bool secondary=v[SOURCE]==1 && s->secondary;
    r->limit=v[SOURCE]==2?table(v,s->axis[v[AXIS]]):v[secondary?SECONDARY:PRIMARY];
    if(v[PREDICT]) r->limit-=clamp(s->accel*(v[FACTOR]*0.001f),clamp(v[MAX_DROP],r->limit-1));
    r->disable_tc=secondary && v[DISABLE_TC];
    r->sequential=v[PATTERN];
    int offset=(v[DUAL] && s->second_mode)?4:0;
    float error=(v[MODE] && v[FAST_OR_AVG]?s->rpm:s->rpm_fast)-r->limit;
    float cut=clamp(error*100/v[BAND+offset],100);
    float later=clamp((error-100)*100/v[BAND+offset],100);
    if(v[MODE]) {
        // Bench model. Gains are illustrative, not OEM controller constants.
        float kp=v[CUSTOM]?v[KP]*0.001f:0.25f, ki=v[CUSTOM]?v[KI]*0.001f:0.1f;
        if(error<0 || kp*error+st->integral<100)
            st->integral=clamp(st->integral+ki*error*s->dt,100);
        cut=clamp(kp*error+st->integral,100);
        later=error>100?clamp(kp*(error-100)+st->integral,100):0;
    } else st->integral=0;
    if(v[MODE] && v[THROTTLE] && error>=-v[RELEASE]) {
        float rate=cut>v[TARGET]?v[CLOSE_RATE]:cut<v[TARGET]?-v[OPEN_RATE]:0;
        st->closure=clamp(st->closure+rate*s->dt,100);
    } else st->closure=0;
    r->closure=st->closure;
    int type=v[TYPE+offset];
    r->fuel_cut=type==1?0:type==3?later:cut;
    r->ign_cut=type==0?0:type==2?later:cut;
    if(cut>0) {
        r->retard=v[RETARD+offset];
        if(!r->fuel_cut) r->enrichment=v[ENRICH+offset]*0.1f;
    }
    return true;
}
