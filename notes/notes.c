#include "notes.h"
#include "package.h"
#include <string.h>

#define MAGIC 0x314e4e54u
#define VALID 0x54ab1234u

static int blank(const note_t *p) {
    const uint8_t *b=(const uint8_t*)p;
    for(size_t i=0;i<sizeof *p;i++) if(b[i]!=255) return 0;
    return 1;
}
static int valid(const note_t *p) {
    return p->magic==MAGIC && p->valid==VALID && p->seq && !p->text[TEXT_SIZE-1]
        && p->crc==image_crc((const uint8_t*)p,offsetof(note_t,crc));
}

static int notes(uint8_t *body,int write) {
    unsigned next[2]={0}, active=0;
    const note_t *last=NULL;
    for(unsigned bank=0;bank<2;bank++) {
        const note_t *base=note_bank(bank);
        for(unsigned i=0;i<COUNT;i++) {
            const note_t *p=base+i;
            if(blank(p)) continue;
            // Only our own journal can be recycled. Never erase unknown data.
            if(p->magic!=MAGIC || (p->valid!=UINT32_MAX && !valid(p))) return 0;
            next[bank]=i+1;
            if(valid(p) && (!last || p->seq>last->seq)) { last=p; active=bank; }
        }
    }
    uint32_t seq=last?last->seq:0;
    uint8_t *text=body+24;
    if(write) {
        uint32_t expected;
        memcpy(&expected,body+20,4);
        if(expected!=seq || text[TEXT_SIZE-1]) return 0;
        if(!last || memcmp(last->text,text,TEXT_SIZE)) {
            if(seq==UINT32_MAX) return 0;
            if(next[active]==COUNT) active^=1;
            int erase=next[active]==COUNT;
            unsigned slot=erase?0:next[active];
            note_t n={.magic=MAGIC,.seq=seq+1,.valid=VALID};
            memcpy(n.text,text,TEXT_SIZE);
            n.crc=image_crc((const uint8_t*)&n,offsetof(note_t,crc));
            if(!note_program(active,slot,&n,erase)) return 0;
            last=note_bank(active)+slot;
            if(!valid(last) || memcmp(last,&n,sizeof n)) return 0;
            seq=last->seq;
        }
    }
    memcpy(body+20,&seq,4);
    if(last) memcpy(text,last->text,TEXT_SIZE);
    else memset(text,0,TEXT_SIZE);
    return 1;
}

static uint8_t packet[NOTE_PACKET];
static unsigned have;
static uint32_t last_byte;
void note_reset(void) { have=0; }
static uint32_t get_be(const uint8_t *p) {
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
}
// 0: pass to legacy parser, 1: consuming, 2: complete, -1: invalid.
int note_feed(uint8_t b,uint32_t now,const uint8_t *uid,uint8_t *out) {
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
    int write=!memcmp(body,"TNWRITE1",8);
    if((!write && memcmp(body,"TNREAD01",8)) || memcmp(body+8,uid,12)
        || get_be(body+NOTE_BODY)!=image_crc(body,NOTE_BODY)) return -1;
    int ok=notes(body,write);
    if(!ok) memset(body+20,0,NOTE_BODY-20);
    memcpy(body,ok?"TNNOTE01":"TNERROR1",8);
    uint32_t crc=image_crc(body,NOTE_BODY);
    for(unsigned i=0;i<4;i++) body[NOTE_BODY+i]=(uint8_t)(crc>>(24-8*i));
    memcpy(out,packet,NOTE_PACKET);
    return 2;
}
