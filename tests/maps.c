#include "../config/maps.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
int main(void) {
    assert(core_check()==63);
    int32_t x[]={INT32_MIN,INT32_MAX}, y[]={1,1}, v[]={INT32_MAX,INT32_MIN},r=7;
    calibration_map m={x,y,v,2,1,2};
    assert(map_lookup(&m,0,0,&r) && r==-1);
    assert(map_lookup(&m,INT32_MAX,0,&r) && r==INT32_MIN);
    m.nx=m.count=1;
    assert(map_lookup(&m,-1,0,&r) && r==INT32_MAX);
    m.ny=m.count=2;
    assert(!map_lookup(&m,0,0,&r) && r==INT32_MAX);
    m.ny=MAP_SIDE+1;
    assert(!map_lookup(&m,0,0,&r));
    assert(!map_lookup(NULL,0,0,&r));
    int32_t a[]={-5,0,10},b[]={0,7,30},grid[9];
    for(int j=0;j<3;j++)for(int i=0;i<3;i++) grid[3*j+i]=2*a[i]-3*b[j];
    m=(calibration_map){a,b,grid,3,3,9};
    for(int i=-5;i<=10;i++)for(int j=0;j<=30;j++)
        assert(map_lookup(&m,i,j,&r) && r==2*i-3*j);
    puts("PASS: core, scalar, nonuniform axes, 496 grid samples, extreme values");
}
