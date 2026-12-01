#include "board.h"
#include "donor.h"
#include "auth.h"
#include "at32f402_405.h"
#include "tusb.h"
#include <string.h>

static uint8_t addr,instance,itf;
static unsigned caps,session;
static bool running;
static struct auth_state state;
static int result;
static unsigned actual;
static void clear_session(void)
{
    ++session;
    addr=0; caps=0;
    state=(struct auth_state){0};
}
uint32_t tusb_time_millis_api(void){return board_millis();}
void OTGFS1_IRQHandler(void){if(running)hcd_int_handler(0,true);}
bool donor_start(void)
{
    if(!board_console() || !board_vbus()) return false;
    clear_session();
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
    clear_session();
}


void tuh_hid_mount_cb(uint8_t address,uint8_t idx,const uint8_t *desc,uint16_t n)
{
    unsigned features=auth_caps(desc,n);
    tuh_itf_info_t info;
    if(addr || (features&7)!=7 || !tuh_hid_itf_get_info(address,idx,&info))return;
    clear_session();
    addr=address;instance=idx;itf=info.desc.bInterfaceNumber;caps=features;
}
void tuh_hid_umount_cb(uint8_t address,uint8_t idx)
{
    if(addr==address && instance==idx)clear_session();
}
void tuh_hid_report_received_cb(uint8_t address,uint8_t idx,const uint8_t *r,uint16_t n){}
void donor_poll(void){if(running && board_vbus())tuh_task_ext(0,false);}
static void done(tuh_xfer_t *x)
{
    if(x->user_data!=session)return;
    actual=x->actual_len;
    result=x->result==XFER_RESULT_SUCCESS?1:-1;
}
int donor_feature(unsigned id,bool get,uint8_t *buf,unsigned n)
{
    if(!addr || !board_vbus() || !auth_accept(&state,id,get,buf,n))return -1;
    if(id==0xf3 && !(caps&8)){
        static const uint8_t reset_reply[8]={0xf3,0,56,56,0,0,0,0};
        memcpy(buf,reset_reply,8);auth_complete(&state,id,buf);return 8;
    }
    unsigned ticket=++session;
    tusb_control_request_t setup={.bmRequestType=get?0xa1:0x21,.bRequest=get?1:9,
        .wValue=(uint16_t)(0x300|id),.wIndex=itf,.wLength=(uint16_t)n};
    static uint8_t stage[64] __attribute__((aligned(4)));
    memcpy(stage,buf,n);
    tuh_xfer_t x={.daddr=addr,.setup=&setup,.buffer=stage,.complete_cb=done,.user_data=ticket};
    result=0;
    if(!tuh_control_xfer(&x))return -1;
    uint32_t start=board_millis();
    while(!result && ticket==session && board_vbus() && board_millis()-start<80)
        tuh_task_ext(0,false);
    if(ticket!=session)return -1;
    if(result!=1 || actual!=n){
        ++session;
        if(!result)tuh_edpt_abort_xfer(addr,0);
        state=(struct auth_state){0};
        return -1;
    }
    if(!auth_complete(&state,id,stage))return -1;
    if(get)memcpy(buf,stage,n);
    return get?(int)n:0;
}
