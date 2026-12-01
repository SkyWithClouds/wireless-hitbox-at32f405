#pragma once
#include <stdbool.h>
#include <stdint.h>
bool donor_start(void);
void donor_stop(void);
void donor_poll(void);
int donor_feature(unsigned id,bool get,uint8_t *buf,unsigned n);
uint32_t board_millis(void);
void donor_clear_session(void);
