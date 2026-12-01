#pragma once
#include <stdint.h>
#include <stddef.h>
static inline uint8_t hat_value(unsigned directions)
{
    static const uint8_t hat[16]={8,0,4,8,6,7,5,8,2,1,3,8,8,8,8,8};
    return hat[directions & 15];
}
/* Modify only known input payloads. Authentication and metadata remain opaque. */
static inline void console_input(uint8_t *r,size_t n,uint32_t b,uint16_t vid,uint16_t pid,int gip)
{
    if (gip && n>=18 && r[0]==0x20 && r[1]==0 && r[3]>=14 && (size_t)r[3]+4==n) {
        r[4]=(r[4]&3) | (b&0xf0) | ((b>>16)&12);
        r[5]=(b&15) | ((b>>4)&0x30) | ((b>>6)&0xc0);
        r[6]=(b&(1u<<10))?255:0; r[7]=r[6]?3:0;
        r[8]=(b&(1u<<11))?255:0; r[9]=r[8]?3:0;
        return;
    }
    if (vid!=0x054c || n!=64 || r[0]!=1) return;
    unsigned offset;
    if (pid==0x05c4 || pid==0x09cc) offset=5;
    else if (pid==0x0ce6 || pid==0x0df2) offset=8;
    else return;
    r[offset]=(b&0xf0)|hat_value(b);
    r[offset+1]=((b>>8)&15) | ((b>>15)&0x10) | ((b>>13)&0x20) | ((b>>6)&0xc0);
    r[offset+2]=(r[offset+2]&~3u)|((b>>20)&3);
    unsigned trigger=(offset==5)?8:5;
    r[trigger]=(b&(1u<<10))?255:0;
    r[trigger+1]=(b&(1u<<11))?255:0;
}
