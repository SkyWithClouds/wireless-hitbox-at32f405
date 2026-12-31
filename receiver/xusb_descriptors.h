#ifndef HITBOX_XUSB_DESCRIPTORS_H
#define HITBOX_XUSB_DESCRIPTORS_H

#include <stdint.h>

/* Prototype wireless XInput receiver: composite XUSB10 + vendor WebHID. */
#define XUSB_VID 0xCAFEU
#define XUSB_PID 0x5287U

/* Device descriptor: interface-defined composite device (class 0x00) so
 * Windows creates one PDO per interface.  Interface 0 binds XUSB10 through
 * the Microsoft OS compatibility descriptor; interface 1 binds standard HID
 * for WebHID. */
static const uint8_t xusb_dev[] = {
    18, 1, 0, 2, 0x00, 0x00, 0x00, 64,
    (uint8_t)(XUSB_VID & 0xffU), (uint8_t)(XUSB_VID >> 8),
    (uint8_t)(XUSB_PID & 0xffU), (uint8_t)(XUSB_PID >> 8),
    0, 1, 0, 0, 0, 1
};

/* Vendor-defined HID, Usage Page 0xFF00, Usage 0x01, 64-byte IN and OUT,
 * no report ID. */
static const uint8_t whid_report_desc[] = {
    0x06, 0x00, 0xFF,       /* Usage Page (Vendor Defined 0xFF00) */
    0x09, 0x01,             /* Usage (0x01) */
    0xA1, 0x01,             /* Collection (Application) */
    0x09, 0x02,             /*   Usage (0x02) */
    0x15, 0x00,             /*   Logical Minimum (0) */
    0x26, 0xFF, 0x00,       /*   Logical Maximum (255) */
    0x75, 0x08,             /*   Report Size (8) */
    0x95, 0x40,             /*   Report Count (64) */
    0x81, 0x02,             /*   Input (Data, Var, Abs) */
    0x09, 0x03,             /*   Usage (0x03) */
    0x91, 0x02,             /*   Output (Data, Var, Abs) */
    0xC0                    /* End Collection */
};
enum { WHID_REPORT_DESC_LEN = 25 };
_Static_assert(sizeof(whid_report_desc) == WHID_REPORT_DESC_LEN,
               "WebHID report descriptor length");

#define XUSB_CONFIG_TOTAL 81U
#define XUSB_CONFIGURATION(kind) { \
    9, kind, XUSB_CONFIG_TOTAL, 0, 2, 1, 0, 0x80, 250, \
    /* Interface 0: XUSB10, vendor specific 0xFF/0x5D/0x01 */ \
    9, 4, 0, 0, 2, 0xFF, 0x5D, 1, 0, \
    17, 0x21, 0, 1, 1, 0x25, 0x81, 20, 0, 0, 0, 0, 0x13, 2, 8, 0, 0, \
    7, 5, 0x81, 3, 32, 0, 1, \
    7, 5, 0x02, 3, 32, 0, 1, \
    /* Interface 1: HID vendor page 0xFF00 usage 0x01, 64-byte IN/OUT */ \
    9, 4, 1, 0, 2, 3, 0, 0, 0, \
    9, 0x21, 0x11, 0x01, 0x00, 0x01, 0x22, WHID_REPORT_DESC_LEN, 0, \
    7, 5, 0x83, 3, 64, 0, 1, \
    7, 5, 0x03, 3, 64, 0, 1 \
}

static const uint8_t xusb_cfg[] = XUSB_CONFIGURATION(2);
static const uint8_t xusb_other[] = XUSB_CONFIGURATION(7);
_Static_assert(sizeof(xusb_cfg) == XUSB_CONFIG_TOTAL, "XUSB configuration total");
_Static_assert(sizeof(xusb_other) == XUSB_CONFIG_TOTAL, "XUSB other speed total");
#undef XUSB_CONFIGURATION

/* Microsoft OS 1.0 string descriptor: "MSFT100", vendor code 0x20. */
static const uint8_t xusb_os[] = {
    18, 3, 'M', 0, 'S', 0, 'F', 0, 'T', 0, '1', 0, '0', 0, '0', 0,
    0x20, 0
};
_Static_assert(sizeof(xusb_os) == 18, "MS OS string descriptor");

/* One function: interface 0 is compatible with XUSB10. */
static const uint8_t xusb_compat[] = {
    40, 0, 0, 0, 0, 1, 4, 0, 1, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 'X', 'U', 'S', 'B', '1', '0',
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
_Static_assert(sizeof(xusb_compat) == 40, "MS OS compatibility descriptor");

static const uint8_t xusb_input_caps[] = {
    0, 20, 255, 0xF7, 255, 255, 255, 127, 255, 127, 255, 127, 255, 127,
    0, 0, 0, 0, 0, 0
};
_Static_assert(sizeof(xusb_input_caps) == 20, "XUSB input capabilities");
static const uint8_t xusb_rumble_caps[8] = { 0, 8 };
_Static_assert(sizeof(xusb_rumble_caps) == 8, "XUSB rumble capabilities");

#endif /* HITBOX_XUSB_DESCRIPTORS_H */
