#include "../config/warnings.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    warning_limits w={{6500,1800,1000,100,900,950,1800}};
    uint8_t file[36]="TNWN0001";
    memcpy(file+8,w.value,sizeof w.value);
    assert(warnings_decode(&w,file,36) && !warnings_decode(&w,file,35));
    file[0]=0; assert(!warnings_decode(&w,file,36));
    egt_reading sensors[]={{EGT_EXTERNAL_ANALOG,true,9500},{EGT_EXTERNAL_ANALOG,true,9510}};
    warning_sample s={.valid=127,.rpm=6500,.map=1800,.clt=1000,.lambda=940,.target=840,
        .target_valid=true,.duty=900,.voltage=1800,.external=sensors,.count=2};
    warning_result r;
    #define EXPECT(m) do { assert(warnings_evaluate(&w,&s,&r)); assert(r.flags==(m) && r.lamp_requested==((m)!=0)); } while(0)
    EXPECT(0);
    s.lambda++; s.rpm=1200; EXPECT(0);
    s.rpm++; s.map=900; EXPECT(0);
    s.map++; EXPECT(8);
    s.target_valid=false; EXPECT(0);
    s.running=true; EXPECT(32);
    sensors[1].valid=false; EXPECT(0);
    sensors[1].valid=true; s.target_valid=true;
    s.rpm=6501; s.map=1801; s.clt++; s.duty++; s.voltage++; EXPECT(127);
    s.valid=0; s.count=0; EXPECT(0);
    s.valid=8; EXPECT(0);
    s.valid=64; EXPECT(64);
    puts("PASS: warning levels, lambda target and load, running EGT, validity, lamp request");
}