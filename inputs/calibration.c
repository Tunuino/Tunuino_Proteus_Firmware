#include "calibration.h"
#include "../config/maps.h"

// No assumed MAP, TPS, temperature or lambda transfer functions.
#define AV {.tau_ms=20}
#define AT {.tau_ms=200,.rail=1}
const sensor_profile board_profiles[SENSOR_COUNT]={
    AV,AV,AV,AV,AV,AV,AV,AV,AV,AV,AV,AT,AT,AT,AT,
    {.tau_ms=100},{0},{0},{.tau_ms=100}
};
#undef AV
#undef AT

static bool convert(const input_frame *f,unsigned i,sensor_report *r,int32_t *v) {
    uint32_t bit=1u<<i;
    if(i==BARO_INDEX) {
        if(!(f->valid&(1u<<19)) || f->pressure<260u*4096 || f->pressure>1260u*4096) {
            r->missing|=bit;
            return false;
        }
        *v=(f->pressure*100u+2048)/4096;
        return true;
    }
    if(!(f->valid&bit) || f->raw[i]>4095) {
        r->missing|=bit;
        return false;
    }
    // Nominal full-scale mV: 3300 * 1.56, 3300 * 9.2, or unity.
    uint32_t full=i<15?5148:i==15?30360:3300;
    uint32_t mv=(f->raw[i]*full+2047)/4095;
    if(i>=11 && i<=14) {
        if(mv<=5) { r->low|=bit; return false; }
        if(mv>=4995) { r->high|=bit; return false; }
        uint32_t d=5000-mv;
        *v=(2700u*mv+d/2)/d;
    } else {
        // Zero volts can be legitimate. Never infer an open wire from AV alone.
        if(f->raw[i]==4095) { r->high|=bit; return false; }
        *v=mv;
    }
    return true;
}

void sensors_step(sensor_state *s,const input_frame *f,const sensor_profile *profiles) {
    sensor_report next={.ms=f->ms};
    uint32_t dt=f->ms-s->report.ms;
    if(!(f->valid&(1u<<18))) next.supply=4;
    else next.supply=(~(f->levels>>8))&3u;
    for(unsigned i=0;i<SENSOR_COUNT;i++) {
        const sensor_profile *p=profiles+i;
        uint32_t bit=1u<<i;
        int32_t v;
        if(p->rail>2 || (i>=11 && i<=14 && p->rail!=1)) { next.config|=bit; continue; }
        if(p->rail && (next.supply&(4u|(1u<<(p->rail-1))))) {
            next.missing|=bit;
            continue;
        }
        if(!convert(f,i,&next,&v)) continue;
        if(p->count || p->x || p->y) {
            const int32_t zero=0;
            calibration_map m={p->x,&zero,p->y,p->count,1,p->count};
            int32_t mapped;
            if(p->count<2 || !map_lookup(&m,v,0,&mapped)) { next.config|=bit; continue; }
            if(v<p->x[0]) { next.low|=bit; continue; }
            if(v>p->x[p->count-1]) { next.high|=bit; continue; }
            v=mapped;
        }
        int64_t target=(int64_t)v*256;
        if(!p->tau_ms || !(s->report.valid&bit) || dt>MAX_AGE_MS)
            s->q8[i]=target;
        else
            s->q8[i]+=(target-s->q8[i])*dt/(dt+p->tau_ms);
        next.value[i]=(int32_t)((s->q8[i]+(s->q8[i]<0?-128:128))/256);
        next.valid|=bit;
    }
    s->report=next;
}
