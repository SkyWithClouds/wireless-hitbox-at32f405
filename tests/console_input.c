#include "auth.h"
#include "console_input.h"
#include "xinput_report.h"
#include "buttons.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>
int main(void)
{
    for(unsigned i=0;i<23;i++){
        uint32_t key=1u<<i;
        assert(hitbox_report_buttons(key,false)==key);
        assert(hitbox_report_buttons(key,true)==(i<18?key:0));
    }
    assert(hitbox_report_buttons(15,false)==0);
    uint8_t r[64];
    arcade_report(r,0x19,65);
    assert(r[0]==1 && r[1]==128 && r[5]==0x11 && r[7]==4);
    for(unsigned i=0;i<4;i++){arcade_report(r,1u<<(14+i),0);assert(r[i+1]==255);}
    arcade_report(r,1u<<22,0);assert(r[6]==0x10);
    assert(auth_caps(arcade_descriptor,sizeof(arcade_descriptor))==15);
    struct auth_state s={0};
    uint8_t b[64]={0xf3};
    assert(auth_accept(&s,0xf3,true,b,8) && auth_complete(&s,0xf3,b));
    for(unsigned i=0;i<5;i++){
        b[0]=0xf0;b[1]=17;b[2]=i;
        assert(auth_accept(&s,0xf0,false,b,64) && auth_complete(&s,0xf0,b));
    }
    b[0]=0xf2;b[2]=16;
    assert(auth_accept(&s,0xf2,true,b,16) && auth_complete(&s,0xf2,b));
    assert(!auth_accept(&s,0xf1,true,b,64));
    b[2]=0;assert(auth_complete(&s,0xf2,b));
    for(unsigned i=0;i<19;i++){
        b[0]=0xf1;b[2]=i;
        assert(auth_accept(&s,0xf1,true,b,64) && auth_complete(&s,0xf1,b));
    }
    b[0]=0xf0;b[2]=0;assert(auth_complete(&s,0xf0,b));
    s=(struct auth_state){0}; /* disconnect/rebind */
    b[2]=1;assert(!auth_accept(&s,0xf0,false,b,64));
    assert(!auth_accept(&s,0xf1,true,b,64));
    arcade_report(r,0x20,0);assert(r[5]==0x28);
    uint8_t xusb[20];
    xusb_report(xusb, (1u<<18) | (1u<<14) | 0x11u);
    assert(xusb[0]==0 && xusb[1]==20 && xusb[2]==0x11 && xusb[3]==0x10);
    assert(xusb[6]==255 && xusb[7]==127);
    return 0;
}
