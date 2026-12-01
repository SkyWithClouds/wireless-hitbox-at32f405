#pragma once
#include <stdint.h>
#include <string.h>
static inline void xusb_report(uint8_t out[20],uint32_t bits)
{
    memset(out,0,20);
    out[1]=20;
    out[2]=(bits&15) | ((bits>>14)&0x30) | ((bits>>6)&0xc0);
    out[3]=(bits&0xf0) | ((bits>>8)&3) | ((bits>>18)&4);
    out[4]=(bits&(1u<<10))?255:0;
    out[5]=(bits&(1u<<11))?255:0;
    for(unsigned i=0;i<4;++i){
        if(bits&(1u<<(14+i))){out[6+2*i]=255;out[7+2*i]=127;}
    }
}
