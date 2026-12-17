#include "../config/boost_cut.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    boost_config c={{1,0,2000,100,0,200,300,0,1,0,250,500,750,1000,600,800,1000,1050,
        2000,2000,2000,2000,2000,2500,2625,2750,2875,3000,
        2500,2625,2750,2875,3000,2000,2000,2000,2000,2000}};
    uint8_t b[160]="TNBC0001";
    memcpy(b+8,c.v,sizeof c.v);
    assert(boost_decode(&c,b,sizeof b) && !boost_decode(&c,b,159));
    b[0]=0; assert(!boost_decode(&c,b,sizeof b));
    boost_sample s={2001,500,700,850,30000,50};
    boost_state st={0};
    boost_result r;
    #define RUN() assert(boost_simulate(&c,&s,&st,&r))
    RUN(); assert(!r.fuel);
    s.pressure=2000; RUN(); assert(!st.elapsed);
    s.pressure=2001; RUN(); assert(!r.fuel);
    RUN(); assert(r.fuel && !r.ignition);
    s.tps=100; RUN(); assert(r.fuel);
    s.pressure=1900; s.tps=200; RUN(); assert(r.fuel);
    s.tps=199; RUN(); assert(!r.fuel);
    c.v[BC_MODE]=2; c.v[BC_DELAY]=0; c.v[BC_TABLE]=1; c.v[BC_REARM]=1;
    s.pressure=2376; s.tps=900; RUN(); assert(r.threshold==2375 && r.ignition && !r.fuel);
    s.pressure=2200; s.tps=601; RUN(); assert(r.ignition);
    s.tps=600; RUN(); assert(!r.ignition);
    s.coolant=1200; RUN(); assert(r.threshold==2000 && r.ignition);
    c.v[BC_MODE]=0; RUN(); assert(!r.ignition && !st.latched);
    c.v[BC_COL+1]=0; assert(!boost_simulate(&c,&s,&st,&r));
    puts("PASS: Boost cut bench table, delay, recovery, TPS threshold/delta, fuel, ignition and disabled");
}