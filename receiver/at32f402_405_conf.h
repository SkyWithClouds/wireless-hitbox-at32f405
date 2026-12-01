#pragma once
#define CRM_MODULE_ENABLED
#define EXINT_MODULE_ENABLED
#define FLASH_MODULE_ENABLED
#define GPIO_MODULE_ENABLED
#define PWC_MODULE_ENABLED
#define SCFG_MODULE_ENABLED
#define SPI_MODULE_ENABLED
#include "at32f402_405_crm.h"
#include "at32f402_405_exint.h"
#include "at32f402_405_flash.h"
#include "at32f402_405_gpio.h"
#include "at32f402_405_pwc.h"
#include "at32f402_405_scfg.h"
#include "at32f402_405_spi.h"
#define HEXT_STARTUP_TIMEOUT 0x3000u
#define HICK_VALUE 8000000u
#define LEXT_VALUE 32768u
