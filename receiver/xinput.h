#pragma once
#include "usbd_core.h"
#include <string.h>
#include "xinput_report.h"
#include "xusb_descriptors.h"

static int xusb_request(uint8_t bus,struct usb_setup_packet *q,uint8_t **data,uint32_t *len)
{
    (void)bus;
    const uint8_t *reply;
    if(q->bmRequestType==0xc0 && q->bRequest==0x20 && q->wIndex==4){
        reply=xusb_compat;*len=sizeof xusb_compat;
    }else if(q->bmRequestType==0xc1 && q->bRequest==1 && q->wIndex==0 && q->wValue==0x0100){
        reply=xusb_input_caps;*len=sizeof xusb_input_caps;
    }else if(q->bmRequestType==0xc1 && q->bRequest==1 && q->wIndex==0 && q->wValue==0){
        reply=xusb_rumble_caps;*len=sizeof xusb_rumble_caps;
    }else return -1;
    memcpy(*data,reply,*len);
    return 0;
}
