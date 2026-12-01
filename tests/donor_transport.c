#include "donor.h"
#include "console_input.h"
#include "tusb.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>

static unsigned time_ms, aborts, submissions;
static enum { NORMAL, HANG, UNPLUG } behavior;
static tuh_xfer_t job, stale;
static uint8_t nonce, chunk, pages;
bool board_vbus(void){return true;}
uint32_t board_millis(void){return time_ms;}
bool tuh_hid_itf_get_info(uint8_t addr,uint8_t idx,tuh_itf_info_t *info)
{assert(addr==2 && idx==1);info->desc.bInterfaceNumber=3;return true;}
bool tuh_control_xfer(tuh_xfer_t *x)
{
    assert(x->daddr==2 && x->setup->wIndex==3);
    job=*x;submissions++;return true;
}
bool tuh_edpt_abort_xfer(uint8_t addr,uint8_t ep)
{assert(addr==2 && ep==0);aborts++;stale=job;return true;}
void tuh_task_ext(uint32_t timeout,bool isr)
{
    assert(!timeout && !isr);
    time_ms++;
    if(behavior==HANG)return;
    if(behavior==UNPLUG){stale=job;tuh_hid_umount_cb(2,1);return;}
    const tusb_control_request_t q=*job.setup;
    uint8_t id=q.wValue & 255;
    assert((q.wValue>>8)==3);
    uint8_t *b=job.buffer;
    if(id==0xf0){
        assert(q.bmRequestType==0x21 && q.bRequest==9 && b[0]==id && b[2]==pages++);
        nonce=b[1];
    }else{
        assert(q.bmRequestType==0xa1 && q.bRequest==1);
        memset(b,0,q.wLength);b[0]=id;b[1]=nonce;
        if(id==0xf1){b[2]=chunk++;memset(b+4,0x5a,56);}
        if(id==0xf3){pages=chunk=0;}
    }
    job.actual_len=q.wLength;job.result=XFER_RESULT_SUCCESS;
    job.complete_cb(&job);
}
static void mount(void)
{
    tuh_hid_mount_cb(2,1,arcade_descriptor,sizeof(arcade_descriptor));
}
int main(void)
{
    uint8_t b[64]={0}, input[64];
    mount();
    assert(donor_feature(0xf3,true,b,8)==8 && b[0]==0xf3);
    for(unsigned i=0;i<5;i++){
        b[0]=0xf0;b[1]=42;b[2]=i;
        assert(!donor_feature(0xf0,false,b,64));
    }
    assert(donor_feature(0xf2,true,b,16)==16);
    for(unsigned i=0;i<19;i++){
        assert(donor_feature(0xf1,true,b,64)==64 && b[2]==i && b[4]==0x5a);
    }
    behavior=HANG;
    assert(donor_feature(0xf3,true,b,8)<0 && aborts==1);
    stale.complete_cb(&stale); // late completion after abort
    behavior=UNPLUG;
    assert(donor_feature(0xf3,true,b,8)<0);
    unsigned n=submissions;
    assert(donor_feature(0xf3,true,b,8)<0 && n==submissions);
    arcade_report(input,0x10,2);assert(input[5]==0x18);
    mount();stale.complete_cb(&stale);behavior=NORMAL;
    assert(donor_feature(0xf1,true,b,64)<0);
    assert(donor_feature(0xf3,true,b,8)==8);
    tuh_hid_umount_cb(2,1);
    static const uint8_t minimal[]={6,0xf0,0xff,0x85,0xf0,0xb1,2,0x85,0xf1,0xb1,2,0x85,0xf2,0xb1,2};
    tuh_hid_mount_cb(2,1,minimal,sizeof(minimal));n=submissions;
    assert(donor_feature(0xf3,true,b,8)==8 && b[0]==0xf3 && n==submissions);
}
