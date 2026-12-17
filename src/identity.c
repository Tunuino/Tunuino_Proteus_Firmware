#include "identity.h"
#include <string.h>

static uint32_t crc32(const uint8_t *data,size_t len) {
    uint32_t crc=0xffffffffu;
    while(len--) {
        crc ^= *data++;
        for(unsigned i=0;i<8;i++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}

// Read-only identity and firmware metadata queries.
int identity_feed(parser_t *s,uint8_t byte,const uint8_t uid[12],uint8_t out[RESPONSE_LEN]) {
    const uint8_t query[REQUEST_LEN]={0,8,'T','U','N','U','I','N','O','?',0x5d,0x9d,6,0x68};
    const uint8_t info[REQUEST_LEN]={0,8,'T','N','I','N','F','O','0','1',0x24,0xcf,0x6a,0x28};
    s->bad_crc=0;
    s->bytes[s->used++]=byte;
    if(s->used<REQUEST_LEN) return 0;
    int details=!memcmp(s->bytes,info,REQUEST_LEN);
    if(!details && memcmp(s->bytes,query,REQUEST_LEN)) {
        s->bad_crc=!memcmp(s->bytes,query,REQUEST_LEN-4) || !memcmp(s->bytes,info,REQUEST_LEN-4);
        memmove(s->bytes,s->bytes+1,REQUEST_LEN-1);
        s->used=REQUEST_LEN-1;
        return 0;
    }
    s->used=0;
    memset(out,0,RESPONSE_LEN);
    out[1]=32;
    uint8_t *body=out+2;
    memcpy(body+1,"TUNUINO",7);
    body[8]=1; // protocol
    body[9]=1; // Proteus
    body[10]=1; // F427
    body[12]=7; // PCB 0.7
    body[14]=1; body[15]=5; // firmware 0.1.5
    memcpy(body+16,"TN01",4); // advertises optional query
    if(details) {
        memcpy(body,"TNINFO01",8);
        for(unsigned i=0;i<4;i++) body[8+i]=(uint8_t)(s->app_crc>>(24-8*i));
        body[12]=s->boot_version; // zero if unrecognised
        body[13]=0; // no key provisioning in this build
        body[14]=15; // USB identity, USB boot request , Tune notes and page lock
        memset(body+15,0,5);
    }
    memcpy(body+20,uid,12);
    uint32_t crc=crc32(body,32);
    for(unsigned i=0;i<4;i++) out[34+i]=(uint8_t)(crc>>(24-8*i));
    return 1;
}
