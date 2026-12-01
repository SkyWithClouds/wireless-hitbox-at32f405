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
static bool proxy;
static volatile bool irq_pending;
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
static const uint8_t qual[] = {10,6,0,2,0,0,0,64,1,0};
static const uint8_t *device(uint8_t speed) {
#ifdef PCB41_XINPUT
    if(xusb())return xusb_dev;
#endif
    return proxy ? donor.device : dev;
}
static const uint8_t *config(uint8_t speed) { 
#ifdef PCB41_XINPUT
    if(xusb())return xusb_cfg;
#endif
    return proxy ? donor.config : cfg; }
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
static uint8_t wire[20] __attribute__((aligned(4)));
static uint8_t upstream_packet[64] __attribute__((aligned(4)));
static uint8_t feedback[32] __attribute__((aligned(4)));
static bool configured, busy;
static void queue_report(void)
{
    if (proxy || !configured || busy || !board_vbus()) return;
    uint32_t bits=board_buttons();
    unsigned length=4;
#ifdef PCB41_XINPUT
    if(xusb()){xusb_report(wire,bits);length=20;}else
#endif
    memcpy(wire,&bits,4);
    busy = true;
    if (usbd_ep_start_write(0,0x81,wire,length) < 0) busy=false;
}
static void complete(uint8_t bus,uint8_t ep,uint32_t bytes)
{
    busy=false;
    if(!proxy)queue_report();
}
static struct usbd_endpoint endpoint={.ep_addr=0x81,.ep_cb=complete};
static void event(uint8_t bus,uint8_t e)
{
    switch(e) {
    case USBD_EVENT_CONFIGURED:
        configured=true; busy=false;
        if(proxy)donor_configured(true);
        else {
            if(xusb())usbd_ep_start_read(0,2,feedback,32);
            queue_report();
        }
        break;
    case USBD_EVENT_SOF: board_sof(); queue_report(); break;
    case USBD_EVENT_DISCONNECTED:
    case USBD_EVENT_RESET: configured=busy=false;if(proxy)donor_configured(false);break;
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
void OTGHS_IRQHandler(void)
{
    if(!board_console()){USBD_IRQHandler(0);return;}
    NVIC_DisableIRQ(OTGHS_IRQn);
    irq_pending=true;
}
void device_poll(void)
{
    if(irq_pending && board_vbus()){
        irq_pending=false;
        USBD_IRQHandler(0);
        NVIC_EnableIRQ(OTGHS_IRQn);
    }
}
bool upstream_send(uint8_t *data,unsigned len)
{
    if(!configured || !proxy || busy || !board_vbus() || len>sizeof(upstream_packet))return false;
    busy=true;
    memcpy(upstream_packet,data,len);
    if(usbd_ep_start_write(0,0x81,upstream_packet,len)<0){busy=false;return false;}
    return true;
}
void upstream_read(void)
{
    if(proxy && configured)usbd_ep_start_read(0,2,donor_out_data,donor.out_size);
}
static void received(uint8_t bus,uint8_t ep,uint32_t n){
    if(xusb()){usbd_ep_start_read(0,2,feedback,32);return;}
    donor_out(n);
}
static struct usbd_endpoint out_ep={.ep_addr=2,.ep_cb=received};
static int forward(uint8_t bus,struct usb_setup_packet *setup,uint8_t **data,uint32_t *len)
{
    if(!proxy || !donor_ready() || setup->wLength>CONFIG_USBDEV_REQUEST_BUFFER_LEN)return -1;
    int n=donor_control(setup,*data);
    if(n<0)return -1;
    *len=(unsigned)n;
    return 0;
}
int donor_string_request(void *setup,uint8_t **data,uint32_t *len)
{
    #ifdef PCB41_XINPUT
    struct usb_setup_packet *q=setup;
    if(xusb() && q->wValue==0x03ee){memcpy(*data,xusb_os,sizeof(xusb_os));*len=sizeof(xusb_os);return 0;}
#endif
    if(!proxy)return -2;
    return forward(0,setup,data,len);
}
void device_open(void)
{
    configured=busy=irq_pending=false;
    proxy=board_console() && donor_ready();
    usbd_desc_register(0,&desc);
    if(proxy){
        interface=(struct usbd_interface){.hid_report_descriptor=donor.report,
            .hid_report_descriptor_len=donor.report_len,.class_interface_handler=forward,
            .class_endpoint_handler=forward,.vendor_handler=forward};
        usbd_add_interface(0,&interface);
        if(donor.out_ep)usbd_add_endpoint(0,&out_ep);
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
    irq_pending=false;
    if(proxy)donor_configured(false);
    usbd_deinitialize(0);
    configured=busy=false;
}
