#include "../src/identity.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void packet(parser_t *p,const uint8_t *request,uint8_t *out) {
    uint8_t uid[12]={0};
    for(int i=0;i<14;i++) assert(identity_feed(p,request[i],uid,out)==(i==13));
}
int main(void) {
    const unsigned channels[]={10,11,12,13,0,1,2,3,4,5,6,14,15,8,9,7,14,15};
    input_scan scan={0};
    for(unsigned i=0;i<18;i++) {
        assert(!scan.complete && adc_channel(i)==channels[i]);
        input_push(&scan,i==7?4096:256+i,123,0x281);
    }
    assert(scan.complete && scan.latest.valid==0x7ff7f);
    unsigned pe[]={11,12,14,13,15,7,8};
    for(unsigned i=0;i<7;i++) assert(input_levels(0,1u<<pe[i])==(2u<<i));
    assert(input_levels(1u<<6,0)==1 && input_levels(1u<<15,0)==256 && input_levels(1u<<14,0)==512);
    assert(input_levels(0x3fbf,0x067f)==0);
    parser_t p={.inputs=&scan.latest,.uptime_ms=130};
    uint8_t out[38];
    const uint8_t commands[][14]={{0,8,84,78,73,78,80,85,84,48,54,154,218,248},{0,8,84,78,73,78,80,85,84,49,65,157,234,110},{0,8,84,78,73,78,80,85,84,50,216,148,187,212}};
    packet(&p,commands[0],out);
    assert(out[13]==123 && out[18]==1 && out[19]==0 && out[32]==255 && out[33]==255);
    memset(&scan.latest,0,sizeof scan.latest);
    packet(&p,commands[1],out);
    assert(out[13]==123 && out[18]==1 && out[19]==8);
    packet(&p,commands[2],out);
    assert(out[19]==16 && out[21]==17 && out[24]==2 && out[25]==129);
    p.uptime_ms=624;
    packet(&p,commands[2],out);
    assert(!out[16] && !out[17] && out[18]==255 && !out[25]);
    puts("PASS: Proteus 0.7 ADC mapping, GPIO, USB snapshot consistency, stale data");
}
