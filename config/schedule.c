// Passive one-cycle prediction. No pin mapping, timer callbacks or persistent state.
#include "schedule.h"
#include "maps.h"
#include <string.h>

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
// area of at least 408 bytes, disjoint from the request (>= 876 bytes).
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
       !nx || !ny || nx>8 || ny>8 || in[39])return false;
    int32_t x[8],y[8],values[64],ve,lambda,advance;
    const uint8_t *src=in+40;
    for(unsigned i=0;i<nx;i++,src+=4)x[i]=(int32_t)read32(src);
    for(unsigned i=0;i<ny;i++,src+=4)y[i]=(int32_t)read32(src);
    calibration_map m={x,y,values,nx,ny,nx*ny};
    if(x[0]<0 || y[0]<0 || !table_value(&src,&m,values,1,5000,r->rpm,pa,&ve) ||
       !table_value(&src,&m,values,1,5000,r->rpm,pa,&lambda) ||
       !table_value(&src,&m,values,-36000,36000,r->rpm,pa,&advance))return false;
    // Ideal dry air, cylinder volume in cc, VE/lambda/AFR in thousandths.
    double air_mg=(double)pa*cc*ve/(287.05*kelvin*e->cylinders*1000.0);
    double fuel_mg=air_mg*1000000.0/afr/lambda;
    double effective=fuel_mg*60000000.0/flow/density;
    if(effective<0.5 || effective+dead+0.5>=period)return false;
    unsigned pulse=(unsigned)(effective+0.5)+dead;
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
