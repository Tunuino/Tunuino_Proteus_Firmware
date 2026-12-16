#include "engine.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    struct engine_settings s = {.type=PISTON_4_STROKE, .cylinders=6,
        .max_crank_rpm=DEFAULT_MAX_CRANK_RPM, .displacement_cc=3000,
        .order={1,5,3,6,2,4}};
    uint32_t out[MAX_CYLINDERS];
    assert(engine_angles(&s,0,out)==CONFIG_VALID);
    for(unsigned i=0;i<6;i++) assert(out[i]==12000*i);
    s.cylinders=2; s.order[1]=2; s.mode=MANUAL_TDC; s.tdc_cdeg[1]=27000;
    assert(engine_angles(&s,0,out)==CONFIG_VALID && out[1]==27000 && !out[2]);
    s.tdc_cdeg[1]=72000;
    assert(engine_angles(&s,0,out)==BAD_ANGLE && out[1]==27000);
    s.tdc_cdeg[1]=0;
    assert(engine_angles(&s,0,out)==BAD_ANGLE);
    s.type=PISTON_2_STROKE; s.tdc_cdeg[1]=36000;
    assert(engine_angles(&s,0,out)==BAD_ANGLE);
    s.mode=AUTO_EVEN;
    assert(engine_angles(&s,0,out)==CONFIG_VALID && out[1]==18000);
    s.order[1]=1;
    assert(engine_angles(&s,0,out)==BAD_ORDER);
    s.cylinders=1;
    assert(engine_angles(&s,1,out)==BAD_SPARK_COMBINATION);
    s.cylinders=13;
    assert(engine_angles(&s,0,out)==BAD_COUNT);
    s.type=ROTARY;
    assert(engine_angles(&s,0,out)==UNSUPPORTED_ROTARY);
    puts("PASS: engine configuration and event angles");
}
