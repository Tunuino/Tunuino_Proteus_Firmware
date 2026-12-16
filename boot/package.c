#include "package.h"
#include <string.h>

uint32_t image_crc(const uint8_t *p,size_t n) {
    uint32_t v=~0u;
    while(n--) {
        v^=*p++;
        for(unsigned j=0;j<8;j++) v=(v>>1)^((v&1)?0xedb88320u:0);
    }
    return ~v;
}

static uint32_t word(const uint8_t *p) {
    uint32_t n;
    memcpy(&n,p,4);
    return n;
}

// Fixed target and address. The host cannot select flash sectors.
int image_valid(const uint8_t *p,size_t available) {
    if(available<HEADER || memcmp(p,"TNF42707",8)) return 0;
    if(word(p+8)!=1 || word(p+12)!=APP) return 0;
    uint32_t n=word(p+16);
    if(n<428 || n>SLOT_SIZE-HEADER || (n&3) || n>available-HEADER) return 0;
    if(word(p+28)!=image_crc(p,28)) return 0;
    for(unsigned i=32;i<HEADER;i++) if(p[i]!=0xff) return 0;
    const uint8_t *body=p+HEADER;
    if(word(body)!=RAM_TOP) return 0;
    for(unsigned i=1;i<107;i++) {
        uint32_t pc=word(body+4*i);
        if(!pc && i!=1 && i!=15 && i!=83) continue;
        if(!(pc&1) || pc<APP+428 || pc>=APP+n) return 0;
    }
    return word(p+20)==image_crc(body,n);
}
