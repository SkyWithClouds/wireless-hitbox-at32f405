#include "board.h"
#include "donor.h"
#include <string.h>
#include "usbd_core.h"
#ifdef PCB41_XINPUT
#include "xinput.h"
static bool xusb(void){return !board_console();}
#else
static bool xusb(void){return false;}
#endif
#include "console_input.h"
#include "auth.h"
#include "at32f402_405.h"
#include "usbd_core.h"
#include "usbd_hid.h"

static const uint8_t report_desc[] = {
    0x05,1, 0x09,5, 0xa1,1, 0x05,9, 0x19,1, 0x29,23, 0x15,0,
    0x25,1, 0x75,1, 0x95,23, 0x81,2, 0x95,9, 0x81,3, 0xc0
};
/* Prototype VID/PID; replace with assigned production IDs before distribution. */
static const uint8_t dev[] = {18,1,0,2,0,0,0,64,0x09,0x12,0x41,0x48,0,1,0,0,0,1};
#define CONFIG_BODY(type) {9,type,34,0,1,1,0,0x80,250,9,4,0,0,1,3,0,0,0, \
    9,0x21,0x11,1,0,1,0x22,sizeof(report_desc),0,7,5,0x81,3,4,0,1}
static const uint8_t cfg[] = CONFIG_BODY(2), other[] = CONFIG_BODY(7);
static const uint8_t arcade_cfg[]={9,2,41,0,1,1,0,0x80,250,9,4,0,0,2,3,0,0,0,
    9,0x21,0x11,1,0,1,0x22,sizeof(arcade_descriptor),0,
    7,5,0x81,3,64,0,1,7,5,2,3,64,0,1};
static const uint8_t qual[] = {10,6,0,2,0,0,0,64,1,0};
static const uint8_t *device(uint8_t speed) {
#ifdef PCB41_XINPUT
    if(xusb())return xusb_dev;
#endif
    return dev;
}
static const uint8_t *config(uint8_t speed) { 
#ifdef PCB41_XINPUT
    if(xusb())return xusb_cfg;
#endif
    return board_console() ? arcade_cfg : cfg; }
static const uint8_t *quality(uint8_t speed) { return board_console() ? NULL : qual; }
static const uint8_t *other_speed(uint8_t speed) { 
#ifdef PCB41_XINPUT
    if(xusb())return xusb_other;
#endif
    return board_console() ? NULL : other; }
