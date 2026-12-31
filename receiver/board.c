#include "at32f402_405.h"
#include "board.h"
#include "buttons.h"
#include <string.h>
#include "power_policy.h"
#include "donor.h"
#ifdef PCB41_XINPUT
#include "wireless_config.h"
static wc_transport_t config_state;
#endif
#define PIN(n) (1u << (n))
#define DCTL (*(volatile uint32_t *)(OTGHS_BASE + 0x804u))
static volatile bool console_mode, hs_clocked, unplugged;
static volatile uint32_t ms, last_rx, buttons;
static volatile bool link, pair_pulse;
static uint8_t last_seq;
#ifdef PCB41_XINPUT
static void irq_lock(uint32_t *mask)
{
    *mask = __get_PRIMASK();
    __disable_irq();
}
static void irq_unlock(uint32_t mask) { __set_PRIMASK(mask); }
bool board_config_submit(const uint8_t req[64])
{
    if (console_mode) return false;
    uint32_t mask; irq_lock(&mask);
    bool ok=wc_host_submit(&config_state,req,ms);
    irq_unlock(mask);
    return ok;
}
bool board_config_take_response(uint8_t out[64])
{
    if (console_mode) return false;
    uint32_t mask; irq_lock(&mask);
    bool got=wc_take_response(&config_state,out);
    irq_unlock(mask);
    return got;
}
void board_config_tick(void)
{
    uint32_t mask; irq_lock(&mask);
    wc_tick(&config_state,ms);
    irq_unlock(mask);
}
void board_config_usb_reset(void)
{
    uint32_t mask; irq_lock(&mask);
    wc_usb_reset(&config_state,ms);
    irq_unlock(mask);
}
bool board_config_active(void)
{
    if (console_mode) return false;
    uint32_t mask; irq_lock(&mask);
    bool active=wc_pauses_game(&config_state);
    irq_unlock(mask);
    return active;
}
#endif
bool board_console(void) { return console_mode; }
bool board_vbus(void) { return (GPIOA->idt & PIN(9)) != 0; }
uint32_t board_buttons(void) {
#ifdef PCB41_XINPUT
    if (board_config_active()) return 0;
#endif
    return link && ms-last_rx < 150 ? buttons : 0;
}
static void cut_power(void)
{
    GPIOA->clr = PIN(8);
    if (hs_clocked) DCTL |= 2u;
    unplugged = true;
}
void board_attach(volatile uint32_t *dctl)
{
    uint32_t mask=__get_PRIMASK();
    __disable_irq();
    if (j1_can_attach(board_vbus(),unplugged)) *dctl &= ~2u;
    else *dctl |= 2u;
    __set_PRIMASK(mask);
}
bool board_enable_host_power(void)
{
    uint32_t mask=__get_PRIMASK();
    __disable_irq();
    bool allow=j2_can_power(board_vbus(),unplugged,console_mode);
    if(allow) GPIOA->scr=PIN(8); else GPIOA->clr=PIN(8);
    __set_PRIMASK(mask);
    return allow;
}
void board_sof(void)
{
    if (!pair_pulse && !console_mode && board_vbus() && ((*(volatile uint32_t *)(OTGHS_BASE+0x808) >> 1) & 3u) == 0) {
        GPIOB->scr = PIN(1);
        for (unsigned i=0;i<20;i++) __NOP();
        GPIOB->clr = PIN(1);
    }
}
uint32_t board_millis(void){return ms;}
void SysTick_Handler(void) { ++ms; }
void EXINT9_5_IRQHandler(void)
{
    exint_flag_clear(EXINT_LINE_9);
    cut_power();
}

