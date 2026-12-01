#pragma once
#include <stdint.h>
#include <stdbool.h>
struct donor_profile {
    uint8_t device[18], config[192], report[1024];
    uint16_t report_len;
    uint8_t in_ep, out_ep, in_size, out_size, interface;
    bool gip;
};
extern struct donor_profile donor;
bool donor_start(void);
void donor_stop(void);
void donor_poll(void);
bool donor_ready(void);
void donor_configured(bool enabled);
int donor_control(const void *setup, uint8_t *data);
void donor_out(uint32_t len);
void donor_in_complete(void);
extern uint8_t donor_out_data[64];
bool upstream_send(uint8_t *data, unsigned len);
void upstream_read(void);
uint32_t board_millis(void);
