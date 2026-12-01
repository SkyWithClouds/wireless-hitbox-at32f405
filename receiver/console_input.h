#pragma once
#include <stdint.h>
#include <string.h>

static inline void arcade_report(uint8_t r[64], uint32_t b, unsigned counter)
{
    static const uint8_t hat[16]={8,0,4,8,6,7,5,8,2,1,3,8,8,8,8,8};
    memset(r,0,64);
    r[0]=1;
    for(unsigned i=0;i<4;i++)r[1+i]=(b & (1u<<(14+i))) ? 255 : 128;
    r[5]=(b&0xf0)|hat[b&15];
    r[6]=((b>>8)&15)|((b>>15)&0x10)|((b>>13)&0x20)|((b>>6)&0xc0);
    if(b & (1u<<22))r[6]|=0x10;  // Capture uses the PS Share button.
    r[7]=((counter&63)<<2)|((b>>20)&3);
    r[8]=(b&(1u<<10))?255:0;
    r[9]=(b&(1u<<11))?255:0;
    r[30]=0x1b;
    r[35]=r[39]=0x80;
}
#define FEATURE(id,count) 0x85,id,0x09,id,0x95,count,0xb1,2
static const uint8_t arcade_descriptor[]={
    5,1,9,5,0xa1,1,0x85,1,0x15,0,0x26,255,0,0x75,8,
    9,0x30,9,0x31,9,0x32,9,0x35,0x95,4,0x81,2,
    9,0x39,0x25,7,0x75,4,0x95,1,0x81,0x42,
    5,9,0x19,1,0x29,14,0x25,1,0x75,1,0x95,14,0x81,2,
    0x75,6,0x95,1,0x81,3,5,1,9,0x33,9,0x34,0x26,255,0,0x75,8,0x95,2,0x81,2,
    6,0x80,0xff,9,1,0x95,54,0x81,2,
    FEATURE(3,47),0x85,5,9,5,0x95,31,0x91,2,
    6,0xf0,0xff,FEATURE(0xf0,63),FEATURE(0xf1,63),FEATURE(0xf2,15),FEATURE(0xf3,7),0xc0
};
#undef FEATURE
