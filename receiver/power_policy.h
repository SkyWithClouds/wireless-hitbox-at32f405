#pragma once
#include <stdbool.h>
static inline bool j1_can_attach(bool vbus, bool loss_latched)
{
    return vbus && !loss_latched;
}
static inline bool j2_can_power(bool vbus, bool loss_latched, bool console_mode)
{
    return j1_can_attach(vbus,loss_latched) && console_mode;
}
