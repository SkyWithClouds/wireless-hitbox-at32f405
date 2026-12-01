#include "board.h"
#include "donor.h"
#include "at32f402_405.h"
#include "tusb.h"

static bool running;
uint32_t tusb_time_millis_api(void){return board_millis();}
void OTGFS1_IRQHandler(void){if(running)hcd_int_handler(0,true);}
bool donor_start(void)
{
    if(!board_console() || !board_vbus()) return false;
    donor_clear_session();
    crm_pllu_output_set(TRUE);
    uint32_t start=board_millis();
    while(!crm_flag_get(CRM_PLLU_STABLE_FLAG))
        if(!board_vbus() || board_millis()-start>10) return false;
    crm_usb_clock_source_select(CRM_USB_CLOCK_SOURCE_PLLU);
    crm_periph_clock_enable(CRM_OTGFS1_PERIPH_CLOCK,TRUE);
    crm_periph_reset(CRM_OTGFS1_PERIPH_RESET,TRUE);
    crm_periph_reset(CRM_OTGFS1_PERIPH_RESET,FALSE);
    NVIC_SetPriority(OTGFS1_IRQn,2);
    const tusb_rhport_init_t init={.role=TUSB_ROLE_HOST,.speed=TUSB_SPEED_FULL};
    running=true;
    if(!tuh_rhport_init(0,&init)){donor_stop();return false;}
    if(!board_enable_host_power()){donor_stop();return false;}
    return true;
}
void donor_stop(void)
{
    GPIOA->clr=1u<<8;
    NVIC_DisableIRQ(OTGFS1_IRQn);
    if(running) tuh_deinit(0);
    running=false;
    NVIC_DisableIRQ(OTGFS1_IRQn);
    NVIC_ClearPendingIRQ(OTGFS1_IRQn);
    crm_periph_clock_enable(CRM_OTGFS1_PERIPH_CLOCK,FALSE);
    crm_pllu_output_set(FALSE);
    donor_clear_session();
}


void donor_poll(void){if(running && board_vbus())tuh_task_ext(0,false);}
