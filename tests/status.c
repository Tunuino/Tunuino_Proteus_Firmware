#include "status.h"
#include "identity.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    indicators_t s={0};
    assert(!indicator_mask(&s,0,ENGINE_UNKNOWN));
    assert(!indicator_mask(&s,1,ENGINE_STOPPED));
    assert(!indicator_mask(&s,2,ENGINE_CRANKING));
    assert(indicator_mask(&s,3,ENGINE_RUNNING)==LED_RUNNING);
    assert(!indicator_mask(&s,4,ENGINE_STOPPED));
    s.comm=s.warning=true;
    s.last_query=s.last_bad_crc=UINT32_MAX-49;
    assert(indicator_mask(&s,49,ENGINE_CRANKING)==(LED_COMM|LED_WARNING));
    assert(indicator_mask(&s,50,ENGINE_RUNNING)==(LED_RUNNING|LED_WARNING));
    assert(indicator_mask(&s,949,ENGINE_UNKNOWN)==LED_WARNING);
    assert(!indicator_mask(&s,950,ENGINE_UNKNOWN));
    assert(!indicator_mask(&s,0,ENGINE_UNKNOWN));
    parser_t p={0};
    uint8_t uid[12]={0}, reply[RESPONSE_LEN];
    uint8_t query[]={0,8,'T','U','N','U','I','N','O','?',0x5d,0x9d,6,0x68};
    for(unsigned i=0;i<sizeof query;i++) {
        query[i]^=1;
        for(unsigned j=0;j<sizeof query;j++) {
            assert(!identity_feed(&p,query[j],uid,reply));
            assert(p.bad_crc==(j==REQUEST_LEN-1 && i>=REQUEST_LEN-4));
        }
        query[i]^=1;
    }
    for(unsigned j=0;j<sizeof query;j++) {
        assert(identity_feed(&p,query[j],uid,reply)==(j==REQUEST_LEN-1));
        assert(!p.bad_crc);
    }
    puts("PASS: engine state, LED timing, rollover, CRC warning and recovery");
}
