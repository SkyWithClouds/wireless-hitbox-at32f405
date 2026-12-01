#include "board_api.h"
#include "at32f402_405_exint.h"
#include <string.h>

void board_dfu_init(void)
{
    gpio_init_type io;
    crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK, TRUE);
    GPIOA->clr=GPIO_PINS_8;
    gpio_default_para_init(&io);
    io.gpio_mode=GPIO_MODE_OUTPUT; io.gpio_pins=GPIO_PINS_8; gpio_init(GPIOA,&io);
    io.gpio_mode=GPIO_MODE_INPUT; io.gpio_pins=GPIO_PINS_9; gpio_init(GPIOA,&io);
    /* Reset routing is PA9. An unplug resets the USB PHY even during MSC updates. */
    exint_init_type ex;
    exint_default_para_init(&ex);
    ex.line_enable=TRUE; ex.line_select=EXINT_LINE_9;
    ex.line_polarity=EXINT_TRIGGER_FALLING_EDGE;
    /* Filter brief highs before arming. Keep the host switch off throughout. */
    for (unsigned stable = 0; stable < 256; ) {
        if (GPIOA->idt & GPIO_PINS_9) ++stable;
        else stable = 0;
    }
    exint_flag_clear(EXINT_LINE_9);
    NVIC_ClearPendingIRQ(EXINT9_5_IRQn);
    exint_init(&ex);
    NVIC_SetPriority(EXINT9_5_IRQn,0);
    NVIC_EnableIRQ(EXINT9_5_IRQn);
    if (!(GPIOA->idt & GPIO_PINS_9)) NVIC_SystemReset();
}
void EXINT9_5_IRQHandler(void)
{
    GPIOA->clr=GPIO_PINS_8;
    NVIC_SystemReset();
}
static uint8_t erased[BOARD_SECTOR_COUNT];
static uint32_t vectors[2];
static bool updating, have_vectors;
static int erase(unsigned sector)
{
    if(!erased[sector]){
        if(flash_sector_erase(0x08000000u+sector*BOARD_SECTOR_SIZE)!=FLASH_OPERATE_DONE)return -1;
        erased[sector]=1;
    }
    return 0;
}
bool board_app_valid(void)
{
    const uint32_t *v=(const uint32_t *)CONFIG_BOOTUF2_APP_START_ADDR;
    return v[0]>0x20000000u && v[0]<=0x20018000u && !(v[0]&7u) && (v[1]&1u) &&
        v[1]>=CONFIG_BOOTUF2_APP_START_ADDR && v[1]<CONFIG_BOOTUF2_APP_END_ADDR;
}
int board_flash_write(uint32_t addr,const void *data,size_t len)
{
    if(len!=256 || (addr&255) || addr<CONFIG_BOOTUF2_APP_START_ADDR ||
        addr>CONFIG_BOOTUF2_APP_END_ADDR-len)return -1;
    flash_unlock();
    int ret=erase((CONFIG_BOOTUF2_APP_START_ADDR-0x08000000u)/BOARD_SECTOR_SIZE);
    updating=true;
    if(!ret)ret=erase((addr-0x08000000u)/BOARD_SECTOR_SIZE);
    const uint8_t *p=data;
    for(unsigned i=0;!ret && i<len;i+=4){
        uint32_t word;
        memcpy(&word,p+i,4);
        if(addr+i<CONFIG_BOOTUF2_APP_START_ADDR+8){
            vectors[i/4]=word; have_vectors=true; continue;
        }
        if(flash_word_program(addr+i,word)!=FLASH_OPERATE_DONE ||
           *(volatile uint32_t *)(addr+i)!=word)ret=-1;
    }
    flash_lock();
    return ret;
}
void board_dfu_complete(void)
{
    if(!updating || !have_vectors)return;
    flash_unlock();
    /* Commit the stack pointer last. Partial updates cannot boot. */
    if(flash_word_program(CONFIG_BOOTUF2_APP_START_ADDR+4,vectors[1])==FLASH_OPERATE_DONE)
        flash_word_program(CONFIG_BOOTUF2_APP_START_ADDR,vectors[0]);
    flash_lock();
    if(board_app_valid())NVIC_SystemReset();
}
