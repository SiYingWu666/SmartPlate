#include <stdint.h>

#include <rtthread.h>

#include "plate_state.h"

volatile uint32_t g_hx711_thread_count;
volatile uint32_t g_hx711_thread_init_done;
volatile uint32_t g_hx711_thread_error;

extern volatile uint32_t g_hx1_error;
extern volatile uint32_t g_hx2_error;
extern volatile uint32_t g_hx3_error;
extern volatile uint32_t g_hx4_error;

void hx711_process_all_channels(void);

static struct rt_thread g_hx711_thread;
static rt_uint8_t g_hx711_thread_stack[2048];

static uint32_t hx711_error_sum(void)
{
    return g_hx1_error + g_hx2_error + g_hx3_error + g_hx4_error;
}

static void hx711_thread_entry(void *parameter)
{
    RT_UNUSED(parameter);

    while (1)
    {
        uint32_t error_before = hx711_error_sum();

        if (PLATE_STATE_IDLE == g_plate_state)
        {
            rt_thread_mdelay(100);
            continue;
        }

        if (PLATE_STATE_TARING == g_plate_state)
        {
            tare_all_hx711();
            g_plate_tare_done_count++;
            if (hx711_error_sum() != error_before)
            {
                g_plate_state_error++;
            }
            g_plate_state = PLATE_STATE_RUNNING;
            rt_thread_mdelay(100);
            continue;
        }

        if (PLATE_STATE_RUNNING != g_plate_state)
        {
            rt_thread_mdelay(100);
            continue;
        }

        hx711_process_all_channels();

        g_hx711_thread_count++;
        if (hx711_error_sum() != error_before)
        {
            g_hx711_thread_error++;
        }

        rt_thread_mdelay(100);
    }
}

void hx711_thread_start(void)
{
    rt_err_t result;

    if (g_hx711_thread_init_done)
    {
        return;
    }

    result = rt_thread_init(&g_hx711_thread,
                            "hx711",
                            hx711_thread_entry,
                            RT_NULL,
                            g_hx711_thread_stack,
                            sizeof(g_hx711_thread_stack),
                            9,
                            10);
    if (result == RT_EOK)
    {
        g_hx711_thread_init_done = 1;
        result = rt_thread_startup(&g_hx711_thread);
        if (result != RT_EOK)
        {
            g_hx711_thread_init_done = 0;
            g_hx711_thread_error++;
        }
    }
    else
    {
        g_hx711_thread_error++;
    }
}
