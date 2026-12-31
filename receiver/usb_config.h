#pragma once
#define CONFIG_USBDEV_REQUEST_BUFFER_LEN 1024
#define CONFIG_USBDEV_MAX_INTERFACE 2
#include "cherryusb_config_template.h"
#undef CONFIG_USB_PRINTF
#define CONFIG_USB_PRINTF(...) ((void)0)
#define CONFIG_USBDEV_SOF_ENABLE
#ifndef CONFIG_USB_HS
#define CONFIG_USB_HS
#endif