#define SPI_CS_SETUP_ITERS 120u /* >= 360 cycles (~1.67 us @ 216 MHz), covers nRF52840 t_SPIS,CSN,SCK >= 1.0 us + 470 ohm RC */
#define SPI_CS_HOLD_ITERS   40u /* >= 120 cycles (~0.56 us @ 216 MHz) */
static inline void spi_wait_iters(uint32_t iters)
{
    if (!iters) return;
    __asm volatile (
        "1: subs %0, %0, #1\n"
        "   bne  1b\n"
        : "+r" (iters)
        :
        : "cc", "memory"
    );
}

static bool spi_wait_flag(uint32_t mask, uint32_t expected)
{
    for (unsigned n = 0; n < 4000u; ++n) {
        if ((SPI1->sts & mask) == expected) return true;
    }
    return false;
}

static void spi_init_bus(void)
{
    GPIOA->scr = PIN(4);
    spi_enable(SPI1, FALSE);
    spi_i2s_reset(SPI1);
    spi_init_type spi;
    spi_default_para_init(&spi);
    spi.master_slave_mode = SPI_MODE_MASTER;
    spi.cs_mode_selection = SPI_CS_SOFTWARE_MODE;
    spi.mclk_freq_division = SPI_MCLK_DIV_32; /* APB2 216 MHz / 32 = 6.75 MHz */
    spi_init(SPI1, &spi);
    spi_software_cs_internal_level_set(SPI1, 1);
    spi_enable(SPI1, TRUE);
}

