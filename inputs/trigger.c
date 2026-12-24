#include "trigger.h"

// Primary rising-edge intervals in crank degrees. See patterns.md.
typedef struct { unsigned id,count; uint8_t degrees[32]; } wheel;
static const wheel profiles[]={
    {5,7,{60,60,60,60,50,10,60}}, // TT_GM_7X
    {12,30,{10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,30,10,10,10,10,10,10,10,10,10,30,30,10}}, // TT_SUBARU_EZ30
    {23,30,{10,10,10,10,10,10,10,10,10,10,10,30,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,30,30,10}}, // TT_36_2_2_2
    {26,32,{10,10,10,10,10,10,10,10,10,10,10,10,10,20,10,10,20,10,10,10,10,10,10,10,10,10,10,10,10,20,10,20}}, // TT_ROVER_K
    {32,31,{10,10,10,10,10,10,10,10,10,10,10,10,10,35,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,35}}, // TT_DODGE_NEON_2003_CRANK
    {46,13,{30,30,30,30,30,30,30,30,30,30,30,10,20}}, // TT_HONDA_K_CRANK_12_1
    {84,32,{10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,30,10,10,10,10,10,10,10,10,10,30}}, // TT_NISSAN_HR
    {87,22,{15,15,15,15,15,15,15,15,15,15,15,15,15,15,30,15,15,15,15,15,15,30}}, // TT_HONDA_J30A2_24_1_1
    {92,32,{10,10,10,10,10,10,10,10,10,10,10,10,10,30,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,30,10}}, // TT_JEEP_EVD_36_2_2
    {100,32,{10,10,10,10,10,10,10,10,30,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,30,10}}, // TT_SUZUKI_36_2_2
};
static const wheel *profile(unsigned id) {
    for(unsigned i=0;i<sizeof profiles/sizeof *profiles;i++)
        if(profiles[i].id==id) return profiles+i;
    return 0;
}
static bool fits(uint32_t dt,unsigned degrees,uint32_t period) {
    // All intervals <=500000 us, at most 32 per turn. Tolerance 1/13.
    uint32_t expected=period*degrees,actual=dt*360;
    return (actual>expected?actual-expected:expected-actual)<=expected/13;
}
static void patterned(decoder *d,uint32_t dt) {
    const wheel *w=profile(d->cfg.teeth);
    if(!w){trigger_drop(d,TR_CONFIG);return;}
    unsigned n=w->count;
    if(d->candidate && !fits(dt,w->degrees[d->regular],d->normal)){
        trigger_drop(d,TR_INTERVAL);return;
    }
    d->sum-=d->intervals[d->slots];
    d->intervals[d->slots]=dt;
    d->sum+=dt;
    d->slots=(d->slots+1)%n;
    if(++d->regular<n) {
        if(d->report.sync) d->report.tooth=d->regular;
        return;
    }
    // Slide one edge until the entire ordered revolution matches.
    for(unsigned i=0;i<n;i++) {
        if(!fits(d->intervals[(d->slots+i)%n],w->degrees[i],d->sum)) {
            if(d->candidate) trigger_drop(d,TR_INTERVAL);
            else d->regular=n-1;
            return;
        }
    }
    d->regular=0;
    d->normal=d->sum;
    if(d->candidate) {
        d->report.period=d->sum;
        d->report.rpm=(60000000u+d->sum/2)/d->sum;
        d->report.sync=true;
        d->report.tooth=0;
        d->report.fault=TR_OK;
    }
    d->candidate=true;
}

