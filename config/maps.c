#include "maps.h"
#include "engine.h"
#include <limits.h>

static bool ordered(const int32_t *a,size_t n) {
    if(!a || !n || n>MAP_SIDE) return false;
    for(size_t i=1;i<n;i++) if(a[i]<=a[i-1]) return false;
    return true;
}

static size_t lower(const int32_t *a,size_t n,int32_t v) {
    size_t i=0;
    while(i+1<n && a[i+1]<=v) ++i;
    return i;
}

// Absolute differences fit in uint32. Their product plus half the interval
// fits in uint64 even for INT32_MIN to INT32_MAX.
static int32_t lerp(const int32_t *a,size_t i,size_t n,int32_t x,int32_t p,int32_t q) {
    if(x<=a[i] || i+1==n) return p;
    uint64_t span=(int64_t)a[i+1]-a[i],offset=(int64_t)x-a[i];
    int64_t delta=(int64_t)q-p;
    uint64_t magnitude=delta<0?-delta:delta;
    int64_t step=(magnitude*offset+span/2)/span;
    return (int32_t)(p+(delta<0?-step:step));
}

bool map_lookup(const calibration_map *m,int32_t x,int32_t y,int32_t *out) {
    if(!m || !out || !m->values || !ordered(m->x,m->nx) ||
       !ordered(m->y,m->ny) || m->count!=m->nx*m->ny) return false;
    size_t i=lower(m->x,m->nx,x),j=lower(m->y,m->ny,y);
    size_t k=i+1<m->nx?i+1:i;
    const int32_t *a=m->values+j*m->nx,*b=j+1<m->ny?a+m->nx:a;
    int32_t lo=lerp(m->x,i,m->nx,x,a[i],a[k]);
    int32_t hi=lerp(m->x,i,m->nx,x,b[i],b[k]);
    *out=lerp(m->y,j,m->ny,y,lo,hi);
    return true;
}

// Pure synthetic vectors only. No configuration, GPIO, USB or flash writes.
uint32_t core_check(void) {
    uint32_t passed=0,angles[MAX_CYLINDERS];
    struct engine_settings e={.type=PISTON_4_STROKE,.cylinders=4,
        .displacement_cc=2000,.order={1,3,4,2}};
    if(engine_angles(&e,0,angles)==CONFIG_VALID && angles[0]==0 &&
       angles[1]==18000 && angles[2]==36000 && angles[3]==54000) passed|=1;
    e.order[3]=3;
    if(engine_angles(&e,0,angles)==BAD_ORDER) passed|=2;
    const int32_t x[]={-10,10},y[]={0,40},v[]={-40,0,40,80};
    calibration_map m={x,y,v,2,1,2};
    int32_t r=0;
    if(map_lookup(&m,0,0,&r) && r==-20) passed|=4;
    m.ny=2;m.count=4;
    if(map_lookup(&m,0,20,&r) && r==20) passed|=8;
    if(map_lookup(&m,INT32_MIN,INT32_MAX,&r) && r==40) passed|=16;
    m.count=3;
    if(!map_lookup(&m,0,0,&r) && r==40) passed|=32;
    return passed;
}
