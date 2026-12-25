#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
// OC and OM occupy 104 bytes after TDC. Leave the final journal sentinel clear.
enum { ALT_OFFSET=116, ALT_SIZE=1915 };
static unsigned alt16(const uint8_t *p){return p[0]+256u*p[1];}
static bool alt_map(const uint8_t **cursor,const uint8_t *end,unsigned low,unsigned high){
    const uint8_t *p=*cursor;
    if(end-p<4 || p[3]>1)return false;
    unsigned cells=1,plane=1;
    const uint8_t *dims=p;
    p+=4;
    for(unsigned a=0;a<3;a++){
        unsigned n=dims[a];
        if(!n || n>64 || p==end)return false;
        cells*=n;
        if(a==1)plane=cells;
        unsigned len=*p++;
        if((unsigned)(end-p)<len+8*n)return false;
        for(unsigned j=0;j<len;j++)if(!p[j])return false;
        p+=len;
        int64_t previous=0;
        for(unsigned j=0;j<n;j++,p+=8){
            uint64_t bits=0;
            for(unsigned k=0;k<8;k++)bits|=(uint64_t)p[k]<<(8*k);
            int64_t v=(int64_t)bits;
            if(v < -1000000000000LL || v>1000000000000LL || (j && v<=previous))return false;
            previous=v;
        }
    }
    unsigned locks=(plane+7)/8;
    if((unsigned)(end-p)<locks+2*cells)return false;
    p+=locks;
    for(unsigned i=0;i<cells;i++,p+=2){
        unsigned value=alt16(p);
        if(value<low || value>high)return false;
    }
    *cursor=p;
    return true;
}
static bool alt_valid(const uint8_t *p){
    const uint8_t *end=p+ALT_SIZE;
    if(p[0]!='A'||p[1]!='L'||p[2]!='0'||p[3]!='1'||p[4]>15||!alt16(p+7))return false;
    unsigned min=alt16(p+13),max=alt16(p+15);
    if(min>1000 || max>1000 || (!(p[4]&8) && min>max))return false;
    const uint8_t *q=p+17;
    if(!alt_map(&q,end,0,65535)||!alt_map(&q,end,(p[4]&8)?min:0,1000))return false;
    while(q<end)if(*q++)return false;
    return true;
}
