#include <stdint.h>

#include <rtthread.h>

#include "plate_state.h"

volatile uint32_t g_temp_thread_count;
volatile uint32_t g_temp_thread_init_done;
volatile uint32_t g_temp_thread_error;

extern volatile uint32_t g_adc_error_count;
extern volatile uint32_t g_phase_temp_count;

void adc_read_all_temperatures(void);

static struct rt_thread g_temp_thread;
static rt_uint8_t g_temp_thread_stack[1024];

static void temp_thread_entry(void *parameter)
{
    RT_UNUSED(parameter);

    while (1)
    {
        uint32_t adc_error_before = g_adc_error_count;

        if (PLATE_STATE_RUNNING != g_plate_state)
        {
            rt_thread_mdelay(500);
            continue;
        }

        adc_read_all_temperatures();

        if (g_adc_error_count == adc_error_before)
        {
            g_temp_thread_count++;
            g_phase_temp_count++;
        }
        else
        {
            g_temp_thread_error++;
        }

        rt_thread_mdelay(500);
    }
}

void temp_thread_start(void)
{
    rt_err_t result;

    if (g_temp_thread_init_done)
    {
        return;
    }

    result = rt_thread_init(&g_temp_thread,
                            "temp",
                            temp_thread_entry,
                            RT_NULL,
                            g_temp_thread_stack,
                            sizeof(g_temp_thread_stack),
                            8,
                            10);
    if (result == RT_EOK)
    {
        g_temp_thread_init_done = 1;
        result = rt_thread_startup(&g_temp_thread);
        if (result != RT_EOK)
        {
            g_temp_thread_init_done = 0;
            g_temp_thread_error++;
        }
    }
    else
    {
        g_temp_thread_error++;
    }
}
