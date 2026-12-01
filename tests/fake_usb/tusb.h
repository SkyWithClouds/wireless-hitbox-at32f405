#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {struct {uint8_t bInterfaceNumber;} desc;} tuh_itf_info_t;
typedef struct {uint8_t bmRequestType,bRequest;uint16_t wValue,wIndex,wLength;} tusb_control_request_t;
typedef struct tuh_xfer_t {
    uint8_t daddr,result;unsigned actual_len;uintptr_t user_data;
    const tusb_control_request_t *setup;uint8_t *buffer;
    void (*complete_cb)(struct tuh_xfer_t *);
} tuh_xfer_t;
enum {XFER_RESULT_SUCCESS};
bool tuh_hid_itf_get_info(uint8_t,uint8_t,tuh_itf_info_t *);
bool tuh_control_xfer(tuh_xfer_t *);
void tuh_task_ext(uint32_t,bool);
bool tuh_edpt_abort_xfer(uint8_t,uint8_t);
void tuh_hid_mount_cb(uint8_t,uint8_t,const uint8_t *,uint16_t);
void tuh_hid_umount_cb(uint8_t,uint8_t);
