// Calculation only. Live samples are published and consumed on the main loop.
#include "schedule.h"
#include "maps.h"
#include <string.h>

static uint8_t ic[256];
static bool ic_loaded;
static uint32_t read32(const uint8_t *p){
    return (uint32_t)p[0]<<24 | (uint32_t)p[1]<<16 | (uint32_t)p[2]<<8 | p[3];
}
static void write32(uint8_t *p,uint32_t x){
    for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(24-8*i));
}
static uint32_t delta_us(int32_t angle,unsigned cycle,unsigned period){
    int32_t d=angle%(int32_t)cycle;
    if(d<0)d+=cycle;
    return (((uint64_t)d*period+cycle/2)/cycle)%period;
}
// Insert in chronological order. Each end stays paired with its start,
// even when it falls beyond the cycle boundary.
static void insert(uint8_t *out,unsigned cylinder,unsigned kind,unsigned us){
    uint8_t *p=out+24+out[1]*8;
    while(p>out+24 && read32(p-8)>us){
        memcpy(p,p-8,8);
        p-=8;
    }
    write32(p,us);
    p[4]=cylinder;p[5]=kind;p[6]=p[7]=0;
    out[1]++;
}
// Three independent axes and surfaces, decoded once, never on the ISR stack.
#include "../boot/package.h"
enum { TUNE_SIDE=20, WORDS=3*(2+2*TUNE_SIDE+TUNE_SIDE*TUNE_SIDE) };
static int32_t bank[WORDS];
static calibration_map surfaces[3];
static uint32_t expected,received,checksum;
static bool ready,stored;
static uint32_t ve_crc;
static struct {uint32_t ms,pa,lambda,correction,flags;} feedback;
static void reset_motion(void);
void maps_discard(void){reset_motion();expected=received=checksum=0;ready=stored=false;feedback.flags=0;}
static bool validate_bank(void){
    unsigned at=0;
    for(unsigned t=0;t<3;t++){
        if(at+2>expected/4)return false;
        unsigned nx=bank[at++],ny=bank[at++];
        if(!nx || nx>TUNE_SIDE || !ny || ny>TUNE_SIDE ||
           at+nx+ny+nx*ny>expected/4)return false;
        calibration_map m={bank+at,bank+at+nx,bank+at+nx+ny,nx,ny,nx*ny};
        int32_t test;
        if(m.x[0]<0 || m.y[0]<0 || !map_lookup(&m,0,0,&test))return false;
        for(unsigned i=0;i<nx*ny;i++)
            if(m.values[i]<(t==2?-36000:1) || m.values[i]>(t==2?36000:5000))return false;
        surfaces[t]=m;
        at+=nx+ny+nx*ny;
    }
    return at==expected/4;
}
bool maps_block(const uint8_t *p){
    uint32_t total=read32(p),offset=read32(p+4),crc=read32(p+8);
    if(!offset){maps_discard();expected=total;checksum=crc;}
    if(!total || total>sizeof bank || total%4 || total!=expected ||
       crc!=checksum || offset!=received || offset>=total || ready)return false;
    unsigned n=total-offset>2000?2000:total-offset;
    uint8_t *bytes=(uint8_t*)bank;
    memcpy(bytes+offset,p+12,n);
    received+=n;
    if(received<total)return true;
    if(image_crc(bytes,total)!=crc){maps_discard();return false;}
    for(unsigned i=0;i<total/4;i++)bank[i]=(int32_t)read32(bytes+4*i);
    ready=validate_bank();
    return ready;
}
bool maps_restore(const uint8_t *const pages[3],uint8_t *token){
    maps_discard();
    for(unsigned t=0;t<3;t++){
        const uint8_t *p=pages[t];
        unsigned nx=read32(p),ny=read32(p+4);
        if(!nx || nx>TUNE_SIDE || !ny || ny>TUNE_SIDE)return false;
        unsigned n=4*(2+nx+ny+nx*ny);
        if(!t)ve_crc=image_crc(p,n);
        memcpy((uint8_t*)bank+expected,p,n);expected+=n;
    }
    checksum=image_crc((const uint8_t*)bank,expected);
    for(unsigned i=0;i<expected/4;i++)bank[i]=(int32_t)read32((uint8_t*)bank+4*i);
    if(!validate_bank())return false;
    stored=ready=true;received=expected;write32(token,checksum);
    return true;
}
static bool table_value(const uint8_t **src,calibration_map *m,int32_t *values,
                        int32_t min,int32_t max,int32_t rpm,int32_t map,int32_t *result){
    for(size_t i=0;i<m->count;i++){
        values[i]=(int32_t)read32(*src);
        *src+=4;
        if(values[i]<min || values[i]>max)return false;
    }
    return map_lookup(m,rpm,map,result);
}
// Inputs are big-endian integers. Caller supplies a complete zeroed output
// area of at least 408 bytes, disjoint from the request (>= 872 bytes).
bool schedule_preview(const uint8_t *in,uint8_t *out,const struct engine_settings *e,
                      const trig_report *r,unsigned offset,unsigned flip){
    uint32_t tdc[12];
    if(!r || !r->enabled || !r->sync || !r->rpm || r->rpm>100000 || r->fault!=TR_OK ||
       offset>=7200 || flip>1 || event_angles(e,tdc)!=CONFIG_VALID || e->order[0]!=1 ||
       (e->type==PISTON_4_STROKE && !r->phase))return false;
    unsigned cycle=e->type==PISTON_4_STROKE?72000:36000;
    unsigned period=(cycle/36000*60000000u+r->rpm/2)/r->rpm;
    unsigned cc=read32(in),pa=read32(in+4),kelvin=read32(in+8),afr=read32(in+12);
    unsigned flow=read32(in+16),density=read32(in+20),dead=read32(in+24),dwell=read32(in+28);
    unsigned btdc=read32(in+32),reference=in[36],nx=in[37],ny=in[38];
    if(!cc || cc>100000 || !pa || pa>2000000 || kelvin<100 || kelvin>1000 ||
       !afr || afr>100000 || !flow || flow>100000 || !density || density>5000 ||
       dead>=period || !dwell || dwell>=period || btdc>=cycle || reference>2 ||
       in[39]>2 || in[39]==1)return false;
    int32_t ve,lambda,advance;
    if(in[39]==2){
        if(!ready || nx || ny || read32(in+40)!=checksum ||
           !map_lookup(surfaces,r->rpm,pa,&ve) ||
           !map_lookup(surfaces+1,r->rpm,pa,&lambda) ||
           !map_lookup(surfaces+2,r->rpm,pa,&advance))return false;
    }else{
    if(!nx || !ny || nx>8 || ny>8)return false;
    int32_t x[8],y[8],values[64];
    const uint8_t *src=in+40;
    for(unsigned i=0;i<nx;i++,src+=4)x[i]=(int32_t)read32(src);
    for(unsigned i=0;i<ny;i++,src+=4)y[i]=(int32_t)read32(src);
    calibration_map m={x,y,values,nx,ny,nx*ny};
    if(x[0]<0 || y[0]<0 || !table_value(&src,&m,values,1,5000,r->rpm,pa,&ve) ||
       !table_value(&src,&m,values,1,5000,r->rpm,pa,&lambda) ||
       !table_value(&src,&m,values,-36000,36000,r->rpm,pa,&advance))return false;
    }
    // Ideal dry air, cylinder volume in cc, VE/lambda/AFR in thousandths.
    double air_mg=(double)pa*cc*ve/(287.05*kelvin*e->cylinders*1000.0);
    double fuel_mg=air_mg*1000000.0/afr/lambda;
    double effective=fuel_mg*60000000.0/flow/density;
    if(effective<0.5 || effective+dead+0.5>=period)return false;
    unsigned pulse=(unsigned)(effective+0.5)+dead;
    if(ic_loaded&&(pulse>read32(ic+16)||dwell>read32(ic+20)))return false;
    int32_t position=tdc_position(r,offset,flip)*10%cycle;
    out[0]=2;out[1]=0;
    write32(out+4,period);write32(out+8,pulse);write32(out+12,dwell);
    write32(out+16,r->rpm);write32(out+20,position);
    for(unsigned i=0;i<e->cylinders;i++){
        int32_t base=(int32_t)tdc[i]-position;
        unsigned anchor=delta_us(base-(int32_t)btdc,cycle,period);
        unsigned open=(anchor+period-(pulse*reference+1)/2)%period;
        unsigned spark=delta_us(base-advance,cycle,period);
        unsigned charge=(spark+period-dwell)%period;
        insert(out,e->order[i],0,open);
        insert(out,e->order[i],1,open+pulse);
        insert(out,e->order[i],2,charge);
        insert(out,e->order[i],3,charge+dwell);
    }
    return true;
}

