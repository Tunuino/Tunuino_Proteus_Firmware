#include "../inputs/timed.h"
#include "../config/schedule.h"
#include "notes.h"
#include "../config/alternator.h"
_Static_assert(ALT_OFFSET+ALT_SIZE==TEXT_SIZE-1,"alternator layout");
#include "../config/routes.h"
#include "../config/engine.h"
#include "package.h"
#include <string.h>

#define MAGIC 0x314e4e54u
#define VALID 0x54ab1234u

static int blank(const note_t *p) {
    const uint8_t *b=(const uint8_t*)p;
    for(size_t i=0;i<sizeof *p;i++) if(b[i]!=255) return 0;
    return 1;
}
static int valid(const note_t *p,uint32_t magic) {
    return p->magic==magic && p->valid==VALID && p->seq && !p->text[TEXT_SIZE-1]
        && p->crc==image_crc((const uint8_t*)p,offsetof(note_t,crc));
}

// OM01, Proteus revision, volts, 12 push-pull IGN, 2 TLE9201,
// 16 VNLD5160 clamps. Only the fitted board profile is accepted.
static const uint8_t modes[]={'O','M','0','1',7,5,12,1,2,2,16,3};
enum { MODES_OFFSET=12+92 };
enum { PART=0x31504d54u, SET=0x31534d54u };
static uint32_t get_be(const uint8_t *);
static int map_valid(const uint8_t *p,unsigned id){
    uint32_t nx=get_be(p),ny=get_be(p+4);
    if(!nx || nx>20 || !ny || ny>20 || id>2)return 0;
    unsigned n=2+nx+ny+nx*ny;
    for(unsigned i=2;i<n;i++){
        int32_t v=(int32_t)get_be(p+4*i);
        if(i<2+nx+ny){
            if(v<0 || (unsigned)v>=(i<2+nx?30001u:5000001u) ||
               (i!=2 && i!=2+nx && (unsigned)v<=get_be(p+4*i-4)))return 0;
        }else if(id==0?(v<1 || v>5000):id==1?(v<500 || v>1500):(v< -18000 || v>18000))return 0;
    }
    for(unsigned i=4*n;i<TEXT_SIZE;i++)if(p[i])return 0;
    return 1;
}
enum { WB_OFFSET=1768 };
// Session-only map overrides. Never included in an unrelated flash write.
static uint8_t staged[3][WB_OFFSET];
static unsigned pending_maps;
extern bool ic_valid(const uint8_t *);
extern void ic_load(const uint8_t *);
static uint8_t drafts[3][256];
static unsigned pending_profiles;
_Static_assert(WB_OFFSET+WB_SIZE<TEXT_SIZE,"sensor calibration storage");
static int journal(uint8_t *body,int write,unsigned offset) {
    uint32_t magic=offset==4?0x31434454u:MAGIC;
    unsigned next[2]={0}, active=0;
    int protected_bank[2]={0};
    const note_t *last=NULL;
    for(unsigned bank=0;bank<2;bank++) {
        const note_t *base=note_bank(bank+offset);
        for(unsigned i=0;i<COUNT;i++) {
            const note_t *p=base+i;
            if(blank(p)) continue;
            // Only our own journal can be recycled. Never erase unknown data.
            int part=offset==4 && p->magic>=PART && p->magic<=PART+2;
            int set=offset==4 && p->magic==SET;
            if(!part && !set && p->magic!=magic){
                // Only the shared configuration area may contain legacy bytes.
                // A commit marker with damaged magic must still fail closed.
                if(offset!=4 || p->valid==VALID)return 0;
                protected_bank[bank]=1;
                next[bank]=i+1;
                continue;
            }
            if(p->valid!=UINT32_MAX && !valid(p,p->magic))return 0;
            next[bank]=i+1;
            if(part || p->valid!=VALID)continue;
            if(set){
                if(i<3)return 0;
                for(int j=0;j<3;j++)if(!valid(p-3+j,PART+j) || p[j-3].seq!=p->seq)return 0;
            }
            if(!last || p->seq>last->seq) { last=p; active=bank; }
        }
    }
    uint32_t seq=last?last->seq:0;
    uint8_t *text=body+24;
    int engine=offset==4 && write==21;
    int actuator=offset==4 && write==23;
    int sensor=offset==4 && (write==16 || engine || actuator);
    int edit=offset==4 && write>=10 && write<=12;
    int bundle=offset==4 && last && last->magic==SET;
    const uint8_t *profile=bundle?last[engine || write==22?-3:(actuator || write==24?-2:-1)].text+WB_OFFSET:NULL;
    if(offset==4 && write==18){ic_load(bundle?last[-2].text+WB_OFFSET:NULL);wb_load(profile);es_load(bundle?last[-3].text+WB_OFFSET:NULL);return 1;}
    if(offset==4 && (write==17 || write==22 || write==24)){
        memcpy(body+20,&seq,4);
        memset(text,0,TEXT_SIZE);
        if(profile)memcpy(text,profile,WB_SIZE);
        return 1;
    }
    if(offset==4 && write==20){
        if(timed_busy() || (!bundle && pending_maps!=7))return 0;
        const uint8_t *pages[3];
        for(int j=0;j<3;j++)
            pages[j]=(pending_maps&(1u<<j))?staged[j]:last[j-3].text;
        return maps_restore(pages,body+140);
    }
    if(offset==4 && write>=13 && write<=15){
        memcpy(body+20,&seq,4);
        memset(text,0,TEXT_SIZE);
        if(bundle)memcpy(text,last[(int)write-16].text,WB_OFFSET);
        return 1;
    }
    if(write) {
        uint32_t expected;
        memcpy(&expected,body+20,4);
        if(expected!=seq || text[TEXT_SIZE-1]) return 0;
        // Merge with the current companion section only after revision check.
        if(offset==4 && !edit && !sensor){
            if(write==4){
                memmove(text+ALT_OFFSET,text,ALT_SIZE);
                if(last)memcpy(text,last->text,ALT_OFFSET);
                else memset(text,0,ALT_OFFSET);
            }else if(write==3){
                if(last)memcpy(text,last->text,TEXT_SIZE);
                else memset(text,0,TEXT_SIZE);
                memcpy(text+MODES_OFFSET,modes,sizeof modes);
            }else if(write==2){
                if(last)memcpy(text+ALT_OFFSET,last->text+ALT_OFFSET,ALT_SIZE);
                memcpy(text+MODES_OFFSET,modes,sizeof modes);
                memmove(text+12,text,92);
                if(last)memcpy(text,last->text,12);else memset(text,0,12);
            }else if(last)memcpy(text+12,last->text+12,TEXT_SIZE-12);
        }
        if(sensor?(!profile || memcmp(profile,text,WB_SIZE)):edit?(!bundle || memcmp(last[write-13].text,text,WB_OFFSET)):(!last || memcmp(last->text,text,TEXT_SIZE))) {
            if(seq==UINT32_MAX) return 0;
            unsigned slots=sensor||edit||bundle?4:1;
            // Prefer a clean bank. Never erase a bank with unknown bytes.
            // If both contain legacy data, only append beyond the last
            // occupied slot. Never recycle the latest committed record.
            unsigned latest=active;
            if(protected_bank[active] && !protected_bank[active^1] &&
               next[active^1]+slots<=COUNT)active^=1;
            if(next[active]+slots>COUNT)active^=1;
            int erase=next[active]+slots>COUNT;
            if(erase && protected_bank[active] && !last)active^=1;
            if(erase && (protected_bank[active] || (last && active==latest)))return 0;
            unsigned slot=erase?0:next[active];
            note_t n;
            if(slots==4){
                for(int j=0;j<3;j++){
                    memset(&n,0,sizeof n);n.magic=PART+j;n.seq=seq+1;n.valid=VALID;
                    if(edit && write==10+j)memcpy(n.text,text,TEXT_SIZE);
                    else if(bundle)memcpy(n.text,last[j-3].text,TEXT_SIZE);
                    {
                        if(sensor && j==(engine?0:actuator?1:2))memcpy(n.text+WB_OFFSET,text,WB_SIZE);
                        else if(bundle)memcpy(n.text+WB_OFFSET,last[j-3].text+WB_OFFSET,WB_SIZE);
                    }
                    n.crc=image_crc((const uint8_t*)&n,offsetof(note_t,crc));
                    if(!note_program(active+offset,slot,&n,erase) ||
                       memcmp(note_bank(active+offset)+slot,&n,sizeof n))return 0;
                    erase=0;slot++;
                }
            }
            memset(&n,0,sizeof n);n.magic=slots==4?SET:magic;n.seq=seq+1;n.valid=VALID;
            if(!edit && !sensor)memcpy(n.text,text,TEXT_SIZE);
            else if(last)memcpy(n.text,last->text,TEXT_SIZE);
            n.crc=image_crc((const uint8_t*)&n,offsetof(note_t,crc));
            if(!note_program(active+offset,slot,&n,erase)) return 0;
            last=note_bank(active+offset)+slot;
            if(!valid(last,n.magic) || memcmp(last,&n,sizeof n)) return 0;
            seq=last->seq;
        }
    }
    memcpy(body+20,&seq,4);
    if(sensor){memset(text,0,TEXT_SIZE);memcpy(text,last[engine?-3:actuator?-2:-1].text+WB_OFFSET,WB_SIZE);}
    else if(edit)memcpy(text,last[write-13].text,WB_OFFSET);
    else if(last) memcpy(text,last->text,TEXT_SIZE);
    else memset(text,0,TEXT_SIZE);
    return 1;
}