static const char *string(uint8_t speed,uint8_t index) { return index ? NULL : "\x09\x04"; }
static const struct usb_descriptor desc = {
    .device_descriptor_callback=device, .config_descriptor_callback=config,
    .device_quality_descriptor_callback=quality,.other_speed_descriptor_callback=other_speed,
    .string_descriptor_callback=string
};
static struct usbd_interface interface;
static uint8_t wire[64] __attribute__((aligned(4)));
static unsigned counter;
static uint8_t feedback[64] __attribute__((aligned(4)));
static bool configured, busy;
static void queue_report(void)
{
    if (!configured || busy || !board_vbus()) return;
    uint32_t bits=board_buttons();
    unsigned length=4;
#ifdef PCB41_XINPUT
    if(xusb()){xusb_report(wire,bits);length=20;}else
#endif
    if(board_console()){arcade_report(wire,bits,counter++);length=64;}
    else memcpy(wire,&bits,4);
    busy = true;
    if (usbd_ep_start_write(0,0x81,wire,length) < 0) busy=false;
}
static void complete(uint8_t bus,uint8_t ep,uint32_t bytes)
{
    busy=false;
    if(!board_console())queue_report();
}
static struct usbd_endpoint endpoint={.ep_addr=0x81,.ep_cb=complete};
static void event(uint8_t bus,uint8_t e)
{
    switch(e) {
    case USBD_EVENT_CONFIGURED:
        configured=true; busy=false;
        if(xusb() || board_console())usbd_ep_start_read(0,2,feedback,xusb()?32:64);
        queue_report();
        break;
    case USBD_EVENT_SOF: board_sof(); queue_report(); break;
    case USBD_EVENT_DISCONNECTED:
    case USBD_EVENT_RESET: configured=busy=false;auth_cancel_ep0();break;
    default: break;
    }
}
void usb_dc_low_level_init(uint8_t bus)
{
    crm_periph_clock_enable(CRM_OTGHS_PERIPH_CLOCK,TRUE);
    NVIC_SetPriority(OTGHS_IRQn,3);
    NVIC_EnableIRQ(OTGHS_IRQn);
}
void usb_dc_low_level_deinit(uint8_t bus)
{
    NVIC_DisableIRQ(OTGHS_IRQn);
    NVIC_ClearPendingIRQ(OTGHS_IRQn);
}
void OTGHS_IRQHandler(void){USBD_IRQHandler(0);}
static volatile unsigned epoch;
static volatile bool pending;
static uint8_t payload[64];
static unsigned feature;
static bool read_feature;
void auth_cancel_ep0(void){++epoch;pending=false;}
bool auth_defer_ep0(const void *raw,const uint8_t *data)
{
    const struct usb_setup_packet *q=raw;
    unsigned id=q->wValue&255;
    bool get=q->bmRequestType==0xa1 && q->bRequest==1;
    bool set=q->bmRequestType==0x21 && q->bRequest==9;
    if(!board_console() || (!get && !set) || q->wIndex || (q->wValue>>8)!=3 ||
       !auth_length(id) || q->wLength!=auth_length(id))return false;
    if(set)memcpy(payload,data,q->wLength);
    else memset(payload,0,q->wLength);
    feature=id;read_feature=get;pending=true;
    return true;
}
void device_poll(void)
{
    uint8_t local[64];
    NVIC_DisableIRQ(OTGHS_IRQn);
    bool work=pending;
    unsigned ticket=epoch,id=feature;
    bool get=read_feature;
    if(work)memcpy(local,payload,64);
    pending=false;
    NVIC_EnableIRQ(OTGHS_IRQn);
    if(!work)return;
    int length=donor_feature(id,get,local,auth_length(id));
    NVIC_DisableIRQ(OTGHS_IRQn);
    if(ticket==epoch && configured && board_vbus())auth_finish_ep0(local,length);
    NVIC_EnableIRQ(OTGHS_IRQn);
}
static void received(uint8_t bus,uint8_t ep,uint32_t n)
{
    usbd_ep_start_read(0,2,feedback,xusb()?32:64);
}
static struct usbd_endpoint out_ep={.ep_addr=2,.ep_cb=received};
static int arcade_class(uint8_t bus,struct usb_setup_packet *q,uint8_t **data,uint32_t *len)
{
    if(q->wIndex)return -1;
    if(q->bmRequestType==0xa1 && q->bRequest==1 && q->wValue==0x303){
        static const uint8_t definition[48]={3,0x21,0x27,4,1,7,[18]=0x0d,[19]=0x0d};
        *data=(uint8_t *)definition;*len=48;return 0;
    }
    if(q->bmRequestType==0xa1 && q->bRequest==1 && q->wValue==0x101){
        arcade_report(*data,board_buttons(),counter);*len=64;return 0;
    }
    if(q->bmRequestType==0x21 && (q->bRequest==10 || (q->bRequest==9 && q->wValue==0x205))){
        *len=0;return 0;
    }
    return -1;
}
int donor_string_request(void *setup,uint8_t **data,uint32_t *len)
{
    #ifdef PCB41_XINPUT
    struct usb_setup_packet *q=setup;
    if(xusb() && q->wValue==0x03ee){memcpy(*data,xusb_os,sizeof(xusb_os));*len=sizeof(xusb_os);return 0;}
#endif
    return -2;
}
void device_open(void)
{
    configured=busy=false;
    auth_cancel_ep0();
    usbd_desc_register(0,&desc);
    if(board_console()){
        interface=(struct usbd_interface){.hid_report_descriptor=arcade_descriptor,
            .hid_report_descriptor_len=sizeof(arcade_descriptor),.class_interface_handler=arcade_class};
        usbd_add_interface(0,&interface);
        usbd_add_endpoint(0,&out_ep);
    }
#ifdef PCB41_XINPUT
    else if(xusb()){
        interface=(struct usbd_interface){.vendor_handler=xusb_request};
        usbd_add_interface(0,&interface);
        usbd_add_endpoint(0,&out_ep);
    }
#endif
    else usbd_add_interface(0,usbd_hid_init_intf(0,&interface,report_desc,sizeof(report_desc)));
    usbd_add_endpoint(0,&endpoint);
    usbd_initialize(0,OTGHS_BASE,event);
}
void device_close(void)
{
    NVIC_DisableIRQ(OTGHS_IRQn);
    auth_cancel_ep0();
    usbd_deinitialize(0);
    configured=busy=false;
}
