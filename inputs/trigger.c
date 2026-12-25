#include "trigger.h"

// Tenths of a crank degree. Kind = secondary bit | falling bit << 1.
typedef struct { uint16_t span,kind; } step;
typedef struct {
    unsigned count,cycle;
    bool dual,phase,optional;
    unsigned edges;
    const step *steps;
} wheel;
static const wheel profiles[]={
#include "wheels.inc"
};
static bool primary_logger(unsigned id){return id>=187 && id<=191;}
static const wheel *profile(unsigned id) {
    // Primary geometry only. No donor TDC or Home assumptions.
    if(primary_logger(id)){
        static const unsigned geometry[]={85,70,101,100,23};
        id=geometry[id-187];
    }
    if(id==183 || id==184) id=142;
    if(id==185) id=61;
    if(id==178) id=154;
    if(id==179) id=155;
    if(id==180) id=158;
    if(id==181) id=159;
    if(id==182) id=160;
    if(id==174) id=145;
    if(id==175) id=165;
    if(id==176) id=161;
    if(id==177) id=58;
    if(id==186) id=96; // Viper Gen 1, falling digital Home only
    if(id==171) id=96; // Viper V10, no cam
    if(id==172) id=99; // Optispark low-resolution track
    if(id==173) id=66; // G13B five-pulse cam
    if(id==166) id=23; // 1KRVET
    if(id==167) id=2; // DSM
    if(id==168) id=46; // K20Z4
    if(id==156) id=61; // Tiida logger 0927
    if(id==157) id=58; // VQ35 crank
    if(id==149) id=44; // Renix conditioned VR
    if(id==138) id=33; // NB crank
    if(id==139) id=46; // K20 crank
    return id<sizeof profiles/sizeof *profiles && profiles[id].count ? profiles+id : 0;
}
unsigned pattern_edges(trig_settings cfg) {
    if(cfg.missing==255 && cfg.teeth==190)return 2; // K12B, digital falling
    const wheel *w=cfg.missing==255?profile(cfg.teeth):0;
    return w?w->edges:0;
}
static unsigned span(const decoder *d,const wheel *w,unsigned i) {
    return w->steps?w->steps[i].span:d->spans[i];
}
static bool fits(const decoder *d,const wheel *w,unsigned i,uint32_t dt,unsigned kind,uint32_t period) {
    if(kind!=(w->steps?w->steps[i].kind:0)) return false;
    uint64_t expected=(uint64_t)period*span(d,w,i),actual=(uint64_t)dt*w->cycle;
    return (actual>expected?actual-expected:expected-actual)*13<=expected;
}
static unsigned home_count(const wheel *w) {
    return (7200/w->cycle)*w->count;
}
static bool adaptive(unsigned id) { return (id>=144 && id<=148) || id==153 || id==161 || id==174 || id==176; }
// Rotate the search window until the close pair straddles the expected
// regular tooth. Freeze the inferred geometry until loss of sync.
static bool split_pitch(decoder *d,unsigned n) {
    unsigned cycle=d->cfg.teeth==148?7200:3600;
    unsigned pitch=cycle/(n-1);
    bool before=d->cfg.teeth==144 || d->cfg.teeth==147 || d->cfg.teeth==148;
    unsigned shortIndex=before?n-1:0, longIndex=before?n-2:1;
    uint64_t scaled=(uint64_t)d->intervals[(d->slots+shortIndex)%n]*cycle;
    if((d->cfg.teeth==161 || d->cfg.teeth==176) && (scaled*100<(uint64_t)pitch*d->sum*6 ||
        scaled*100>(uint64_t)pitch*d->sum*13))return false;
    if(d->cfg.teeth==153 && (scaled*10<(uint64_t)pitch*d->sum ||
        scaled*5>(uint64_t)pitch*d->sum))return false;
    if(d->cfg.teeth==148 && (scaled*100<(uint64_t)pitch*d->sum*24 ||
        scaled*100>(uint64_t)pitch*d->sum*32))return false;
    if(scaled*20<(uint64_t)pitch*d->sum || scaled*5>(uint64_t)pitch*d->sum*2) return false;
    unsigned gap=(scaled+d->sum/2)/d->sum;
    for(unsigned i=0;i<n;i++) d->spans[i]=pitch;
    d->spans[shortIndex]=gap;
    d->spans[longIndex]=pitch-gap;
    return true;
}
static void patterned(decoder *d,const wheel *w,uint32_t dt,unsigned kind) {
    unsigned n=w->count;
    if(d->candidate && !fits(d,w,d->regular,dt,kind,d->normal)){
        trigger_drop(d,(kind&1)?TR_HOME:TR_INTERVAL);return;
    }
    if(d->home_seen && ++d->home_slots>home_count(w)){
        trigger_drop(d,TR_HOME);return;
    }
    d->sum-=d->intervals[d->slots];
    d->intervals[d->slots]=dt;
    d->kinds[d->slots]=kind;
    d->sum+=dt;
    d->slots=(d->slots+1)%n;
    if(++d->regular<n) {
        if(d->report.sync) d->report.tooth=d->regular;
        return;
    }
    if(!d->candidate && (d->cfg.teeth==162 || d->cfg.teeth==163)){
        // First unequal interval distinguishes the 10 and 6 degree variants.
        // Validate every interval below before retaining the candidate.
        unsigned j=(d->slots+4)%n;
        const wheel *ls=profile(fits(d,profile(27),4,d->intervals[j],d->kinds[j],d->sum)?27:74);
        for(unsigned i=0;i<n;i++) d->spans[i]=ls->steps[i].span;
    }
    if(!d->candidate && adaptive(d->cfg.teeth) && !split_pitch(d,n)){
        d->regular=n-1;return;
    }
    for(unsigned i=0;i<n;i++) {
        unsigned j=(d->slots+i)%n;
        if(!fits(d,w,i,d->intervals[j],d->kinds[j],d->sum)) {
            if(d->candidate) trigger_drop(d,TR_INTERVAL);
            else d->regular=n-1;
            return;
        }
    }
    d->regular=0;
    d->normal=d->sum;
    if(d->candidate) {
        d->report.period=d->sum;
        d->report.rpm=(w->cycle/3*50000u+d->sum/2)/d->sum;
        d->report.sync=w->cycle>=3600 || d->report.phase;
        if(w->phase) d->report.phase=true;
        d->report.tooth=0;
        d->report.fault=TR_OK;
    }
    d->candidate=true;
}
// Approximate rising-edge intervals normalized to one cam revolution.
// Keep these independent of the legacy rusEFI variants.
static const wheel paired_cam[]={
    {4,7200,0,1,0,1,(const step[]){{240,0},{2160,0},{2400,0},{2400,0}}},
    {7,7200,0,1,0,1,(const step[]){{2000,0},{500,0},{700,0},{1200,0},{1600,0},{700,0},{500,0}}},
    {10,7200,0,1,0,1,(const step[]){{1848,0},{493,0},{323,0},{963,0},{485,0},{323,0},{323,0},{647,0},{485,0},{1310,0}}}
};
static bool paired_logger(unsigned id){return id>=183 && id<=185;}
// Independent cam train. Match its intervals against the measured crank period.
// Only the endpoint of a complete train is a Home marker. Existing Home logic
// still requires a second marker at exactly the same tooth after 720 degrees.
static bool cam_marker(decoder *d,const wheel *crank,uint32_t now,bool falling){
    static const step omSteps[]={{200,0},{400,0},{600,0},{600,0},{600,0},{600,0},{600,0},{600,0},{600,0},{600,0},{600,0},{600,0},{600,0}};
    static const wheel omCam={13,7200,0,1,0,1,omSteps};
    static const step krSteps[]={{1800,0},{600,0},{2400,0},{2400,0}};
    static const wheel krCam={4,7200,0,1,0,1,krSteps};
    const wheel *cam;
    switch(d->cfg.teeth){
        case 166: cam=&krCam;break;
        case 143: cam=profile(103);break;
        case 138: case 150: cam=profile(43);break;
        case 176: cam=profile(60);break;
        case 177: cam=profile(59);break;
        case 179: cam=&omCam;break;
        case 180: case 181: cam=profile(34);break;
        case 182: cam=profile(79);break;
        case 183: case 184: case 185: cam=&paired_cam[d->cfg.teeth-183];break;
        default: cam=profile(67);break;
    }
    if(!d->cam_started){
        d->cam_last=now;d->cam_started=true;return false;
    }
    uint32_t elapsed=now-d->cam_last;
    d->cam_last=now;
    uint32_t period=d->normal*(7200/crank->cycle);
    // Start the VQ30 train at its unique long interval, not a repeated 18 degree gap.
    unsigned first=d->cfg.teeth==176?9:0;
    unsigned i=(first+d->cam_matches)%cam->count;
    if(!fits(d,cam,i,elapsed,falling?2u:0u,period)){
        if(d->home_seen){trigger_drop(d,TR_HOME);return false;}
        // The first three K-series gaps are identical. Keep a matching prefix.
        d->cam_matches=fits(d,cam,first,elapsed,falling?2u:0u,period)?1:0;
        return false;
    }
    if(++d->cam_matches<cam->count)return false;
    d->cam_matches=0;
    return true;
}
static void pattern_input(decoder *d,const wheel *w,uint32_t now,bool home,bool falling) {
    trigger_tick(d,now);
    if(home && !d->cfg.home) return;
    if(home) d->report.homes++; else d->report.edges++;
    if(d->cfg.teeth==128){
        // The secondary is another crank sensor, never a cam reference.
        if(d->seen && d->home_pending==home){trigger_drop(d,TR_AMBIGUOUS);return;}
        d->home_pending=home;
    }
    if(home && !w->dual) {
        if(!d->candidate) return;
        // BBC 60-1x6: the interval after the ninth edge spans the missing tooth.
        if(d->cfg.teeth==121 && d->regular==8){trigger_drop(d,TR_AMBIGUOUS);return;}
        if((d->cfg.teeth>=179 && d->cfg.teeth<=185) || d->cfg.teeth==176 || d->cfg.teeth==177 || d->cfg.teeth==166 || d->cfg.teeth==168 || d->cfg.teeth==138 || d->cfg.teeth==139 || d->cfg.teeth==143 || d->cfg.teeth==150){
            if(now-d->last<20){trigger_drop(d,TR_AMBIGUOUS);return;}
            if(!cam_marker(d,w,now,falling))return;
        }
        if(now-d->last<20 || (d->home_seen && d->home_slots!=home_count(w))){
            trigger_drop(d,TR_HOME);return;
        }
        if(d->home_seen) d->report.phase=d->report.sync=true;
        if(d->home_seen)d->report.tooth=d->regular;
        d->home_offset=d->regular;
        d->home_seen=true;
        d->home_time=now;
        d->home_slots=0;
        return;
    }
    if(!d->seen){d->last=now;d->seen=true;return;}
    uint32_t dt=now-d->last;
    if(dt<20 || (d->home_seen && now-d->home_time<20) || (d->cam_started && now-d->cam_last<20)){
        d->report.noise++;trigger_drop(d,TR_AMBIGUOUS);return;
    }
    d->last=now;
    patterned(d,w,dt,home+2u*falling);
}
// Passive speed and reference tracking. No actuator scheduling.
bool trigger_setup(decoder *d,trig_settings cfg) {
    *d=(decoder){.cfg=cfg};
    if(cfg.missing==255 && cfg.teeth==140){
        unsigned n=cfg.extra&255,m=cfg.extra>>8;
        if(cfg.crank && cfg.crank<=VR2 && cfg.home<=VR2 && cfg.crank!=cfg.home &&
           !cfg.cam_wheel && !cfg.home_falling && !cfg.falling &&
           n>=6 && n<=180 && m>=1 && m<=3 && n-m>=5)
            return d->report.enabled=true;
        d->report.fault=TR_CONFIG;return false;
    }
    if(cfg.missing==255 && cfg.teeth>=129 && cfg.teeth<=134){
        unsigned id=cfg.teeth,x=cfg.extra;
        bool valid=false;
        if(id==129) valid=x>=2 && x<=180; // primary on cam, one index per cycle
        if(id==130 || id==131) valid=!x;
        if(id==134) valid=(x>>8)>=D1 && (x>>8)<=D6 && (x&255)>=6 && (x&255)<=180 &&
                          ((cfg.crank==VR1 && cfg.home==VR2)||(cfg.crank==VR2 && cfg.home==VR1));
        // Measured, ordered Home gaps only. Reject rotational symmetry.
        if(id==132 && x<=65535){
            unsigned count=0,total=0;
            while(x && (x&15)){d->spans[count++]=x&15;total+=x&15;x>>=4;}
            valid=!x && count>=2 && total>=4 && !(total%2);
            for(unsigned k=1;k<count;k++){
                bool same=true;
                for(unsigned j=0;j<count;j++)
                    if(d->spans[j]!=d->spans[(j+k)%count]) same=false;
                if(same) valid=false;
            }
        }
        if(valid && cfg.crank && cfg.crank<=VR2 && cfg.home && cfg.home<=VR2 &&
           cfg.home!=cfg.crank && !cfg.cam_wheel && !cfg.falling && !cfg.home_falling)
            return d->report.enabled=true;
        d->report.fault=TR_CONFIG;return false;
    }
    if(cfg.missing==255 && cfg.teeth==125){
        if(cfg.crank && cfg.crank<=VR2 && cfg.home && cfg.home<=VR2 && cfg.home!=cfg.crank &&
           cfg.extra>=6 && cfg.extra<=180 && !cfg.cam_wheel && !cfg.falling && cfg.home_falling)
            return d->report.enabled=true;
        d->report.fault=TR_CONFIG;return false;
    }
    if(cfg.missing==255 && cfg.teeth==124){
        if(((cfg.crank==VR1 && cfg.home==VR2)||(cfg.crank==VR2 && cfg.home==VR1)) &&
           cfg.extra>=D1 && cfg.extra<=D6 && !cfg.cam_wheel && !cfg.falling && !cfg.home_falling)
            return d->report.enabled=true;
        d->report.fault=TR_CONFIG;return false;
    }
    if(cfg.missing==255){
        if(primary_logger(cfg.teeth) && (cfg.home || (cfg.teeth==187 && cfg.crank!=VR1 && cfg.crank!=VR2) ||
           (cfg.teeth==190 && cfg.crank>D6))){
            d->report.fault=TR_CONFIG;return false;
        }
        if((cfg.teeth==186 && cfg.home>D6) || (cfg.teeth==178 && (cfg.home>D6 || (cfg.crank!=VR1 && cfg.crank!=VR2))) ||
           (cfg.teeth==154 && cfg.crank!=VR1 && cfg.crank!=VR2) ||
           ((cfg.teeth==171 || cfg.teeth==167 || cfg.teeth==156 || cfg.teeth==157) && cfg.home)){
            d->report.fault=TR_CONFIG;return false;
        }
        if(cfg.teeth==149 && (!cfg.home || (cfg.crank!=VR1 && cfg.crank!=VR2))){
            d->report.fault=TR_CONFIG;return false;
        }
        bool paired=cfg.teeth>=174 && cfg.teeth<=186;
        if((paired || cfg.teeth==166 || cfg.teeth==168 || cfg.teeth==162 || cfg.teeth==138 || cfg.teeth==139 || cfg.teeth==143 || (cfg.teeth>=150 && cfg.teeth<=152)) && !cfg.home){
            d->report.fault=TR_CONFIG;return false;
        }
        const wheel *w=profile(cfg.teeth);
        if(w && (cfg.teeth==126 || cfg.teeth==127)){
            unsigned gap=cfg.teeth==126?1:2, n=w->count+2*gap;
            if(cfg.extra<=gap || cfg.extra>=n-gap || cfg.extra*2==n){
                d->report.fault=TR_CONFIG;return false;
            }
            for(unsigned i=0;i<w->count;i++) d->spans[i]=3600/n;
            d->spans[cfg.extra-gap-1]*=gap+1;
            d->spans[w->count-1]*=gap+1;
        }else if(w && !w->steps && cfg.teeth!=162 && cfg.teeth!=163 && !adaptive(cfg.teeth)){
            unsigned pitch=3600/(w->count-1),gap=cfg.extra;
            if(!gap || gap>=pitch || (gap>pitch/2?2*gap-pitch:pitch-2*gap)*6<pitch){
                d->report.fault=TR_CONFIG;return false;
            }
            bool before=cfg.teeth==113 || cfg.teeth==114 || cfg.teeth==117 || cfg.teeth==119;
            for(unsigned i=0;i<w->count;i++) d->spans[i]=pitch;
            unsigned j=before?w->count-2:0;
            d->spans[j]=before?pitch-gap:gap;
            d->spans[j+1]=pitch-d->spans[j];
        } else if(cfg.extra){d->report.fault=TR_CONFIG;return false;}
        if(w && cfg.crank && cfg.crank<=VR2 && cfg.home<=VR2 && cfg.home!=cfg.crank &&
           (paired || w->optional || w->dual==!!cfg.home) && !cfg.cam_wheel && !cfg.home_falling && !cfg.falling)
            return d->report.enabled=true;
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
    if(r.sync || r.phase || r.rpm) r.losses++;
    r.rpm=r.period=r.tooth=0;
    r.phase=r.sync=false;
    r.fault=why;
    r.angle10=0;
    trig_settings cfg=d->cfg;
    trigger_setup(d,cfg);
    d->report=r;
}
void trigger_tick(decoder *d,uint32_t now) {
    if(!d->seen) return;
    if(d->cfg.missing==255 && paired_logger(d->cfg.teeth) && d->home_seen){
        const wheel *cam=&paired_cam[d->cfg.teeth-183];
        uint64_t period=(uint64_t)d->normal*(7200/profile(d->cfg.teeth)->cycle);
        uint64_t expected=period*cam->steps[d->cam_matches].span;
        if((uint64_t)(now-d->cam_last)*7200*13>expected*14){
            trigger_drop(d,TR_HOME);return;
        }
    }
    uint32_t wait=500000;
    if(d->cfg.missing==255 && d->cfg.teeth==140){
        if(d->normal)wait=d->normal*8;
    }else if(d->cfg.missing==255 && (d->cfg.teeth==124 || d->cfg.teeth==125 || (d->cfg.teeth>=129 && d->cfg.teeth<=134))){
        if(d->normal) wait=3*d->normal;
    }else if(d->cfg.missing==255){
        if(d->candidate){
            const wheel *w=profile(d->cfg.teeth);
            wait=2*((d->normal/w->cycle)*span(d,w,d->regular) + 
                (d->normal%w->cycle)*span(d,w,d->regular)/w->cycle);
        }
    } else if(d->normal) wait=d->normal*(d->cfg.missing+3);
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
// Bit 0 rising, bit 1 falling. Used by EXTI and by sampled-level validation.
unsigned trigger_edges(trig_settings cfg,bool home){
    if(cfg.missing==255){
        if(home && (cfg.teeth==178 || cfg.teeth==186))return 2;
        if(home && cfg.teeth==130)return 3;
        unsigned edges=pattern_edges(cfg);
        if(edges)return edges;
    }
    return (home?cfg.home_falling:cfg.falling)?2:1;
}
bool trigger_falling(trig_settings cfg,bool home){
    return trigger_edges(cfg,home)==2;
}
void trigger_edge(decoder *d,uint32_t now,bool home) {
    trigger_sample(d,now,home,trigger_falling(d->cfg,home));
}
static void decode(decoder *d,uint32_t now,bool home,bool falling) {
    if(d->report.enabled && d->cfg.missing==255){
        pattern_input(d,profile(d->cfg.teeth),now,home,falling);return;
    }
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

// CBR1000RR: even crank, two close Home edges and a third isolated edge.
// Counts are in crank teeth to avoid treating acceleration as a close pair.
static void cbr_input(decoder *d,uint32_t now,bool home){
    trigger_tick(d,now);
    trig_report *r=&d->report;
    unsigned cycle=2*d->cfg.extra;
    if(home){
        if(!d->seen) return;
        r->homes++;
        if(now-d->last<20 || d->home_pending || (d->home_seen && !d->home_slots)){
            trigger_drop(d,TR_AMBIGUOUS);return;
        }
        if(d->home_seen){
            unsigned gap=d->home_slots;
            if(d->candidate){
                if(d->regular>=3 || gap!=d->intervals[d->regular]){
                    trigger_drop(d,TR_HOME);return;
                }
                if(++d->regular==3){d->regular=0;d->home_pending=true;}
            }else{
                d->intervals[0]=d->intervals[1];d->intervals[1]=d->intervals[2];
                d->intervals[2]=gap;
                if(d->intervals[0]+d->intervals[1]+gap==cycle &&
                   gap*2<d->intervals[0] && gap*2<d->intervals[1]) d->home_pending=true;
            }
        }
        d->home_slots=0;d->home_seen=true;d->home_time=now;return;
    }
    r->edges++;
    if(d->seen){
        uint32_t dt=now-d->last;
        if(dt<20 || (d->home_seen && now-d->home_time<20) ||
           (d->normal && (dt*4<d->normal*3 || dt*4>d->normal*5))){
            trigger_drop(d,TR_INTERVAL);return;
        }
        d->normal=dt;
    }
    d->seen=true;d->last=now;
    if(d->home_seen && ++d->home_slots>(d->candidate?d->intervals[d->regular]:cycle)){
        trigger_drop(d,TR_HOME);return;
    }
    if(d->home_pending){
        if(d->candidate && d->slots!=cycle){trigger_drop(d,TR_COUNT);return;}
        marker(d,now,true);d->slots=0;d->home_pending=false;
    }
    if(!d->candidate)return;
    if(++d->slots>cycle){trigger_drop(d,TR_COUNT);return;}
    r->tooth=d->slots-1;
    r->angle10=(r->tooth*7200u+cycle/2)/cycle;
}

// All references below are diagnostic edges, never an assumed cylinder TDC.
// Primary at cam speed (one Home), F20C AP1 (4-1 cam), or measured gaps.
// EVO uses both Home edges: long high, short high, asymmetric low.
static void multi_input(decoder *d,uint32_t now,bool home,bool falling){
    trigger_tick(d,now);
    unsigned id=d->cfg.teeth;
    bool evo=id==130;
    unsigned gaps[4]={6,6,12,0},count=3,cycle=24;
    if(id==129){count=1;cycle=gaps[0]=d->cfg.extra;}
    if(id==132){
        count=cycle=0;
        while(count<4 && d->spans[count]){
            gaps[count]=d->spans[count];cycle+=gaps[count++];
        }
    }
    if(evo){count=4;cycle=4;}
    trig_report *r=&d->report;
    if(home){
        if(!d->seen)return;
        r->homes++;
        if(now-d->last<20 || d->home_pending || (d->home_seen && now-d->home_time<20)){
            trigger_drop(d,TR_AMBIGUOUS);return;
        }
        if(d->home_seen){
            unsigned gap=d->home_slots;
            if(evo){
                // Time in half pitches of the two-tooth crank.
                if(!d->normal){trigger_drop(d,TR_INTERVAL);return;}
                unsigned twice=2*(now-d->home_time);
                gap=(twice+d->normal/2)/d->normal;
                if(!gap || gap>3 || (twice+d->normal/4)/d->normal!=gap ||
                   (twice+3*d->normal/4)/d->normal!=gap){
                    trigger_drop(d,TR_INTERVAL);return;
                }
                gap=gap*2+falling;
                gaps[0]=5;gaps[1]=4;gaps[2]=3;gaps[3]=6;
            }
            if(d->candidate){
                if(gap!=gaps[d->regular]){trigger_drop(d,TR_HOME);return;}
                if(++d->regular==count){d->regular=0;d->home_pending=true;}
            }else{
                bool match=true;
                for(unsigned i=0;i<count;i++){
                    d->intervals[i]=i+1<count?d->intervals[i+1]:gap;
                    if(d->intervals[i]!=gaps[i])match=false;
                }
                d->home_pending=match;
            }
        }
        d->home_time=now;d->home_slots=0;d->home_seen=true;
        return;
    }
    r->edges++;
    if(d->seen){
        uint32_t dt=now-d->last;
        if(dt<20 || (d->home_seen && now-d->home_time<20) ||
           (d->normal && (dt*4<d->normal*3 || dt*4>d->normal*5))){
            trigger_drop(d,TR_INTERVAL);return;
        }
        d->normal=dt;
    }
    d->seen=true;d->last=now;
    if(d->home_seen && ++d->home_slots>(d->candidate && !evo?gaps[d->regular]:cycle)){
        trigger_drop(d,TR_HOME);return;
    }
    if(d->home_pending){
        if(d->candidate && d->slots!=cycle){trigger_drop(d,TR_COUNT);return;}
        marker(d,now,true);d->slots=0;d->home_pending=false;
    }
    if(!d->candidate)return;
    if(++d->slots>cycle){trigger_drop(d,TR_COUNT);return;}
    if(r->sync){
        r->tooth=d->slots-1;
        r->angle10=(r->tooth*7200u+cycle/2)/cycle;
    }
}

// High compression: classify the preceding interval only after the next
// primary edge. The displayed position is the last CONFIRMED tooth.
// Defer any intervening Home pulse until its associated tooth is known.
static void compression_input(decoder *d,uint32_t now,bool home){
    trigger_tick(d,now);
    trig_report *r=&d->report;
    unsigned n=d->cfg.extra&255,m=d->cfg.extra>>8;
    if(home){
        if(!d->cfg.home || !d->seen)return;
        r->homes++;
        if(d->home_pending || now-d->last<20){trigger_drop(d,TR_AMBIGUOUS);return;}
        d->home_pending=true;d->home_time=now;return;
    }
    r->edges++;
    if(!d->seen){d->last=now;d->seen=true;return;}
    uint32_t dt=now-d->last,confirmed=d->last;
    if(dt<20 || (d->home_pending && now-d->home_time<20)){
        r->noise++;trigger_drop(d,TR_AMBIGUOUS);return;
    }
    d->last=now;
    uint32_t before=d->intervals[0],mid=d->intervals[1];
    d->intervals[0]=mid;d->intervals[1]=dt;
    if(!before){d->normal=dt;d->home_pending=false;return;}
    uint32_t mean=(before+dt+1)/2;
    bool gap=mid*100>=mean*(m+1)*75 && mid*100<=mean*(m+1)*125;
    if(gap){
        if(d->candidate && d->slots!=n-m-1){trigger_drop(d,TR_COUNT);return;}
        marker(d,confirmed,false);d->slots=0;d->normal=mean;
    }else{
        if(mid*100>mean*(m+1)*125 || mid*5<mean){
            trigger_drop(d,TR_INTERVAL);return;
        }
        d->normal=mid;
        if(d->candidate && ++d->slots>=n-m){trigger_drop(d,TR_COUNT);return;}
    }
    if(!d->candidate){d->home_pending=false;return;}
    if(d->home_seen){
        d->home_slots+=gap?m+1:1;
        if(d->home_slots>2*n){trigger_drop(d,TR_HOME);return;}
    }
    if(d->home_pending){
        if(d->home_seen && (d->home_slots!=2*n || d->home_offset!=d->slots)){
            trigger_drop(d,TR_HOME);return;
        }
        r->phase=d->home_seen && r->sync;
        d->home_offset=d->slots;d->home_seen=true;
        d->home_pending=false;d->home_slots=0;
    }
    if(r->sync){
        r->tooth=d->slots;
        unsigned half=r->phase?((d->home_slots+d->home_offset)/n)%2:0;
        r->angle10=half*3600+(d->slots*3600+n/2)/n;
    }
}

// Position of the most recent matched edge. Zero is the reference preceding
// Home when a separate single Home pulse establishes the cycle.
// Same-input debounce only. Different channels may legitimately be close.
static bool accept_input(decoder *d,uint32_t now,unsigned channel){
    unsigned bit=1u<<channel;
    if((d->active_inputs&bit) && now-d->accepted_at[channel]<20){
        d->report.noise++;
        // Keep the existing isolated-glitch tolerance for generic wheels.
        if(d->cfg.missing!=255 && !(d->glitches&bit)){
            d->glitches|=bit;return false;
        }
        trigger_drop(d,TR_AMBIGUOUS);return false;
    }
    d->active_inputs|=bit;
    d->glitches&=~bit;
    d->accepted_at[channel]=now;
    return true;
}
void trigger_sample(decoder *d,uint32_t now,bool home,bool falling) {
    if(!d->report.enabled || (home && !d->cfg.home))return;
    if(!d->report.monitor && !(d->cfg.missing==255 && (d->cfg.teeth==124 || d->cfg.teeth==134))
       && !accept_input(d,now,home))return;
    if(d->report.enabled && (!home || d->cfg.home) &&
       !(trigger_edges(d->cfg,home)&(falling?2u:1u))){
        trigger_drop(d,home?TR_HOME:TR_INTERVAL);return;
    }
    if(d->cfg.missing==255 && d->cfg.teeth==140){
        if(d->report.enabled)compression_input(d,now,home);
        return;
    }
    if(d->cfg.missing==255 && d->cfg.teeth>=129 && d->cfg.teeth<=132){
        if(d->report.enabled) multi_input(d,now,home,falling);
        return;
    }
    if(d->cfg.missing==255 && (d->cfg.teeth==124 || d->cfg.teeth==134)){
        if(d->report.enabled) audi_input(d,now,home);
        return;
    }
    if(d->cfg.missing==255 && d->cfg.teeth==125){
        if(d->report.enabled) cbr_input(d,now,home);
        return;
    }
    if(d->report.enabled && d->cfg.missing==255 && primary_logger(d->cfg.teeth)){
        if(home)return;
        // Normalize the captured active edge to the geometry template.
        falling=false;
    }
    decode(d,now,home,falling);
    trig_report *r=&d->report;
    if(!r->sync){r->angle10=0;return;}
    unsigned pos=0;
    if(d->cfg.missing==255){
        const wheel *w=profile(d->cfg.teeth);
        if((w->optional || (d->cfg.teeth>=174 && d->cfg.teeth<=185)) && r->phase)
            pos=((d->home_slots+d->home_offset)/w->count)*w->cycle;
        for(unsigned i=0;i<r->tooth;i++) pos+=span(d,w,i);
    }else{
        unsigned n=d->cfg.teeth;
        if(r->phase && d->cfg.missing && d->cfg.home)
            pos=((d->home_slots+d->home_offset)/n)*3600;
        pos+=(r->tooth*(d->cfg.cam_wheel?7200u:3600u)+n/2)/n;
    }
    r->angle10=pos%(r->phase?7200:3600);
}

// Audi 5-cylinder: 135 primary edges per index, 270 per cam pulse.
void audi_input(decoder *d,uint32_t now,unsigned channel){
    if(!d->report.enabled)return;
    if(channel>2 || !accept_input(d,now,channel))return;
    unsigned n=d->cfg.teeth==134?(d->cfg.extra&255):135;
    trigger_tick(d,now);
    trig_report *r=&d->report;
    if(channel){
        if(!d->seen) return;
        if(now-d->last<20){trigger_drop(d,TR_AMBIGUOUS);return;}
        if(channel==1){
            r->homes++;
            if(d->home_pending || (d->candidate && d->slots!=n)){
                trigger_drop(d,TR_COUNT);return;
            }
            d->home_pending=true;
        }else if(d->candidate){
            if(d->home_seen && d->home_slots!=2*n){trigger_drop(d,TR_HOME);return;}
            if(d->home_seen && r->sync) r->phase=true;
            d->home_seen=true;d->home_slots=0;d->home_offset=d->slots-1;
        }
        d->home_time=now;
        return;
    }
    r->edges++;
    if(d->seen){
        uint32_t dt=now-d->last;
        if(dt<20 || ((d->home_pending || d->home_seen) && now-d->home_time<20) ||
           (d->normal && (dt*4<d->normal*3 || dt*4>d->normal*5))){
            trigger_drop(d,TR_INTERVAL);return;
        }
        d->normal=dt;
    }
    d->seen=true;d->last=now;
    if(d->home_pending){
        marker(d,now,false);
        d->slots=0;d->home_pending=false;
    }
    if(!d->candidate) return;
    if(++d->slots>n){trigger_drop(d,TR_COUNT);return;}
    if(d->home_seen && ++d->home_slots>2*n){trigger_drop(d,TR_HOME);return;}
    r->tooth=d->slots-1;
    unsigned half=r->phase?((d->home_offset+d->home_slots)/n)%2:0;
    r->angle10=half*3600+(r->tooth*3600u+n/2)/n;
}
