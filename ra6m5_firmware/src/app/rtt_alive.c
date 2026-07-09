#include <stdint.h>

#include <rtthread.h>

volatile uint32_t g_rtt_alive_count;
volatile uint32_t g_rtt_init_done;
extern volatile uint32_t g_code_version;

static struct rt_thread g_rtt_alive_thread;
static rt_uint8_t g_rtt_alive_stack[512];

static void rtt_alive_thread_entry(void *parameter)
{
    RT_UNUSED(parameter);

    while (1)
    {
        g_rtt_alive_count++;
        rt_thread_mdelay(500);
    }
}

static int rtt_alive_init(void)
{
    rt_err_t result;

    (void) g_code_version;

    result = rt_thread_init(&g_rtt_alive_thread,
                            "rttalive",
                            rtt_alive_thread_entry,
                            RT_NULL,
                            g_rtt_alive_stack,
                            sizeof(g_rtt_alive_stack),
                            5,
                            10);
    if (result == RT_EOK)
    {
        rt_thread_startup(&g_rtt_alive_thread);
        g_rtt_init_done = 1;
    }

    return (int) result;
}
INIT_APP_EXPORT(rtt_alive_init);
