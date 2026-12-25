// Capture the actual fixture streams and replay them from a dropped decoder.
// The unwrapped functions below are used to avoid recursive instrumentation.
typedef struct {uint32_t t;unsigned channel;bool falling;} sample_t;
static sample_t stream[4096];
static unsigned used_events,covered[256],coverage;
static bool begin_trace(decoder *d,trig_settings cfg){
    used_events=0;
    return trigger_setup(d,cfg);
}
static void feed_event(decoder *d,sample_t e){
    if(e.channel==2)audi_input(d,e.t,2);
    else trigger_sample(d,e.t,e.channel,e.falling);
}
static void trace_event(decoder *d,uint32_t t,unsigned channel,bool falling){
    sample_t e={t,channel,falling};
    feed_event(d,e);
    if(used_events>=4096)return;
    stream[used_events++]=e;
    if(!d->report.rpm || !d->seen)return;
    unsigned id=d->cfg.missing==255?d->cfg.teeth:
        d->cfg.cam_wheel?253:d->cfg.missing?254:252;
    unsigned level=d->report.phase?4:d->report.sync?2:1;
    if(covered[id]>=level)return;
    if(!covered[id])coverage++;
    covered[id]=level;
    for(unsigned reason=0;reason<3;reason++){
        decoder x=*d;
        if(!reason)trigger_tick(&x,t+500001);
        else if(reason==1)trigger_drop(&x,TR_OVERFLOW);
        else{
            sample_t bounce=e;
            bounce.t+=3;feed_event(&x,bounce);
            if(x.report.rpm){bounce.t+=3;feed_event(&x,bounce);}
        }
        assert(!x.report.phase && !x.report.sync && !x.report.rpm && !x.report.angle10);
        assert(x.report.losses==d->report.losses+1);
        assert(!x.home_seen && !x.candidate && !x.cam_started);
        for(unsigned j=0;j<used_events;j++){
            sample_t clean=stream[j];
            clean.t=t+600000+(clean.t-stream[0].t);
            feed_event(&x,clean);
        }
        assert(x.report.sync==d->report.sync && x.report.phase==d->report.phase);
        assert(x.report.rpm==d->report.rpm && x.report.angle10==d->report.angle10);
    }
}
static void recovery_summary(void){
    printf("PASS: recovery keys");
    for(unsigned i=0;i<256;i++)if(covered[i])printf(" %u:%u",i,covered[i]);
    puts("");
    // F11 order, stable IDs. 252/253/254 are generic fixture families.
    static const unsigned routes[][6]={
        {254},
        {253},
        {140},
        {252,129,130,131,125,134},
        {128},
        {124},
        {187},
        {166},
        {6},
        {171,186},
        {39,65},
        {144},
        {162},
        {46},
        {46,139},
        {139},
        {168},
        {37},
        {143},
        {154,178},
        {145,174},
        {3},
        {150},
        {138},
        {155,179},
        {121},
        {136},
        {142,183},
        {158,180},
        {159,181},
        {160,182},
        {142,184},
        {188},
        {156,185},
        {161,176},
        {157,177},
        {189},
        {112},
        {149},
        {135},
        {151},
        {26},
        {111},
        {110},
        {36},
        {152},
        {12},
        {23},
        {95},
        {165,175},
        {190},
        {191},
        {137},
        {122,123}
    };
    _Static_assert(sizeof(routes)/sizeof(routes[0])==54,"F11 groups");
    for(unsigned i=0;i<54;i++)for(unsigned j=0;j<6 && routes[i][j];j++)
        assert(covered[routes[i][j]]);
    puts("PASS: 54 F11 groups recovered after timeout, overflow and burst");
}
#define trigger_setup begin_trace
#define trigger_sample trace_event
#define trigger_edge(d,t,h) trace_event(d,t,h,trigger_falling((d)->cfg,h))
#define audi_input(d,t,c) trace_event(d,t,c,false)
