#include "board.h"
#include "donor.h"
#include "console_input.h"
#include "at32f402_405.h"
#include "tusb.h"
#include "host/usbh_pvt.h"
#include <string.h>

struct donor_profile donor;
uint8_t donor_out_data[64] __attribute__((aligned(4)));
static uint8_t incoming[64] __attribute__((aligned(4)));
static uint8_t control_buf[1024] __attribute__((aligned(4)));
static uint8_t addr;
static bool running, ready, configured, in_pending, in_waiting, out_pending;
static bool load_report, out_queued;
static unsigned in_length, out_length;
static uint32_t session;
static volatile int control_result;
static unsigned control_length;

uint32_t tusb_time_millis_api(void) { return board_millis(); }
void OTGFS1_IRQHandler(void) { if(running) hcd_int_handler(0,true); }
bool donor_ready(void) { return ready && running && board_vbus(); }

static void clear_session(void)
{
    ++session;
    ready=configured=in_pending=in_waiting=out_pending=out_queued=load_report=false;
    addr=0;
}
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
    __disable_irq();
    if(board_console() && board_vbus()) GPIOA->scr=1u<<8;
    __enable_irq();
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

static bool driver_init(void){return true;}
static bool open_interface(uint8_t port,uint8_t address,const tusb_desc_interface_t *itf,uint16_t available)
{
    bool gip=itf->bInterfaceClass==0xff && itf->bInterfaceSubClass==0x47 && itf->bInterfaceProtocol==0xd0;
    if(addr || itf->bAlternateSetting || (!gip && itf->bInterfaceClass!=3) ||
       !itf->bNumEndpoints || itf->bNumEndpoints>2) return false;
    struct donor_profile candidate={0};
    if(!tuh_descriptor_get_device_local(address,(tusb_desc_device_t *)candidate.device)) return false;
    candidate.device[7]=64; candidate.device[17]=1;
    /* Export one controller interface; audio streaming interfaces stay local. */
    candidate.device[4]=candidate.device[5]=candidate.device[6]=0;
    uint8_t config[]={9,2,0,0,1,1,0,0x80,250};
    memcpy(candidate.config,config,9);
    candidate.interface=itf->bInterfaceNumber; candidate.gip=gip;
    const uint8_t *p=(const uint8_t *)itf;
    unsigned used=9, ep_count=0;
    tusb_desc_endpoint_t eps[2];
    for(unsigned pos=0;pos+2<=available;){
        unsigned len=p[pos], type=p[pos+1];
        if(pos && (type==4 || type==11)) break;
        if(len<2 || len>available-pos || used+len>sizeof(candidate.config)) return false;
        uint8_t *dst=candidate.config+used;
        memcpy(dst,p+pos,len);
        if(type==4){if(len!=9)return false;dst[2]=0;}
        if(type==0x21){if(len<9)return false;candidate.report_len=dst[7]|(dst[8]<<8);}
        if(type==5){
            if(len!=7 || ep_count==2 || (dst[3]&3)!=3 || dst[5] || !dst[4] || dst[4]>64) return false;
            memcpy(&eps[ep_count++],p+pos,7);
            if(dst[2]&0x80){if(candidate.in_ep)return false; candidate.in_ep=dst[2];candidate.in_size=dst[4];dst[2]=0x81;}
            else {if(candidate.out_ep)return false;candidate.out_ep=dst[2];candidate.out_size=dst[4];dst[2]=2;}
            dst[6]=1;
        }
        used+=len;pos+=len;
    }
    if(ep_count!=itf->bNumEndpoints || !candidate.in_ep || (!gip && (!candidate.report_len ||
       candidate.report_len>sizeof(candidate.report)))) return false;
    candidate.config[2]=used;
    for(unsigned i=0;i<ep_count;++i) if(!tuh_edpt_open(address,&eps[i])) return false;
    donor=candidate; addr=address;
    return true;
}
static bool set_config(uint8_t address,uint8_t interface)
{
    usbh_driver_set_config_complete(address,interface);
    return true;
}
static void close_interface(uint8_t address){if(address==addr) clear_session();}
static const usbh_class_driver_t driver={.name="physical controller",.init=driver_init,.deinit=driver_init,
    .open=open_interface,.set_config=set_config,.close=close_interface};