static void spi_snapshot(void)
{
    uint8_t raw[12];
#ifdef PCB41_XINPUT
    bool config_io = !console_mode;
    uint8_t mosi[12];
    if (config_io) wc_spi_prepare(&config_state, mosi);
    else memset(mosi, 0, sizeof(mosi));
#endif
    for (unsigned d = 0; d < 4u && (SPI1->sts & SPI_I2S_RDBF_FLAG); ++d) (void)spi_i2s_data_receive(SPI1);
    GPIOA->clr = PIN(4);
    spi_wait_iters(SPI_CS_SETUP_ITERS);
    for (unsigned i = 0; i < sizeof(raw); ++i) {
        if (!spi_wait_flag(SPI_I2S_TDBE_FLAG, SPI_I2S_TDBE_FLAG)) goto timeout;
#ifdef PCB41_XINPUT
        spi_i2s_data_transmit(SPI1, config_io ? mosi[i] : 0);
#else
        spi_i2s_data_transmit(SPI1, 0);
#endif
        if (!spi_wait_flag(SPI_I2S_RDBF_FLAG, SPI_I2S_RDBF_FLAG)) goto timeout;
        raw[i] = (uint8_t)spi_i2s_data_receive(SPI1);
    }
    if (!spi_wait_flag(SPI_I2S_BF_FLAG, 0)) goto timeout;
    spi_wait_iters(SPI_CS_HOLD_ITERS);
    GPIOA->scr = PIN(4);
#ifdef PCB41_XINPUT
    if (config_io) wc_spi_complete(&config_state, raw, ms);
#endif
    hitbox_packet_t packet;
    if (!hitbox_packet_decode_sized(&packet, raw, sizeof(raw))) return;
#ifdef PCB41_XINPUT
    if (config_io) wc_note_game_frame(&config_state, ms);
#endif
    if (link && packet.seq_id==last_seq && ms-last_rx<100) return;
    buttons=hitbox_report_buttons(packet.buttons,packet.flags & HITBOX_FLAG_TOURNAMENT_LOCK);
    last_seq=packet.seq_id;
    last_rx=ms;
    link=true;
    return;
timeout:
    GPIOA->scr = PIN(4);
    spi_init_bus();
#ifdef PCB41_XINPUT
    if (config_io) {
        static const uint8_t no_frame[12] = {0};
        wc_spi_complete(&config_state, no_frame, ms);
    }
#endif
    return;
}
void EXINT0_IRQHandler(void)
{
    exint_flag_clear(EXINT_LINE_0);
    if (board_vbus() && (GPIOB->idt & PIN(0))) spi_snapshot();
}
static void pin(gpio_type *port,uint32_t pins,gpio_mode_type mode,gpio_pull_type pull)
{
    gpio_init_type io;
    gpio_default_para_init(&io);
    io.gpio_pins=pins; io.gpio_mode=mode; io.gpio_pull=pull;
    io.gpio_drive_strength=GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(port,&io);
}
static void clocks(void)
{
    crm_reset();
    flash_psr_set(FLASH_WAIT_CYCLE_6);
    crm_periph_clock_enable(CRM_PWC_PERIPH_CLOCK,TRUE);
    pwc_ldo_output_voltage_set(PWC_LDO_OUTPUT_1V3);
    crm_clock_source_enable(CRM_CLOCK_SOURCE_HEXT,TRUE);
    while (crm_hext_stable_wait()==ERROR) {}
    crm_pll_config(CRM_PLL_SOURCE_HEXT,72,1,CRM_PLL_FP_4);
    crm_pllu_div_set(CRM_PLL_FU_18);
    crm_clock_source_enable(CRM_CLOCK_SOURCE_PLL,TRUE);
    while (!crm_flag_get(CRM_PLL_STABLE_FLAG)) {}
    crm_ahb_div_set(CRM_AHB_DIV_1);
    crm_apb1_div_set(CRM_APB1_DIV_2);
    crm_apb2_div_set(CRM_APB2_DIV_1);
    crm_auto_step_mode_enable(TRUE);
    crm_sysclk_switch(CRM_SCLK_PLL);
    while(crm_sysclk_switch_status_get()!=CRM_SCLK_PLL) {}
    crm_auto_step_mode_enable(FALSE);
    system_core_clock_update();
}
static void board_init(void)
{
#ifdef PCB41_XINPUT
    wc_init(&config_state);
#endif
    crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK,TRUE);
    GPIOA->clr=PIN(8);
    pin(GPIOA,PIN(8),GPIO_MODE_OUTPUT,GPIO_PULL_NONE);
    pin(GPIOA,PIN(9),GPIO_MODE_INPUT,GPIO_PULL_NONE);
    pin(GPIOA,PIN(0),GPIO_MODE_INPUT,GPIO_PULL_UP);
    crm_periph_clock_enable(CRM_GPIOB_PERIPH_CLOCK,TRUE);
    crm_periph_clock_enable(CRM_GPIOC_PERIPH_CLOCK,TRUE);
    GPIOC->scr=PIN(13); GPIOB->scr=PIN(12); GPIOB->clr=PIN(1);
    pin(GPIOC,PIN(13),GPIO_MODE_OUTPUT,GPIO_PULL_NONE);
    pin(GPIOB,PIN(1)|PIN(12),GPIO_MODE_OUTPUT,GPIO_PULL_NONE);
    pin(GPIOB,PIN(0),GPIO_MODE_INPUT,GPIO_PULL_DOWN);
    GPIOA->scr=PIN(4);
    pin(GPIOA,PIN(4),GPIO_MODE_OUTPUT,GPIO_PULL_NONE);
    for (unsigned i = 5; i <= 7; ++i) gpio_pin_mux_config(GPIOA, i, GPIO_MUX_5);
    pin(GPIOA,PIN(5)|PIN(6)|PIN(7),GPIO_MODE_MUX,GPIO_PULL_NONE);
    crm_periph_clock_enable(CRM_SPI1_PERIPH_CLOCK,TRUE);
    spi_init_bus();
    crm_periph_clock_enable(CRM_SCFG_PERIPH_CLOCK,TRUE);
    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOB,SCFG_PINS_SOURCE0);
    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOA,SCFG_PINS_SOURCE9);
    exint_init_type ex;
    exint_default_para_init(&ex); ex.line_enable=TRUE;
    ex.line_select=EXINT_LINE_0; ex.line_polarity=EXINT_TRIGGER_RISING_EDGE;
    exint_init(&ex);
    ex.line_select=EXINT_LINE_9; ex.line_polarity=EXINT_TRIGGER_FALLING_EDGE;
    exint_init(&ex);
    NVIC_SetPriority(EXINT9_5_IRQn,0); NVIC_EnableIRQ(EXINT9_5_IRQn);
    NVIC_SetPriority(EXINT0_IRQn,2); NVIC_EnableIRQ(EXINT0_IRQn);
}
static void run(void)
{
    clocks(); board_init();
    SysTick_Config(216000); __enable_irq();
    bool attached=false, host=false, raw=false, pressed=false;
    NVIC_DisableIRQ(OTGFS1_IRQn);
    crm_periph_clock_enable(CRM_OTGFS1_PERIPH_CLOCK,FALSE);
    uint32_t edge=ms, detached=ms, probe=ms, held_since=ms, pulse_start=ms;
    bool long_press=false, boot_hold=!(GPIOA->idt & PIN(0));
    if(boot_hold)console_mode=true;
    for (;;) {
        bool down=!(GPIOA->idt & PIN(0));
        if (down!=raw) {raw=down;edge=ms;}
        bool toggle=false;
        if(ms-edge>=20 && pressed!=raw){
            pressed=raw;
            if(pressed){held_since=ms;long_press=false;}
            else {toggle=!long_press && !boot_hold;boot_hold=false;}
        }
        if(pressed && !long_press && board_vbus() && ms-held_since>=3000){
            long_press=true;pair_pulse=true;pulse_start=ms;GPIOB->scr=PIN(1);
        }
        if(pair_pulse && (!board_vbus() || ms-pulse_start>=20)){
            GPIOB->clr=PIN(1);pair_pulse=false;
        }
        
        if(!board_vbus() || unplugged || toggle){
            GPIOA->clr=PIN(8);
            if(attached){device_close();attached=false;}
            if(host){donor_stop();host=false;}
            if(toggle)console_mode=!console_mode;
            unplugged=false;
            detached=ms;
        } else if(!attached && ms-detached>=30) {
            if(console_mode && !host)host=donor_start();
            hs_clocked=true;
            device_open();
            attached=true;
        }
        if(host)donor_poll();
        if(attached && console_mode)device_poll();
#ifdef PCB41_XINPUT
        board_config_tick();
#endif
        if(board_vbus() && (GPIOB->idt & PIN(0)) && ms!=probe){
            probe=ms;
            NVIC_SetPendingIRQ(EXINT0_IRQn);
        }
        if(link && ms-last_rx<150) GPIOC->clr=PIN(13); else GPIOC->scr=PIN(13);
        if(console_mode) GPIOB->clr=PIN(12); else GPIOB->scr=PIN(12);
        __WFI();
    }
}

