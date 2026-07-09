#include <stdint.h>

#include "bsp_api.h"
#include <rthw.h>
#include <rtthread.h>

volatile uint32_t g_rtt_systick_count;

void SysTick_Handler(void)
{
    g_rtt_systick_count++;

    rt_interrupt_enter();
    rt_tick_increase();
    rt_interrupt_leave();
}

void rt_hw_board_init(void)
{
    SystemCoreClockUpdate();
    (void) SysTick_Config(SystemCoreClock / RT_TICK_PER_SECOND);

#ifdef RT_USING_COMPONENTS_INIT
    rt_components_board_init();
#endif
}
