#include "../config/egt.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    // Synthetic test data only. No amplifier defaults.
    egt_point p[]={{100,-200},{200,100},{400,900}};
    assert(!proteus_f4_native_egt());
    assert(!egt_external(NULL,0,200,true).valid);
    assert(!egt_external(p,3,200,false).valid);
    assert(!egt_external(p,3,99,true).valid);
    assert(!egt_external(p,3,401,true).valid);
    assert(egt_external(p,3,100,true).deci_c==-200);
    assert(egt_external(p,3,400,true).deci_c==900);
    egt_reading s[]={egt_external(p,3,300,true),egt_external(p,3,150,true),
        {EGT_ONBOARD,true,110},{EGT_ONBOARD,true,250}};
    int16_t peak;
    assert(!egt_highest(s,2,EGT_ONBOARD,&peak));
    assert(egt_highest(s,4,EGT_EXTERNAL_ANALOG,&peak) && peak==500);
    assert(egt_highest(s,4,EGT_ONBOARD,&peak) && peak==250);
    s[0].valid=false;
    assert(!egt_highest(s,4,EGT_EXTERNAL_ANALOG,&peak));
    p[2].mv=200;
    assert(!egt_external(p,3,150,true).valid);
    puts("PASS: Proteus native EGT unavailable, analog calibration, invalid inputs, peak and source isolation");
}