// Passive speed and reference tracking. No actuator scheduling.
bool trigger_setup(decoder *d,trig_settings cfg) {
    *d=(decoder){.cfg=cfg};
    if(cfg.missing==255){
        if(cfg.crank && cfg.crank<=VR2 && !cfg.home && !cfg.cam_wheel && !cfg.home_falling && !cfg.falling && profile(cfg.teeth)) return d->report.enabled=true;
        d->report.fault=TR_CONFIG;return false;
    }
    if(!cfg.crank && !cfg.home && !cfg.teeth && !cfg.missing) return true;
    if(cfg.crank && cfg.crank<=VR2 && !cfg.teeth && !cfg.missing && !cfg.home && !cfg.cam_wheel) {
        d->report.enabled=d->report.monitor=true;
        return true;
    }
    if(!cfg.crank || cfg.crank>VR2 || cfg.home>VR2 || cfg.home==cfg.crank ||
       cfg.teeth<6 || cfg.teeth>180 || cfg.missing>3 ||
       cfg.teeth-cfg.missing<5 || (cfg.cam_wheel && cfg.home) ||
       (!cfg.missing && !cfg.home)) {
        d->report.fault=TR_CONFIG;
        return false;
    }
    d->report.enabled=true;
    return true;
}
void trigger_drop(decoder *d,enum trig_fault why) {
    trig_report r=d->report;
    if(r.sync || r.phase) r.losses++;
    r.rpm=r.period=r.tooth=0;
    r.phase=r.sync=false;
    r.fault=why;
    *d=(decoder){.cfg=d->cfg,.report=r};
}
void trigger_tick(decoder *d,uint32_t now) {
    if(!d->seen) return;
    uint32_t wait=d->cfg.missing==255?(d->candidate?d->normal*profile(d->cfg.teeth)->degrees[d->regular]/180:500000):d->normal?d->normal*(d->cfg.missing+3):500000;
    if(wait<20000) wait=20000;
    if(wait>500000) wait=500000;
    if(now-d->last>wait) trigger_drop(d,TR_TIMEOUT);
}
static void marker(decoder *d,uint32_t now,bool cycle) {
    if(d->candidate) {
        uint32_t period=now-d->marker;
        if(!period) {trigger_drop(d,TR_INTERVAL);return;}
        d->report.period=period;
        d->report.rpm=((cycle?120000000u:60000000u)+period/2)/period;
        d->report.sync=true;
        if(cycle) d->report.phase=true;
        d->report.fault=TR_OK;
    }
    d->candidate=true;
    d->marker=now;
    d->report.tooth=0;
}
static void home_edge(decoder *d,uint32_t now) {
    if(!d->cfg.home || !d->seen) return;
    if(d->home_seen && now-d->home_time<20) {d->report.noise++;return;}
    d->report.homes++;
    d->home_time=now;
    if(!d->cfg.missing) {
        if(d->home_pending || (d->candidate && d->slots+1!=2*d->cfg.teeth)) {
            trigger_drop(d,TR_HOME);return;
        }
        d->home_pending=true;
        d->home_seen=true;
        return;
    }
    if(!d->candidate) return;
    if(d->home_seen) {
        if(d->home_slots!=2*d->cfg.teeth || d->home_offset!=d->report.tooth) {
            trigger_drop(d,TR_HOME);return;
        }
        d->report.phase=d->report.sync;
    }
    d->home_seen=true;
    d->home_offset=d->report.tooth;
    d->home_slots=0;
}
void trigger_edge(decoder *d,uint32_t now,bool home) {
    if(!d->report.enabled) return;
    if(d->report.monitor) {
        if(!home) d->report.edges++;
        return;
    }
    trigger_tick(d,now);
    if(home) {home_edge(d,now);return;}
    d->report.edges++;
    if(!d->seen) {d->last=now; d->seen=true;return;}
    uint32_t dt=now-d->last;
    if(dt<20) {d->report.noise++;return;}
    d->last=now;
    if(d->cfg.missing==255){ patterned(d,dt);return; }
    const unsigned n=d->cfg.teeth,m=d->cfg.missing;
    bool gap=false;
    if(d->normal) {
        uint32_t scaled=dt*100;
        if(m && scaled>=d->normal*(m+1)*75 && scaled<=d->normal*(m+1)*125)
            gap=true;
        else if(scaled<d->normal*65 || scaled>d->normal*135) {
            trigger_drop(d,TR_INTERVAL);return;
        }
    }
    if(!gap) {
        d->normal=d->normal?(3*d->normal+dt+2)/4:dt;
        if(d->regular<3) d->regular++;
    }
    if(!m) {
        if(d->home_pending) {
            d->home_pending=false;
            marker(d,now,true);
            d->slots=0;
        } else if(d->candidate) {
            if(++d->slots>=2*n) {trigger_drop(d,TR_HOME);return;}
            d->report.tooth=d->slots;
        }
        return;
    }
    if(d->home_seen) {
        d->home_slots+=gap?m+1:1;
        if(d->home_slots>2*n) {trigger_drop(d,TR_HOME);return;}
    }
    if(gap) {
        if(d->regular<3 || (d->candidate && d->slots!=n-m-1)) {
            trigger_drop(d,TR_COUNT);return;
        }
        marker(d,now,d->cfg.cam_wheel);
        d->slots=d->regular=0;
    } else if(d->candidate) {
        if(++d->slots>=n-m) {trigger_drop(d,TR_COUNT);return;}
        d->report.tooth=d->slots;
    }
}
