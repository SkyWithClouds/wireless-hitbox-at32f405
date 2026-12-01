#pragma once
#include "usbd_core.h"
#include <string.h>
#include "xinput_report.h"
static const uint8_t xusb_dev[]={18,1,0,2,0xff,0xff,0xff,64,9,0x12,0x42,0x48,0,1,0,0,0,1};
#define XUSB_CONFIGURATION(kind) {9,kind,49,0,1,1,0,0x80,250, \
    9,4,0,0,2,0xff,0x5d,1,0, 17,0x21,0,1,1,0x25,0x81,20,0,0,0,0,0x13,2,8,0,0, \
    7,5,0x81,3,32,0,1,7,5,2,3,32,0,1}
static const uint8_t xusb_cfg[]=XUSB_CONFIGURATION(2),xusb_other[]=XUSB_CONFIGURATION(7);
_Static_assert(sizeof(xusb_cfg)==49,"XUSB configuration total");
static const uint8_t xusb_os[]={18,3,'M',0,'S',0,'F',0,'T',0,'1',0,'0',0,'0',0,0x20,0};
static int xusb_request(uint8_t bus,struct usb_setup_packet *q,uint8_t **data,uint32_t *len)
{
    static const uint8_t compat[40]={40,0,0,0,0,1,4,0,1,0,0,0,0,0,0,0,
        0,1,'X','U','S','B','1','0'};
    static const uint8_t input_caps[20]={0,20,255,0xf7,255,255,255,127,255,127,255,127,255,127};
    static const uint8_t rumble_caps[8]={0,8};
    const uint8_t *reply;
    if(q->bmRequestType==0xc0 && q->bRequest==0x20 && q->wIndex==4){
        reply=compat;*len=sizeof compat;
    }else if(q->bmRequestType==0xc1 && q->bRequest==1 && q->wIndex==0 && q->wValue==0x0100){
        reply=input_caps;*len=sizeof input_caps;
    }else if(q->bmRequestType==0xc1 && q->bRequest==1 && q->wIndex==0 && q->wValue==0){
        reply=rumble_caps;*len=sizeof rumble_caps;
    }else return -1;
    memcpy(*data,reply,*len);
    return 0;
}