static const sensor_report *sample;
static uint32_t sample_now;
static uint8_t wb[WB_SIZE];
static bool configured;
static uint32_t last_adc,engine_ms;
static unsigned invalid=3;
static bool seen_adc;
static uint8_t es[256];
static bool has_engine;
static int32_t measured[3];
static unsigned available;
static void es_step(void);
static void wb_step(void);
void schedule_sample(const sensor_report *s,uint32_t now){
    sample=s;
    sample_now=now;
    wb_step();
    es_step();
}
// 4 byte point count followed by 16 pairs of unsigned big-endian integers.
// Unlike the VE surface, an electrical curve may never clamp at its ends.
static bool curve(const uint8_t *p,int32_t input,unsigned ymin,unsigned ymax,int32_t *output){
    int32_t x[16],y[16],zero=0;
    unsigned n=read32(p);
    if(n<2 || n>16)return false;
    for(unsigned i=0;i<n;i++){
        uint32_t a=read32(p+4+i*8),b=read32(p+8+i*8);
        if(a>INT32_MAX || b<ymin || b>ymax || (i && a<=(unsigned)x[i-1]))return false;
        x[i]=a;y[i]=b;
    }
    calibration_map m={x,&zero,y,n,1,n};
    return input>=x[0] && input<=x[n-1] && map_lookup(&m,input,0,output);
}
// IC01: fixed differential pressure, one saturated injector per cylinder,
// active-high logic ignition. No profile grants permission to drive GPIO.