static uint8_t packet[NOTE_PACKET];
void wb_boot(void){
    wb_load(NULL);ic_load(NULL);
    journal(packet+2,18,4);
}
static unsigned have;
static uint32_t last_byte;
#include "sha256.h"
int challenge(uint8_t *);
static uint8_t policy[NOTE_BODY],nonce[16];
static int unlocked,issued;
static uint8_t selected[8],saved[12];
void tdc_select(const uint8_t *key){
    memset(selected,0,sizeof selected);
    memset(saved,0,sizeof saved);
    if(key) memcpy(selected,key,8);
}
int tdc_saved(unsigned *offset,unsigned *flip){
    if(!selected[0] || saved[11]!=1 || memcmp(selected,saved,8)) return 0;
    *offset=saved[8]*256u+saved[9]; *flip=saved[10];
    return *offset<7200 && *flip<=1;
}
static int restore_pending=1,restore_profiles;

void restore_control_maps(void){
    if(restore_profiles){
        restore_profiles=0;
        wb_load(NULL);es_load(NULL);ic_load(NULL);
        journal(policy,18,4);
    }
    if(restore_pending && !timed_busy()){
        journal(policy,20,4);
        restore_pending=0;
    }
}
extern void bench_stop(void);
extern int bench_request(uint8_t *,const uint8_t *);
extern const uint8_t *bench_geometry(void);
static unsigned fixture_armed,fixture_k,fixture_used;
static uint8_t repeat_order[24],repeat_ticket[16];
static unsigned repeat_len,repeat_index;
static uint32_t repeat_at;
static uint32_t fixture_at,fixture_last;
static uint8_t fixture_token[16];
void note_reset(void) { repeat_len=0; fixture_armed=0; timed_cancel(); bench_stop(); if(pending_profiles)restore_profiles=1;pending_profiles=0;pending_maps=0;restore_pending=1;maps_discard();have=issued=unlocked=0; }
static int proof(const uint8_t *body) {
    if(!issued) return 0;
    issued=0;
    uint8_t pad[64]={0},mac[32];
    memcpy(pad,policy+234,32);
    for(unsigned i=0;i<64;i++) pad[i]^=0x36;
    SHA256_CTX ctx;
    sha256_init(&ctx);
    sha256_update(&ctx,pad,64);
    sha256_update(&ctx,nonce,16);
    sha256_update(&ctx,body,24);
    sha256_final(&ctx,mac);
    for(unsigned i=0;i<64;i++) pad[i]^=0x36^0x5c;
    sha256_init(&ctx);
    sha256_update(&ctx,pad,64);
    sha256_update(&ctx,mac,32);
    sha256_final(&ctx,mac);
    volatile unsigned diff=0;
    for(unsigned i=0;i<32;i++) diff|=mac[i]^body[24+i];
    return diff==0;
}
static uint32_t get_be(const uint8_t *p);
static const trig_report *snapshot;
void tdc_snapshot(const trig_report *r){
    snapshot=r;
    if(repeat_len||fixture_armed){
        extern uint32_t bench_voltage(void);
        unsigned mv=bench_voltage();
        if(!r||r->rpm||r->sync||!tdc_idle()||timed_busy()||mv<11000||mv>14500||
           pending_profiles||pending_maps||(repeat_len && last_byte-repeat_at>12500u)){
            repeat_len=fixture_armed=0;
        }
    }
}
// Read-only last-edge diagnostic. Never infer compression from a 360-degree crank.
static int cylinder_query(uint8_t *b){
    unsigned offset,flip;
    if(!tdc_saved(&offset,&flip) || memcmp(b+24,saved,12))return 0;
    struct engine_settings e={.type=b[36],.cylinders=b[37],.mode=b[38]};
    if(!es_matches(b+36))return 0;
    if(b[39]!=1 || !e.cylinders || e.cylinders>12 || e.type>1)return 0;
    memcpy(e.order,b+39,e.cylinders);
    if(e.mode==MANUAL_TDC)for(unsigned i=0;i<e.cylinders;i++)e.tdc_cdeg[i]=get_be(b+51+i*4);
    uint32_t events[12];
    if(event_angles(&e,events)!=CONFIG_VALID)return 0;
    if(!memcmp(b,"TNSCGET1",8)){
        _Static_assert(100+LIVE_PLAN<=1600 && 1600+408<=NOTE_BODY,"plan bounds");
        uint8_t *plan=b+1600;
        unsigned flags=b[139],live=flags&1;
        if(flags>5)return 0;
        if(flags&4){
            if(b[99]!=2 && b[99]!=4 && !journal(b,20,4))return 0;
            flags=2|live;
        }
        if(live && b[99]!=4 && b[99]!=2 && !schedule_resolve(b+100))return 0;
        b[139]=flags&2;
        memset(plan,0,408);
        const trig_report *s=snapshot;
        if((!live || (b[99]!=4 && b[99]!=2)) && s && s->enabled && s->sync && s->rpm && s->fault==TR_OK){
            if(e.type==PISTON_4_STROKE && !s->phase)plan[0]=1;
            else if(!schedule_preview(b+100,plan,&e,s,offset,flip))return 0;
        }
        b[139]=(uint8_t)flags;
        unsigned timed=b[99];
        if(timed>4)return 0;
        if(timed==4)timed_cancel();
        if(timed==3 && plan[0]==2 && !continuous_start(b+100,&e,s,offset,flip))return 0;
        if(timed==1 && plan[0]==2 && !timed_start(plan,s,e.type==PISTON_4_STROKE))return 0;
        memcpy(b+36,plan,408);
        memset(b+444,0,NOTE_BODY-444);
        if(timed)timed_status(b+444);
        return 4;
    }
    memset(b+36,0,NOTE_BODY-36);
    const trig_report *r=snapshot;
    if(!r || !r->enabled || !r->sync || !r->rpm || r->fault!=TR_OK)return 3;
    if(e.type==PISTON_4_STROKE && !r->phase){b[36]=1;return 3;}
    unsigned cycle=e.type==PISTON_4_STROKE?72000:36000;
    unsigned a=tdc_position(r,offset,flip)*10%cycle;
    unsigned i=0;
    while(i+1<e.cylinders && events[i+1]<=a)i++;
    unsigned next=(i+1)%e.cylinders;
    b[36]=2;b[37]=e.order[i];b[38]=e.order[next];
    unsigned values[]={a,a-events[i],(next?events[next]:cycle)-a,r->rpm};
    for(unsigned j=0;j<4;j++)for(unsigned k=0;k<4;k++)b[40+4*j+k]=values[j]>>(24-8*k);
    return 3;
}
static int access_request(uint8_t *b) {
    if(!memcmp(b,"TNFXOFF1",8)){repeat_len=fixture_armed=0;return 18;}
    if(!memcmp(b,"TNIOSIM1",8) && b[20]==2){bench_stop();b[20]=0;return 14;}
    if(!journal(policy,0,2)) { unlocked=0; return 0; }
    int active=policy[24];
    if(!memcmp(b,"TNIOSIM1",8)){
        if((active && !unlocked) || (b[20]==1 && (pending_profiles || !tdc_idle())))return 0;
        if(!tdc_idle())bench_stop();
        return bench_request(b+20,bench_geometry())?14:0;
    }
    if(!memcmp(b,"TNWBGET1",8)||!memcmp(b,"TNWBPUT1",8)){
        if(active && !unlocked)return 0;
        int put=b[4]=='P';
        if(put){
            if(pending_profiles||!tdc_idle()||timed_busy()||!wb_profile_valid(b+24)||!es_accept_wb(b+24))return 0;
            for(unsigned i=24+WB_SIZE;i<NOTE_BODY;i++)if(b[i])return 0;
        }
        if(!journal(b,put?16:17,4))return 0;
        if(put)wb_load(b+24);
        wb_report(b+24+WB_SIZE);
        return 12;
    }
    if(!memcmp(b,"TNATGET1",8)){
        if(active && !unlocked)return 0;
        memset(b+20,0,NOTE_BODY-20);
        autotune_report(b+20,snapshot,timed_busy());
        memcpy(b+64,"WBL1",4);
        wb_report(b+68);
        es_report(b+100);
        autotune_state(b+84);
        return 11;
    }
    if(!memcmp(b,"TNESGET1",8)||!memcmp(b,"TNESSET1",8)||!memcmp(b,"TNESSAV1",8)){
        unsigned id=b[24],read=b[4]=='G',save=b[5]=='A';
        if(id<3 || id>5 || (active && !unlocked))return 0;
        unsigned index=id-3,bit=1u<<index;
        if(!journal(policy,index==2?24:index?17:22,4))return 0;
        int permanent=1;
        if(read)memcpy(b+20,policy+20,NOTE_BODY-20);
        else{
            if(timed_busy() || memcmp(policy+20,b+20,4))return 0;
            for(unsigned i=25+256;i<NOTE_BODY;i++)if(b[i])return 0;
            memmove(b+24,b+25,256);b[280]=0;
            if(index==2?!ic_valid(b+24):index?(!wb_profile_valid(b+24)||!es_accept_wb(b+24)):!es_accept(b+24))return 0;
            if(save && (!(pending_profiles&bit)||memcmp(drafts[index],b+24,256)))return 0;
            int same=!memcmp(policy+24,b+24,256);
            // Do not change engine geometry or routing during rotation.
            if(!tdc_idle()){
                if(!save)return 0;
                permanent=0;
            }else if(!same && !save){
                memcpy(drafts[index],b+24,256);pending_profiles|=bit;
                permanent=0;
            }else{
                if(!same && !journal(b,index==2?23:index?16:21,4))return 0;
                pending_profiles&=~bit;
            }
            if(index==2)ic_load(b+24);else if(index)wb_load(b+24);else es_load(b+24);
        }
        memmove(b+25,b+24,TEXT_SIZE-1);b[24]=id;
        return permanent?10:13;
    }
    if(!memcmp(b,"TNSMSET1",8) || !memcmp(b,"TNSMSAV1",8)){
        unsigned id=b[24],save=b[5]=='A';
        if(id>2 || (active && !unlocked) || timed_busy())return 0;
        memmove(b+24,b+25,TEXT_SIZE-1);b[NOTE_BODY-1]=0;
        if(!map_valid(b+24,id) || !journal(policy,13+id,4) || memcmp(policy+20,b+20,4))return 0;
        unsigned bit=1u<<id;
        if(save && (!(pending_maps&bit) || memcmp(staged[id],b+24,WB_OFFSET)))return 0;
        int same=!memcmp(policy+24,b+24,WB_OFFSET);
        if(!same && !save){
            memcpy(staged[id],b+24,WB_OFFSET);
            pending_maps|=bit;
            maps_discard();restore_pending=1;
        }
        int permanent=same || (save && tdc_idle());
        if(permanent){
            if(!same && !journal(b,10+id,4))return 0;
            pending_maps&=~bit;
            maps_discard();restore_pending=1;
        }
        memmove(b+25,b+24,TEXT_SIZE-1);b[24]=id;
        return permanent?10:13;
    }
    if(!memcmp(b,"TNTMGET1",8)||!memcmp(b,"TNTMPUT1",8)){
        unsigned id=b[24],put=b[4]=='P';
        if(id>2 || (active && !unlocked))return 0;
        memmove(b+24,b+25,TEXT_SIZE-1);b[NOTE_BODY-1]=0;
        if(put && (!tdc_idle() || timed_busy() || !map_valid(b+24,id)))return 0;
        if(!journal(b,(put?10:13)+id,4))return 0;
        if(put){pending_maps&=~(1u<<id);maps_discard();restore_pending=1;}
        memmove(b+25,b+24,TEXT_SIZE-1);b[24]=id;
        return 10;
    }
    if(!memcmp(b,"TNALGET1",8) || !memcmp(b,"TNALPUT1",8)){
        if(active && !unlocked)return 0;
        int put=b[4]=='P';
        if(put){
            if(!tdc_idle() || !alt_valid(b+24))return 0;
            for(unsigned i=24+ALT_SIZE;i<NOTE_BODY;i++)if(b[i])return 0;
        }
        if(!journal(b,put?4:0,4))return 0;
        memmove(b+24,b+24+ALT_OFFSET,ALT_SIZE);
        memset(b+24+ALT_SIZE,0,NOTE_BODY-24-ALT_SIZE);
        if(!alt_valid(b+24))for(unsigned i=24;i<24+ALT_SIZE;i++)if(b[i])return 0;
        return 8;
    }
    if(!memcmp(b,"TNOMGET1",8) || !memcmp(b,"TNOMPUT1",8)){
        if(active && !unlocked)return 0;
        int put=b[4]=='P';
        if(put){
            if(!tdc_idle() || memcmp(b+24,modes,sizeof modes))return 0;
            for(unsigned i=24+sizeof modes;i<NOTE_BODY;i++)if(b[i])return 0;
        }
        if(!journal(b,put?3:0,4))return 0;
        uint8_t *stored=b+24+MODES_OFFSET;
        const uint8_t empty[sizeof modes]={0};
        int committed=!memcmp(stored,modes,sizeof modes);
        if(!committed && memcmp(stored,empty,sizeof modes))return 0;
        memset(b+24,0,NOTE_BODY-24);
        memcpy(b+24,modes,sizeof modes);
        b[24+sizeof modes]=committed;
        return 7;
    }
    if(!memcmp(b,"TNOCGET1",8) || !memcmp(b,"TNOCPUT1",8)){
        if(active && !unlocked)return 0;
        int put=b[4]=='P';
        if(put){
            if(!tdc_idle() || memcmp(b+24,"OC01",4))return 0;
            // Catalogue hash then GP16/INJ16/IGN12/Virtual12. Zero is automatic.
            for(unsigned i=0;i<56;i++)if(b[60+i]>(i<44?221:220))return 0;
            for(unsigned i=116;i<NOTE_BODY;i++)if(b[i])return 0;
        }
        if(!journal(b,put?2:0,4))return 0;
        memmove(b+24,b+36,92);
        memset(b+116,0,NOTE_BODY-116);
        return 6;
    }
    // The operator must independently isolate all loads. No connection
    // sensing is available. The ticket is short lived and consumed on use.
    unsigned armed=fixture_armed;
    fixture_armed=0;
    // A repeat session stores only a channel order. No timer can emit another
    // pulse. Each step needs the previous reply and a fresh host request.
    if(!memcmp(b,"TNFXSEQ1",8)||!memcmp(b,"TNFXNXT1",8)){
        extern int fixture_once(unsigned);
        extern uint32_t bench_voltage(void);
        unsigned len=repeat_len,mv=bench_voltage();
        repeat_len=0;
        if((active&&!unlocked)||!tdc_idle()||timed_busy()||
           (snapshot&&(snapshot->rpm||snapshot->sync))||
           pending_profiles||pending_maps||mv<11000||mv>14500||
           memcmp(b+20,"NOLOAD07",8))return 0;
        if(b[4]=='S'){
            len=b[28];
            if(!len||len>24)return 0;
            uint32_t seen=0;
            for(unsigned i=0;i<len;i++){
                unsigned k=b[29+i*2];
                if(k>=24 || routes[k].cavity!=b[30+i*2] || (seen&(1u<<k)))return 0;
                seen|=1u<<k;repeat_order[i]=k;
            }
            repeat_index=0;
        }else{
            if(!len||last_byte-repeat_at>12500u||
               memcmp(b+80,repeat_ticket,16)||b[28]!=repeat_order[repeat_index]||
               (fixture_used && last_byte-fixture_last<2000u))return 0;
            fixture_used=1;fixture_last=last_byte;
            if(!fixture_once(b[28]))return 0;
            repeat_index=(repeat_index+1)%len;
        }
        if(!challenge(repeat_ticket))return 0;
        repeat_at=last_byte;repeat_len=len;
        b[77]=repeat_order[repeat_index];
        memcpy(b+80,repeat_ticket,16);
        return b[4]=='S'?19:20;
    }
    if(!memcmp(b,"TNFXARM1",8)||!memcmp(b,"TNFXONE1",8)){
        extern int fixture_once(unsigned);
        extern uint32_t bench_voltage(void);
        repeat_len=0;
        unsigned k=b[20],mv=bench_voltage();
        if((active&&!unlocked)||k>=24||b[21]!=routes[k].cavity||
           memcmp(b+22,"NOLOAD07",8)||!tdc_idle()||timed_busy()||
           (snapshot && (snapshot->rpm||snapshot->sync))||
           pending_profiles||pending_maps||mv<11000||mv>14500||
           (fixture_used && last_byte-fixture_last<2000u))return 0;
        for(unsigned j=46;j<NOTE_BODY;j++)if(b[j])return 0;
        if(b[4]=='A'){
            if(!challenge(fixture_token))return 0;
            fixture_k=k;fixture_at=last_byte;fixture_armed=1;
            memcpy(b+30,fixture_token,16);
            return 16;
        }
        if(!armed||fixture_k!=k||last_byte-fixture_at>1500u||
           memcmp(b+30,fixture_token,16))return 0;
        fixture_used=1;fixture_last=last_byte;
        if(!fixture_once(k))return 0;
        return 17;
    }
    if(!memcmp(b,"TNIOCHK1",8)){
        extern void bench_pads(uint8_t *);
        extern uint32_t bench_voltage(void);
        if(active && !unlocked)return 0;
        memset(b+20,0,NOTE_BODY-20);
        b[20]=7;
        b[21]=(!tdc_idle()?1:0)|(timed_busy()?2:0)|(!bench_geometry()?4:0)|
              ((pending_profiles||pending_maps)?8:0);
        uint32_t mv=bench_voltage();
        for(unsigned j=0;j<4;j++)b[24+j]=mv>>(24-8*j);
        bench_pads(b+28);
        // Keep the legacy interlocked voltage at offset 24.
        extern unsigned bench_pg(void);
        extern uint32_t bench_vbat(void);
        memcpy(b+52,"PG01",4);
        mv=bench_vbat();
        for(unsigned j=0;j<4;j++)b[56+j]=mv>>(24-8*j);
        b[60]=bench_pg();
#ifdef STM32F427xx
        extern unsigned bench_pg_owner(void);
        b[61]=bench_pg_owner();
#endif
        return 15;
    }
    if(!memcmp(b,"TNOUTGET",8)){
        unsigned n=b[20];
        if((active && !unlocked) || !n || n>12)return 0;
        memset(b+21,0,NOTE_BODY-21);
        b[21]=7; // v0.7, no actuation or configuration writes
        for(unsigned i=0;i<2*n;i++){
            const route_info *r=&routes[i];
            if(route_slot(r->cylinder,r->ignition*2)!=i)return 0;
            uint8_t *row=b+24+5*i;
            row[0]=r->cylinder;row[1]=r->ignition;
            row[2]=r->bank;row[3]=r->bit;row[4]=r->cavity;
        }
        return 5;
    }
    if(!memcmp(b,"TNMAPUT1",8)){
        if((active && !unlocked) || timed_busy() || !maps_block(b+20))return 0;
        restore_pending=0;
        memset(b+32,0,NOTE_BODY-32);
        return 9;
    }
    if(!memcmp(b,"TNCYGET1",8) || !memcmp(b,"TNSCGET1",8))return active && !unlocked?0:cylinder_query(b);
    if(!memcmp(b,"TNTDGET1",8) || !memcmp(b,"TNTDPUT1",8)){
        if(active && !unlocked) return 0;
        int write=b[4]=='P';
        if(write){
            if(!tdc_idle() || memcmp(b+24,selected,8)) return 0;
            if(memcmp(b+24,"TNTR",4) && memcmp(b+24,"TNEX",4) && memcmp(b+24,"TNAD",4)) return 0;
            if(((unsigned)b[32]*256+b[33])>=7200 || b[34]>1 || b[35]!=1) return 0;
            for(unsigned i=36;i<NOTE_BODY;i++) if(b[i]) return 0;
        }
        memset(saved,0,sizeof saved);
        if(!journal(b,write,4)) return 0;
        memcpy(saved,b+24,sizeof saved);
        memset(b+36,0,NOTE_BODY-36);
        return 1;
    }
    if(!memcmp(b,"TNREAD01",8) || !memcmp(b,"TNWRITE1",8)) {
        if(active && (policy[25]&4) && !unlocked) return 0;
        return journal(b,b[2]=='W',0)?1:0;
    }
    if(!memcmp(b,"TNAUTH01",8)) {
        if(!active || memcmp(b+20,policy+20,4) || !proof(b)) return 0;
        unlocked=1;
    } else if(!memcmp(b,"TNSETL01",8)) {
        if((active && !unlocked) || b[24]>1 || b[25]>7) return 0;
        if(!b[24]) memset(b+24,0,NOTE_BODY-24);
        else {
            if(!b[42] || !b[106] || b[105] || b[233] || !memcmp(b+234,(uint8_t[32]){0},32)) return 0;
            memset(b+266,0,NOTE_BODY-266);
        }
        if(!journal(b,1,2)) return 0;
        memcpy(policy,b,NOTE_BODY);
        unlocked=b[24];
    } else if(!memcmp(b,"TNMASK01",8)) {
        if(!active || !unlocked || b[25]>7 || memcmp(b+20,policy+20,4)) return 0;
        policy[25]=b[25];
        if(!journal(policy,1,2)) return 0;
    } else if(memcmp(b,"TNLOCK01",8)) return 0;
    memset(b+20,0,NOTE_BODY-20);
    memcpy(b+20,policy+20,234-20);
    b[234]=unlocked;
    issued=0;
    if(policy[24] && !unlocked) {
        if(!challenge(nonce)) return 0;
        memcpy(b+235,nonce,16);
        issued=1;
    }
    return 2;
}
static uint32_t get_be(const uint8_t *p) {
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
}
// 0: pass to legacy parser, 1: consuming, 2: complete, -1: invalid.
int note_feed(uint8_t b,uint32_t now,const uint8_t *uid,uint8_t *out) {
    if(now-last_byte>20000u) note_reset();
    if(have && now-last_byte>750u) have=0;
    if(!have && b!=(NOTE_BODY>>8)) return 0;
    if(have==1 && b!=(NOTE_BODY&255)) { have=0; return 0; }
    if(have==2 && b!='T') { have=0; return 0; }
    packet[have++]=b;
    last_byte=now;
    if(have==1) return 0; // 0x08 is also part of a legacy identity request
    if(have<NOTE_PACKET) return 1;
    have=0;
    uint8_t *body=packet+2;
    if(memcmp(body+8,uid,12) || get_be(body+NOTE_BODY)!=image_crc(body,NOTE_BODY)) return -1;
    int ok=access_request(body);
    if(!ok) memset(body+20,0,NOTE_BODY-20);
    memcpy(body,ok==20?"TNFXRUN1":ok==19?"TNFXRDY1":ok==18?"TNFXOFF1":ok==17?"TNFXEND1":ok==16?"TNFXACK1":ok==15?"TNIOOBS1":ok==14?"TNIORAM1":ok==13?"TNRMLIN1":ok==12?"TNWBLIN1":ok==11?"TNATLIN1":ok==10?"TNTMLIN1":ok==9?"TNMAPOK1":ok==8?"TNALLIN1":ok==7?"TNOMLIN1":ok==6?"TNOCLIN1":ok==5?"TNOUTMAP":ok==4?"TNSCLIN1":ok==3?"TNCYLIN1":ok==2?"TNPOLI01":ok?"TNNOTE01":"TNERROR1",8);
    uint32_t crc=image_crc(body,NOTE_BODY);
    for(unsigned i=0;i<4;i++) body[NOTE_BODY+i]=(uint8_t)(crc>>(24-8*i));
    memcpy(out,packet,NOTE_PACKET);
    return 2;
}
