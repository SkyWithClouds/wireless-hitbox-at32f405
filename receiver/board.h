#pragma once
#include <stdbool.h>
#include <stdint.h>
bool board_console(void);
bool board_vbus(void);
void board_attach(volatile uint32_t *dctl);
uint32_t board_buttons(void);
void board_sof(void);
void device_open(void);
void device_close(void);