bool ic_valid(const uint8_t *p){
    if(!p||memcmp(p,"IC01",4)||p[4]!=1||p[5]!=1||p[6]<2||p[6]>12||p[7])return false;
    unsigned flow=read32(p+8),pressure=read32(p+12),pulse=read32(p+16),charge=read32(p+20);
    if(!flow||flow>100000||!pressure||pressure>10000||!pulse||pulse>1000000||!charge||charge>1000000)return false;
    for(unsigned t=0;t<2;t++){
        const uint8_t *q=p+24+100*t;
        if(read32(q)!=p[6])return false;
        for(unsigned j=0;j<12;j++){
            unsigned x=read32(q+4+8*j),y=read32(q+8+8*j);
            if(j>=p[6]){if(x||y)return false;continue;}
            if(!x||x>32000||(j&&x<=read32(q+8*j-4))||
               (t?(x!=read32(p+28+8*j)||!y||y>charge):y>=pulse))return false;
        }
    }
    for(unsigned j=224;j<256;j++)if(p[j])return false;
    return true;
}
void ic_load(const uint8_t *p){
    ic_loaded=ic_valid(p);
    if(ic_loaded)memcpy(ic,p,256);
    else memset(ic,0,256);
}
bool ic_resolve(uint8_t *p,int32_t mv){
    int32_t dead,dwell;
    if(!ic_loaded||!curve(ic+24,mv,0,1000000,&dead)||!curve(ic+124,mv,1,1000000,&dwell))return false;
    write32(p+16,read32(ic+8));write32(p+24,dead);write32(p+28,dwell);
    return true;
}
bool schedule_resolve(uint8_t *p){
    const uint8_t *cfg=p+BASE_PLAN;
    if(!sample || sample_now-sample->ms>MAX_AGE_MS || memcmp(cfg,"SD01",4))return false;
    unsigned av=cfg[4],at=has_engine && es[136]?es[136]-1:cfg[5],rail=cfg[6];
    if(av>=11 || at<11 || at>14 || rail>2 || cfg[7])return false;
    uint32_t mask=(1u<<av)|(1u<<at)|(1u<<15);
    if((sample->valid&mask)!=mask ||
       ((sample->missing|sample->low|sample->high|sample->config)&mask) ||
       (sample->supply&(5u|(rail?1u<<(rail-1):0u))))return false;
    int32_t pa=0,mk=0,dead,dwell,mv=sample->value[15];
    if(mv<=0 || sample->value[av]<=0 || sample->value[at]<=0 ||
       (configured?(av!=wb[4] || rail!=wb[6] || (invalid&1)):
                       !curve(cfg+8,sample->value[av],1,2000000,&pa)) ||
       (!(has_engine && es[136]) && !curve(cfg+140,sample->value[at],100000,1000000,&mk)) ||
       (!ic_loaded && (!curve(cfg+272,mv,0,1000000,&dead) ||
       !curve(cfg+404,mv,1,1000000,&dwell))))return false;
    if(has_engine){
        write32(p,read32(es+68));
        if(es[136]){
            if(!(available&2))return false;
            mk=measured[1]*100+273150;
        }
    }
    if(configured)pa=(int32_t)feedback.pa;
    write32(p+4,pa);write32(p+8,(mk+500)/1000);
    if(ic_loaded)return ic_resolve(p,mv);
    write32(p+24,dead);write32(p+28,dwell);
    return true;
}

