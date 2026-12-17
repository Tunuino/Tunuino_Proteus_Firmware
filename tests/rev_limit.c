#include "../config/rev_limit.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    rev_config c={{1,7000,5000,1,0,1,1,0,400,-8,0,1,200,-32,250,0,0,250,100,0,20,80,200,300,0,300,50,0,
                   0,20,40,60,80,100,4000,5000,6000,7000,7000,7000}};
    uint8_t file[168]="TNREV001";
    memcpy(file+8,c.v,sizeof c.v);
    assert(rev_decode(&c,file,sizeof file) && !rev_decode(&c,file,167));
    file[0]=0;
    assert(!rev_decode(&c,file,sizeof file));
    rev_sample s={.rpm_fast=7200,.dt=0.01f};
    rev_result r;
    rev_state st={0};
    #define RUN() assert(rev_simulate(&c,&s,&st,&r))
    RUN(); assert(r.fuel_cut==50 && r.ign_cut==0 && r.sequential);
    s.rpm_fast=7400; RUN(); assert(r.fuel_cut==100);
    s.secondary=true; s.rpm_fast=5100; RUN(); assert(r.disable_tc && r.fuel_cut==25);
    s.second_mode=true; RUN(); assert(r.ign_cut==50 && !r.fuel_cut && r.enrichment==25);
    s.second_mode=false; c.v[TYPE]=2; RUN(); assert(!r.ign_cut);
    s.rpm_fast=5200; RUN(); assert(r.ign_cut==25 && r.fuel_cut==50);
    c.v[TYPE]=3; RUN(); assert(r.ign_cut==50 && r.fuel_cut==25);
    c.v[SOURCE]=2; s.axis[0]=10; RUN(); assert(r.limit==4500 && !r.disable_tc);
    c.v[PREDICT]=1; s.accel=10000; RUN(); assert(r.limit==4200);
    c.v[MODE]=1; c.v[THROTTLE]=1; c.v[FAST_OR_AVG]=1; s.rpm=4400;
    RUN(); assert(r.ign_cut>50 && r.closure>0);
    s.rpm=3000; RUN(); assert(!r.closure && !r.ign_cut);
    c.v[X0+1]=0; assert(!rev_simulate(&c,&s,&st,&r));
    puts("PASS: bench limiter sources, interpolation, cut, secondary, PI and predictive");
}