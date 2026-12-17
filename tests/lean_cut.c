#include "../config/lean_cut.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    lean_config c={{1,1800,4000,800,0,920,40,1,400,1000,0,200,300}};
    uint8_t b[60]="TNLC0001";
    memcpy(b+8,c.v,sizeof c.v);
    assert(lean_decode(&c,b,sizeof b) && !lean_decode(&c,b,59));
    b[0]=0; assert(!lean_decode(&c,b,sizeof b));
    lean_sample s={.map=1801,.rpm=4001,.tps=900,.lambda={900,921},.connected=3,.valid=3,.ms=399};
    lean_state st={0};
    lean_result r;
    #define STEP(t,expected) do { s.ms=(t); assert(lean_simulate(&c,&s,&st,&r) && r.stage==(expected)); } while(0)
    s.map=1800; STEP(1000,LEAN_NONE);
    s.map=1801; s.rpm=4000; STEP(1000,LEAN_NONE);
    s.rpm=4001; s.tps=800; STEP(1000,LEAN_NONE);
    s.tps=900; STEP(399,LEAN_NONE);
    s.lambda[1]=920; STEP(1,LEAN_NONE);
    s.lambda[1]=921; STEP(399,LEAN_NONE);
    STEP(1,LEAN_SOFT); assert(r.lean_mask==2);
    STEP(599,LEAN_SOFT); STEP(1,LEAN_TOTAL);
    s.tps=200; STEP(1,LEAN_TOTAL);
    s.tps=199; STEP(1,LEAN_NONE);
    s.tps=900; c.v[LC_SOURCE]=1; c.v[LC_REARM]=1;
    assert(!lean_simulate(&c,&s,&st,&r));
    s.target=840; s.lambda[0]=880; s.lambda[1]=880;
    STEP(1000,LEAN_NONE); assert(r.threshold==880);
    s.lambda[0]=881; STEP(300,LEAN_NONE);
    s.lambda[0]=880; s.lambda[1]=881; STEP(300,LEAN_NONE);
    s.valid=1; STEP(500,LEAN_NONE); assert(r.unavailable==2);
    s.valid=0; assert(!lean_simulate(&c,&s,&st,&r));
    s.valid=3; s.connected=0; assert(!lean_simulate(&c,&s,&st,&r));
    s.connected=3; c.v[LC_SOFT]=0;
    STEP(999,LEAN_NONE); STEP(1,LEAN_TOTAL);
    s.tps=601; STEP(1,LEAN_TOTAL); s.tps=600; STEP(1,LEAN_NONE);
    s.tps=900; STEP(1000,LEAN_TOTAL);
    c.v[LC_ENABLE]=0; STEP(1000,LEAN_NONE);
    c.v[LC_SOFT]=1; c.v[LC_SOFT_MS]=1000;
    assert(!lean_simulate(&c,&s,&st,&r));
    puts("PASS: lean cut thresholds, independent sensors, missing data, timers, TPS and disable");
}