// WB01: AV indices, MAP supply and two curves. Count + up to 15 pairs each.
bool wb_profile_valid(const uint8_t *p){
    if(memcmp(p,"WB01",4) || p[4]>=11 || p[5]>=11 || p[4]==p[5] || p[6]>2 || p[7])return false;
    for(unsigned t=0;t<2;t++){
        const uint8_t *a=p+8+t*124;
        unsigned n=read32(a);
        if(n<2 || n>15)return false;
        int direction=0;
        for(unsigned j=0;j<n;j++){
            unsigned mv=read32(a+4+8*j),v=read32(a+8+8*j);
            if(mv>5000 || (t?(v<100 || v>5000):(!v || v>2000000)))return false;
            if(j){
                unsigned prev=read32(a+8*j);
                int step=v>prev?1:-1;
                if(mv<=read32(a+8*j-4)||v==prev||(direction && direction!=step))return false;
                direction=step;
            }
        }
        for(unsigned j=4+8*n;j<124;j++)if(a[j])return false;
    }
    return true;
}
void wb_load(const uint8_t *p){
    configured=p && wb_profile_valid(p);
    if(configured)memcpy(wb,p,WB_SIZE);
    reset_motion();seen_adc=false;invalid=3;
    memset(&feedback,0,sizeof feedback);
}
static void wb_step(void){
    if(!configured || !sample || sample_now-sample->ms>200){
        invalid=3;seen_adc=false;feedback.flags=0;return;
    }
    if(seen_adc && last_adc==sample->ms)return;
    seen_adc=true;last_adc=sample->ms;
    feedback.ms=last_adc;
    feedback.pa=feedback.lambda=0;
    feedback.flags=0;
    invalid=0;
    for(unsigned t=0;t<2;t++){
        unsigned ch=wb[4+t],bit=1u<<ch;
        int32_t mv=sample->value[ch],v;
        if(!(sample->valid&bit) || ((sample->missing|sample->low|sample->high|sample->config)&bit) ||
           (!t && wb[6] && (sample->supply&(4u|(1u<<(wb[6]-1))))) ||
           mv<=0 || mv>=5000 ||
           !curve(wb+8+124*t,mv,t?100:1,t?5000:2000000,&v)){
            invalid|=1u<<t;
        }else if(t)feedback.lambda=v;else feedback.pa=v;
    }
    if(!invalid)feedback.flags=AT_SENSOR_OK;
}
void wb_report(uint8_t *out){
    write32(out,feedback.ms);write32(out+4,configured?invalid:7);
    write32(out+8,(invalid&1)?0:feedback.pa);
    write32(out+12,(invalid&2)?0:feedback.lambda);
}
// A synchronized crank alone can also mean cranking or coasting.
static struct {
    uint32_t edge,losses,last_edge,rpm;
    bool tracking,moving,applied;
} motion;
static void reset_motion(void){
    memset(&motion,0,sizeof motion);
    feedback.flags&=AT_SENSOR_OK;
    feedback.correction=0;
}
static bool synchronized(const trig_report *r){
    return r && r->enabled && !r->monitor && r->sync && r->phase &&
           r->fault==TR_OK && r->rpm>=600 && r->rpm<=30000 && (!has_engine || r->rpm>read32(es+72));
}
void autotune_capture(const trig_report *r){
    if(!synchronized(r)){reset_motion();return;}
    if(!motion.tracking || motion.losses!=r->losses ||
       sample_now-motion.last_edge>200 || r->edges-motion.edge>0x7fffffffu){
        reset_motion();
        motion.tracking=true;
        motion.losses=r->losses;
        motion.last_edge=sample_now;
    }else if(motion.edge!=r->edges){
        motion.moving=true;
        motion.last_edge=sample_now;
    }
    motion.edge=r->edges;
    motion.rpm=r->rpm;
    if(!seen_adc || invalid || sample_now-engine_ms>200 || !(feedback.flags&AT_RUNNING))
        motion.applied=false;
}
void autotune_applied(const control_cycle *c){
    motion.applied=false;
    feedback.flags&=AT_SENSOR_OK;
    feedback.correction=0;
    if(!c || !motion.moving || !(feedback.flags&AT_SENSOR_OK) ||
       c->adc_ms!=feedback.ms || sample_now-c->timestamp>200 ||
       c->edge!=motion.edge || c->losses!=motion.losses || !c->running ||
       !c->wideband_ready)return;
    if(!c->fuel_cut && !c->spark_cut && (!c->fuel_confirmed || !c->spark_confirmed))return;
    engine_ms=c->timestamp;
    feedback.correction=c->correction_milli;
    feedback.flags|=AT_RUNNING | (c->warm?AT_WARM:0) |
        ((c->fuel_cut||c->spark_cut)?AT_CUT:0) | (c->enrichment?AT_ACCEL:0);
    motion.applied=true;
}
void autotune_state(uint8_t *out){
    memcpy(out,"ENG1",4);
    write32(out+4,motion.rpm);
    write32(out+8,motion.losses);
    write32(out+12,(motion.tracking?1u:0)|(motion.moving?2u:0)|
        (motion.applied?4u:0)|(stored&&ready?8u:0));
}
static unsigned nearest_index(const int32_t *axis,unsigned size,int32_t value){
    unsigned i=0;
    while(i+1<size && (int64_t)value*2>(int64_t)axis[i]+axis[i+1])i++;
    return i;
}
void autotune_report(uint8_t *out,const trig_report *r,bool diagnostic){
    memset(out,0,44);
    write32(out,feedback.ms);
    unsigned flags=feedback.flags;
    unsigned status=0;
    if(diagnostic)status=1;
    else if(!(flags&AT_SENSOR_OK) || sample_now-feedback.ms>250 ||
            !feedback.pa || feedback.pa>2000000 || feedback.lambda<500 || feedback.lambda>1500)status=2;
    else if(!synchronized(r) || !motion.moving || motion.edge!=r->edges || motion.losses!=r->losses || sample_now-motion.last_edge>200)status=3;
    else if(!motion.applied || sample_now-engine_ms>200 || !(flags&AT_RUNNING) || !(flags&AT_WARM))status=4;
    else if(flags&AT_CUT)status=5;
    else if(flags&AT_ACCEL)status=6;
    else if(!ready || !stored)status=7;
    else if(feedback.correction<700 || feedback.correction>1300)status=8;
    if(status){write32(out+4,status);return;}
    int32_t rpm=r->rpm,pa=feedback.pa,target;
    for(unsigned i=0;i<2;i++){
        calibration_map *m=surfaces+i;
        if(rpm<m->x[0] || rpm>m->x[m->nx-1] || pa<m->y[0] || pa>m->y[m->ny-1]){
            write32(out+4,9);return;
        }
    }
    if(!map_lookup(surfaces+1,rpm,pa,&target) || target<500 || target>1500){write32(out+4,7);return;}
    calibration_map *m=surfaces;
    unsigned x=nearest_index(m->x,m->nx,rpm),y=nearest_index(m->y,m->ny,pa);
    write32(out+8,rpm);write32(out+12,pa);write32(out+16,feedback.lambda);
    write32(out+20,target);write32(out+24,feedback.correction);
    write32(out+28,y);write32(out+32,x);write32(out+36,m->values[y*m->nx+x]);write32(out+40,ve_crc);
}

