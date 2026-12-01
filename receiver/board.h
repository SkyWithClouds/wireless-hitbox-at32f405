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
void device_poll(void);
int donor_string_request(void *setup,uint8_t **data,uint32_t *len);
bool board_enable_host_power(void);

void auth_cancel_ep0(void);
bool auth_defer_ep0(const void *setup,const uint8_t *data);
void auth_finish_ep0(const uint8_t *data,int length);
