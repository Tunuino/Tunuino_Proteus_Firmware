/* Copyright (c) 2026 Tunuino. */
#include "tunuino/vvt2.h"
#include "tunuino/engine_control.h"
#include "tunuino/cam2_input.h"
bool tunuino_vvt2_decode(const uint8_t p[256],tunuino_vvt_config *c){
    if(!p||!c)return false;
    for(unsigned i=1;i<64;++i)if(p[i])return false;
    return tunuino_vvt_decode(p,c);
}
bool tunuino_vvt2_allowed(const uint8_t p[256],const uint8_t h[256],
    const uint8_t a[256],const uint8_t first[256]){
    tunuino_vvt_config c,other;
    if(!p||!h||!a||!first||!tunuino_vvt2_decode(p,&c)||!tunuino_vvt_decode(first,&other))return false;
    if(!c.enabled)return true;
    tunuino_engine_profile profile;
    if(!tunuino_engine_profile_decode(h+128,h[3],h[4],&profile)
        ||!h[2]||!h[8]||!tunuino_cam2_validate(h+57)||h[57]!=1||h[58]!=1
        ||c.rpm_min>tunuino_vss_u16(h+96))return false;
    if(c.source[0]!=h[3]||c.source[1]!=h[4]||
        c.source[5]!=(h[5]==1?h[9]:0)||c.source[6]!=h[60])return false;
    if(!tunuino_vvt_window(&c,h[3],h[4],c.source[2],c.source[3],c.source[4]))return false;
    for(unsigned i=0;i<profile.cylinders;++i)if(profile.cylinder[i].injector+1u==c.channel)return false;
    if(profile.pump==c.channel||profile.fan==c.channel||profile.relay==c.channel
        ||(a[1]&&a[2]==c.channel)||(a[3]&&a[4]==c.channel)
        ||(first[1]&&first[2]==c.channel)||(other.enabled&&other.channel==c.channel))return false;
    if(c.oil_required&&(h[38]!=1||!h[48]))return false;
    return true;
}