const usbh_class_driver_t *usbh_app_driver_get_cb(uint8_t *count){*count=1;return &driver;}
void tuh_mount_cb(uint8_t address){if(address==addr) load_report=true;}
void tuh_umount_cb(uint8_t address){close_interface(address);}
static void control_done(tuh_xfer_t *x)
{
    if(x->user_data!=session)return;
    control_length=x->actual_len;
    control_result=x->result==XFER_RESULT_SUCCESS?1:-1;
}
int donor_control(const void *raw,uint8_t *buf)
{
    tusb_control_request_t setup;
    memcpy(&setup,raw,8);
    if(!addr || !board_vbus() || setup.wLength>sizeof(control_buf))return -1;
    if((setup.bmRequestType&31)==1) setup.wIndex=(setup.wIndex&0xff00)|donor.interface;
    if((setup.bmRequestType&31)==2) setup.wIndex=(setup.wIndex&0x80)?donor.in_ep:donor.out_ep;
    if(!(setup.bmRequestType&0x80) && setup.wLength) memcpy(control_buf,buf,setup.wLength);
    tuh_xfer_t x={.daddr=addr,.setup=&setup,.buffer=control_buf,.complete_cb=control_done,.user_data=session};
    control_result=0;
    if(!tuh_control_xfer(&x))return -1;
    uint32_t start=board_millis();
    while(!control_result && addr && board_vbus() && board_millis()-start<100)
        tuh_task_ext(0,false);
    if(control_result!=1 || control_length>setup.wLength){
        if(addr && !control_result)tuh_edpt_abort_xfer(addr,0);
        return -1;
    }
    if((setup.bmRequestType&0x80) && control_length) memcpy(buf,control_buf,control_length);
    return (setup.bmRequestType&0x80)?(int)control_length:0;
}
static void incoming_done(tuh_xfer_t *x)
{
    in_pending=false;
    if(!configured || x->result!=XFER_RESULT_SUCCESS || x->actual_len>64)return;
    in_length=x->actual_len; in_waiting=true;
    uint16_t vid=donor.device[8]|(donor.device[9]<<8),pid=donor.device[10]|(donor.device[11]<<8);
    console_input(incoming,in_length,board_buttons(),vid,pid,donor.gip);
}
static void outgoing_done(tuh_xfer_t *x)
{
    out_pending=false;
    if(x->result==XFER_RESULT_SUCCESS){out_queued=false;if(configured)upstream_read();}
}
void donor_configured(bool enabled)
{
    configured=enabled;in_waiting=false;
    if(enabled && donor.out_ep && !out_pending && !out_queued)upstream_read();
}
void donor_in_complete(void){in_pending=false;}
void donor_out(uint32_t len){if(len<=donor.out_size){out_length=len;out_queued=true;}}
void donor_poll(void)
{
    if(!running || !board_vbus())return;
    tuh_task_ext(0,false);
    if(load_report){
        load_report=false;
        uint8_t setup[]={0x81,6,0,0x22,0,0,donor.report_len,donor.report_len>>8};
        ready=donor.gip || donor_control(setup,donor.report)==donor.report_len;
    }
    if(!configured || !ready)return;
    if(in_waiting && upstream_send(incoming,in_length)){in_waiting=false;in_pending=true;}
    else if(!in_pending && !in_waiting){
        tuh_xfer_t x={.daddr=addr,.ep_addr=donor.in_ep,.buflen=donor.in_size,
            .buffer=incoming,.complete_cb=incoming_done};
        in_pending=tuh_edpt_xfer(&x);
    }
    if(out_queued && !out_pending){
        tuh_xfer_t x={.daddr=addr,.ep_addr=donor.out_ep,.buflen=out_length,
            .buffer=donor_out_data,.complete_cb=outgoing_done};
        out_pending=tuh_edpt_xfer(&x);
    }
}
