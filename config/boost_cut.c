#include "boost_cut.h"
#include <string.h>

static bool domain(int source,int value) {
    switch(source) {
    case 0: case 2: return value>=0 && value<=1000;
    case 1: return value>=-600 && value<=2000;
    case 3: return value>=0 && value<=300000;
    default: return false;
    }
}
static bool axis(int source,const int32_t *p,int n) {
    for(int i=0;i<n;i++) if(!domain(source,p[i]) || (i && p[i]<=p[i-1])) return false;
    return true;
}
static bool valid(const int32_t *v) {
    if(v[BC_MODE]<0 || v[BC_MODE]>2 || v[BC_TABLE]<0 || v[BC_TABLE]>1 ||
       v[BC_LEVEL]<1 || v[BC_LEVEL]>10000 || v[BC_DELAY]<0 || v[BC_DELAY]>60000 ||
       v[BC_REARM]<0 || v[BC_REARM]>1 || !domain(2,v[BC_TPS]) || !domain(2,v[BC_DELTA]) ||
       (v[BC_REARM] && !v[BC_DELTA]) || v[BC_X]==v[BC_Y] ||
       !axis(v[BC_X],v+BC_COL,5) || !axis(v[BC_Y],v+BC_ROW,4)) return false;
    for(int i=BC_CELL;i<BC_COUNT;i++) if(v[i]<1 || v[i]>10000) return false;
    return true;
}
bool boost_decode(boost_config *out,const uint8_t *b,unsigned n) {
    if(!out || !b || n!=8+4*BC_COUNT || memcmp(b,"TNBC0001",8)) return false;
    boost_config tmp;
    for(int i=0;i<BC_COUNT;i++) {
        const uint8_t *p=b+8+4*i;
        tmp.v[i]=(int32_t)(p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24));
    }
    if(!valid(tmp.v)) return false;
    *out=tmp;
    return true;
}
static int interval(const int32_t *p,int n,int value,float *fraction) {
    int i=0;
    while(i<n-2 && value>p[i+1]) i++;
    *fraction=value<=p[i]?0:value>=p[i+1]?1:(float)(value-p[i])/(p[i+1]-p[i]);
    return i;
}
static float interpolate(const int32_t *v,const int *inputs) {
    float x,y;
    int col=interval(v+BC_COL,5,inputs[v[BC_X]],&x);
    int row=interval(v+BC_ROW,4,inputs[v[BC_Y]],&y);
    const int32_t *p=v+BC_CELL+row*5+col;
    float low=p[0]+x*(p[1]-p[0]),high=p[5]+x*(p[6]-p[5]);
    return low+y*(high-low);
}
bool boost_simulate(const boost_config *cfg,const boost_sample *s,boost_state *st,boost_result *r) {
    if(!r) return false;
    *r=(boost_result){0};
    if(!cfg || !s || !st || !valid(cfg->v)) return false;
    const int32_t *v=cfg->v;
    if(!v[BC_MODE]) { *st=(boost_state){0}; return true; }
    if(!domain(2,s->tps) || s->pressure<0 || s->pressure>20000 || s->ms>60000) return false;
    int inputs[]={s->ethanol,s->coolant,s->tps,s->rpm};
    if(v[BC_TABLE] && (!domain(v[BC_X],inputs[v[BC_X]]) || !domain(v[BC_Y],inputs[v[BC_Y]]))) return false;
    r->threshold=v[BC_TABLE]?interpolate(v,inputs):v[BC_LEVEL];
    bool above=s->pressure>r->threshold;
    if(!above) {
        st->elapsed=0;
        // Conservative bench assumption: pressure must also recover before release.
        if(s->tps<v[BC_TPS] || (v[BC_REARM] && st->trip_tps-s->tps>=v[BC_DELTA]))
            st->latched=false;
    } else if(!st->latched) {
        st->elapsed+=s->ms;
        if(st->elapsed>=(unsigned)v[BC_DELAY]) {
            st->latched=true;
            st->trip_tps=s->tps;
        }
    }
    r->fuel=st->latched && v[BC_MODE]==1;
    r->ignition=st->latched && v[BC_MODE]==2;
    return true;
}
