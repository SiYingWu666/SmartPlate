#ifndef PLATE_STATE_H
#define PLATE_STATE_H

#include <stdint.h>

typedef enum
{
    PLATE_STATE_IDLE = 0,
    PLATE_STATE_TARING = 1,
    PLATE_STATE_RUNNING = 2,
    PLATE_STATE_ERROR = 3
} plate_state_t;

extern volatile uint32_t g_plate_state;
extern volatile uint32_t g_plate_start_cmd_count;
extern volatile uint32_t g_plate_tare_done_count;
extern volatile uint32_t g_plate_state_error;
extern volatile uint32_t g_uart_rx_count;
extern volatile uint32_t g_uart_cmd_start_count;
extern volatile uint32_t g_uart_cmd_error_count;

void uart_process_rx_command(void);
void tare_all_hx711(void);

#endif
