#pragma once
#include <stdint.h>
typedef struct {uint8_t cylinder,ignition,bank,bit,cavity;} route_info;
enum {BANK_B='B',BANK_C='C',BANK_D='D',BANK_G='G'};
static const route_info routes[]={
#define ROUTE(c,t,b,p,j) {c,t,BANK_##b,p,j},
#include "proteus_pins.inc"
#undef ROUTE
};
_Static_assert(sizeof(routes)/sizeof(routes[0])==24,"Proteus channel count");
static inline unsigned route_slot(unsigned cylinder,unsigned kind){
    if(!cylinder || cylinder>12 || kind>3)return 24;
    unsigned k=(cylinder-1)*2+kind/2;
    return routes[k].cylinder==cylinder && routes[k].ignition==kind/2?k:24;
}
