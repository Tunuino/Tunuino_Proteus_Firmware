#include "egt.h"

bool proteus_f4_native_egt(void) { return false; }

egt_reading egt_external(const egt_point *p,size_t n,uint16_t mv,bool sample_ok) {
    egt_reading result={.source=EGT_EXTERNAL_ANALOG};
    if(!sample_ok || !p || n<2 || mv<p[0].mv || mv>p[n-1].mv) return result;
    size_t hi=1;
    for(size_t i=1;i<n;i++) {
        if(p[i].mv<=p[i-1].mv) return result;
        if(p[i].mv<mv) hi=i+1;
    }
    const egt_point a=p[hi-1],b=p[hi];
    int64_t change=(int64_t)(b.deci_c-a.deci_c)*(mv-a.mv);
    result.deci_c=(int16_t)(a.deci_c+change/(b.mv-a.mv));
    result.valid=true;
    return result;
}

bool egt_highest(const egt_reading *s,size_t n,egt_source source,int16_t *value) {
    if(!s || !value || (source!=EGT_EXTERNAL_ANALOG && source!=EGT_ONBOARD)) return false;
    bool found=false;
    int16_t peak=0;
    for(size_t i=0;i<n;i++) {
        if(s[i].source!=source) continue;
        if(!s[i].valid) return false;
        if(!found || s[i].deci_c>peak) peak=s[i].deci_c;
        found=true;
    }
    if(found) *value=peak;
    return found;
}