// ES01: event plan, displacement, cranking threshold, CLT/IAT/TPS.
// AT channels use resistance in ohms, AV channels millivolts.
// Output values are signed tenths of degrees C or percent.
bool es_valid(const uint8_t *p){
    if(!p || memcmp(p,"ES01",4) || p[67] || !read32(p+68) || read32(p+68)>100000 ||
       read32(p+72)>65535 || p[7]!=1)return false;
    struct engine_settings e={.type=p[4],.cylinders=p[5],.mode=p[6],.displacement_cc=read32(p+68)};
    uint32_t angles[12];
    memcpy(e.order,p+7,12);
    for(unsigned i=0;i<12;i++){
        e.tdc_cdeg[i]=read32(p+19+4*i);
        if((i>=e.cylinders && e.order[i]) || ((!e.mode || i>=e.cylinders) && e.tdc_cdeg[i]))return false;
    }
    if(engine_angles(&e,0,angles)!=CONFIG_VALID)return false;
    unsigned used=0;
    for(unsigned j=0;j<3;j++){
        const uint8_t *q=p+76+j*60;
        unsigned pin=q[0],n=q[1];
        if(!pin){for(unsigned k=1;k<60;k++)if(q[k])return false;continue;}
        if((j==2?pin>11:(pin<12||pin>15)) || (used&(1u<<pin)) ||
           n<2 || n>7 || q[2] || q[3])return false;
        used|=1u<<pin;
        int32_t last=0,dir=0;
        uint32_t prev=0;
        for(unsigned i=0;i<n;i++){
            uint32_t x=read32(q+4+i*8);
            int32_t y=(int32_t)read32(q+8+i*8);
            if((i && x<=prev) || (j==2?x>5000:(!x||x>10000000)) ||
               (j==2?(y<0||y>1000):(y< -1000||y>3000)))return false;
            if(i==1)dir=y>last?1:-1;
            if(i && (y-last)*dir<=0)return false;
            prev=x;last=y;
        }
        for(unsigned k=4+n*8;k<60;k++)if(q[k])return false;
    }
    return true;
}
bool es_matches(const uint8_t *plan){return !has_engine || !memcmp(es+4,plan,63);}
bool es_accept_wb(const uint8_t *p){
    return !has_engine || !es[196] || (es[196]!=p[4]+1 && es[196]!=p[5]+1);
}
bool es_accept(const uint8_t *p){
    return es_valid(p) && (!configured || !p[196] || (p[196]!=wb[4]+1 && p[196]!=wb[5]+1));
}
void es_load(const uint8_t *p){
    has_engine=p && es_accept(p);
    if(has_engine)memcpy(es,p,256);
    else memset(es,0,256);
    available=0;reset_motion();
}
static void es_step(void){
    available=0;
    if(!has_engine || !sample || sample_now-sample->ms>200)return;
    for(unsigned j=0;j<3;j++){
        const uint8_t *q=es+76+60*j;
        if(!q[0])continue;
        unsigned ch=q[0]-1,bit=1u<<ch;
        int32_t raw=sample->value[ch];
        if(!(sample->valid&bit) || ((sample->missing|sample->low|sample->high|sample->config)&bit)
           || raw<=0 || (j==2 && raw>=5000))continue;
        for(unsigned i=1;i<q[1];i++){
            int32_t a=read32(q+8*i-4),b=read32(q+8*i+4);
            if(raw<a || raw>b)continue;
            int32_t y=read32(q+8*i),z=read32(q+8*i+8);
            measured[j]=y+(int64_t)(z-y)*(raw-a)/(b-a);
            available|=1u<<j;break;
        }
    }
}
void es_report(uint8_t *out){
    memcpy(out,"ES01",4);
    write32(out+4,available);
    for(unsigned j=0;j<3;j++)write32(out+8+j*4,(available&(1u<<j))?measured[j]:0);
}

const uint8_t *bench_geometry(void){return has_engine?es:NULL;}

unsigned bench_pg(void){
    return !sample || sample_now-sample->ms>200 || sample->supply>3 ? 4 : sample->supply;
}
uint32_t bench_vbat(void){
    const unsigned bit=1u<<15;
    if(!sample || sample_now-sample->ms>200 || !(sample->valid&bit) ||
       ((sample->missing|sample->low|sample->high|sample->config)&bit) ||
       sample->value[15]<=0)return 0;
    return sample->value[15];
}

uint32_t bench_voltage(void){
    return bench_pg()?0:bench_vbat();
}
