#include <stdint.h>

#include <rtthread.h>

#include "plate_state.h"

volatile uint32_t g_uart_thread_count;
volatile uint32_t g_uart_thread_init_done;
volatile uint32_t g_uart_thread_error;

extern volatile uint32_t g_phase_uart_count;
extern volatile uint32_t g_uart_error_count;
extern volatile uint8_t g_uart_tx_busy;

void uart_send_periodic(void);

static struct rt_thread g_uart_thread;
static rt_uint8_t g_uart_thread_stack[1024];

static void uart_thread_entry(void *parameter)
{
    RT_UNUSED(parameter);

    while (1)
    {
        uint32_t error_before = g_uart_error_count;
        uint8_t busy_before = g_uart_tx_busy;

        uart_process_rx_command();

        g_uart_thread_count++;

        if (PLATE_STATE_RUNNING == g_plate_state)
        {
            uart_send_periodic();
            g_phase_uart_count++;

            if ((0U != busy_before) || (g_uart_error_count != error_before))
            {
                g_uart_thread_error++;
            }
        }

        rt_thread_mdelay(100);
    }
}

void uart_thread_start(void)
{
    rt_err_t result;

    if (g_uart_thread_init_done)
    {
        return;
    }

    result = rt_thread_init(&g_uart_thread,
                            "uart",
                            uart_thread_entry,
                            RT_NULL,
                            g_uart_thread_stack,
                            sizeof(g_uart_thread_stack),
                            10,
                            10);
    if (result == RT_EOK)
    {
        g_uart_thread_init_done = 1;
        result = rt_thread_startup(&g_uart_thread);
        if (result != RT_EOK)
        {
            g_uart_thread_init_done = 0;
            g_uart_thread_error++;
        }
    }
    else
    {
        g_uart_thread_error++;
    }
}
