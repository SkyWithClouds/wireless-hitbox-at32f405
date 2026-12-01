#include "board.h"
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
static const uint8_t *device(uint8_t speed) { return dev; }
static const uint8_t *config(uint8_t speed) { return cfg; }
static const uint8_t *quality(uint8_t speed) { return board_console() ? NULL : qual; }
static const uint8_t *other_speed(uint8_t speed) { return board_console() ? NULL : other; }
static const char *string(uint8_t speed,uint8_t index) { return index ? NULL : "\x09\x04"; }
static const struct usb_descriptor desc = {
    .device_descriptor_callback=device, .config_descriptor_callback=config,
    .device_quality_descriptor_callback=quality,.other_speed_descriptor_callback=other_speed,
    .string_descriptor_callback=string
};
static struct usbd_interface interface;
static uint32_t wire;
static bool configured, busy;
static void queue_report(void)
{
    if (!configured || busy || !board_vbus()) return;
    wire = board_buttons();
    busy = true;
    if (usbd_ep_start_write(0,0x81,(uint8_t *)&wire,sizeof(wire)) < 0) busy=false;
}
static void complete(uint8_t bus,uint8_t ep,uint32_t bytes)
{
    busy=false;
    queue_report();
}
static struct usbd_endpoint endpoint={.ep_addr=0x81,.ep_cb=complete};
static void event(uint8_t bus,uint8_t e)
{
    switch(e) {
    case USBD_EVENT_CONFIGURED: configured=true; busy=false; queue_report(); break;
    case USBD_EVENT_SOF: board_sof(); queue_report(); break;
    case USBD_EVENT_DISCONNECTED:
    case USBD_EVENT_RESET: configured=busy=false; break;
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
void OTGHS_IRQHandler(void) { USBD_IRQHandler(0); }
void device_open(void)
{
    configured=busy=false;
    usbd_desc_register(0,&desc);
    usbd_add_interface(0,usbd_hid_init_intf(0,&interface,report_desc,sizeof(report_desc)));
    usbd_add_endpoint(0,&endpoint);
    usbd_initialize(0,OTGHS_BASE,event);
}
void device_close(void)
{
    usbd_deinitialize(0);
    configured=busy=false;
}