extern uint32_t _estack,_sdata,_edata,_sidata,_sbss,_ebss;
void Reset_Handler(void);
extern void OTGHS_IRQHandler(void), OTGFS1_IRQHandler(void), device_poll(void);
static void fault(void){NVIC_SystemReset();}
__attribute__((used,section(".isr_vector")))
static const uintptr_t vectors[112] = {
    [0]=(uintptr_t)&_estack,[1]=(uintptr_t)Reset_Handler,[2 ... 111]=(uintptr_t)fault,
    [15]=(uintptr_t)SysTick_Handler,[16+EXINT0_IRQn]=(uintptr_t)EXINT0_IRQHandler,
    [16+EXINT9_5_IRQn]=(uintptr_t)EXINT9_5_IRQHandler,[16+OTGHS_IRQn]=(uintptr_t)OTGHS_IRQHandler,
    [16+OTGFS1_IRQn]=(uintptr_t)OTGFS1_IRQHandler
};
void Reset_Handler(void)
{
    __disable_irq();
    SCB->VTOR=(uintptr_t)vectors;
    uint32_t *src=&_sidata;
    for(uint32_t *p=&_sdata;p<&_edata;) *p++=*src++;
    for(uint32_t *p=&_sbss;p<&_ebss;) *p++=0;
    run();
}
