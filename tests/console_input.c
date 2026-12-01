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
    uint8_t r[64]={1};
    console_input(r,64,0x10|9,0x054c,0x09cc,0);
    assert(r[5]==0x11);
    memset(r,0,sizeof r); r[0]=0x20;r[3]=14;
    console_input(r,18,0x10|4,0,0,1);
    assert(r[4]==0x10 && r[5]==4);
    memset(r,0x52,sizeof r);
    uint8_t original[64];memcpy(original,r,64);
    console_input(r,64,0x7fffff,0x054c,0x0ce6,0);
    assert(!memcmp(r,original,64));
    console_input(r,64,0x7fffff,0,0,1);
    assert(!memcmp(r,original,64));
    uint8_t xusb[20];
    xusb_report(xusb, (1u<<18) | (1u<<14) | 0x11u);
    assert(xusb[0]==0 && xusb[1]==20 && xusb[2]==0x11 && xusb[3]==0x10);
    assert(xusb[6]==255 && xusb[7]==127);
    return 0;
}
