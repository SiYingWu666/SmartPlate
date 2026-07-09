#include "hal_data.h"
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <rtthread.h>
#include "app/plate_state.h"

/*
 * 智能餐盘 total_test UART final version
 *
 * 功能：
 * 1. 三路 PT100 温度采集
 * 2. 四路 HX711 重量采集
 * 3. 上电自动去皮
 * 4. 固化四路重量校准参数
 * 5. 温度/重量稳定展示值
 * 6. 通过 SCI9 UART 周期发送给 RA8P1 Titan Board UART5
 *
 * PT100:
 * TEMP1 -> AN001 / P001
 * TEMP2 -> AN003 / P003
 * TEMP3 -> AN002 / P002
 *
 * HX711:
 * HX1_DOUT -> P014
 * HX1_SCK  -> P015
 *
 * HX2_DOUT -> P501
 * HX2_SCK  -> P500
 *
 * HX3_DOUT -> P706
 * HX3_SCK  -> P502
 *
 * HX4_DOUT -> P703
 * HX4_SCK  -> P702
 *
 * UART:
 * SCI9 TXD9 -> P203
 * SCI9 RXD9 -> P202
 */

/* =========================
 * 固化校准参数
 * 单位：counts / g
 * 后续重新校准后，只需要替换这里的数值
 * ========================= */
#define HX1_SCALE_DEFAULT           (3014.37012f)
#define HX2_SCALE_DEFAULT           (3120.77002f)
#define HX3_SCALE_DEFAULT           (3014.37012f)
#define HX4_SCALE_DEFAULT           (3086.41992f)

/* =========================
 * PT100 parameters
 * ========================= */
#define ADC_FULL_SCALE              (4095.0f)
#define PT100_REF_RESISTOR_OHM      (2200.0f)
#define PT100_R0_OHM                (100.0f)
#define PT100_ALPHA_OHM_PER_C       (0.385f)

/* =========================
 * 温度展示稳定性参数
 * ========================= */
#define TEMP_FILTER_ALPHA           (0.20f)
#define TEMP_JUMP_RESET_C           (8.0f)
#define TEMP_MIN_DISPLAY_C          (0.0f)
#define TEMP_MAX_DISPLAY_C          (100.0f)

/* =========================
 * HX711 parameters
 * ========================= */
#define HX711_READY_TIMEOUT_MS      (500U)
#define HX711_AVERAGE_TIMES         (2U)
#define HX711_ZERO_AVERAGE_TIMES    (20U)
#define HX711_TARE_AVERAGE_TIMES    (30U)

/* =========================
 * 重量展示稳定性参数
 * ========================= */
#define WEIGHT_ZERO_DEADBAND_G      (5.0f)
#define WEIGHT_MIN_DISPLAY_G        (0.0f)
#define WEIGHT_MAX_DISPLAY_G        (2000.0f)
#define WEIGHT_FILTER_ALPHA         (0.45f)
#define WEIGHT_JUMP_RESET_G         (15.0f)
#define WEIGHT_FAST_UPDATE_G        (8.0f)
#define WEIGHT_STABLE_THRESHOLD_G   (2.0f)
#define WEIGHT_STABLE_COUNT_TARGET  (2U)
#define SCALE_MIN_ABS               (0.0001f)

/* =========================
 * UART report parameters
 * ========================= */
#define UART_SEND_INTERVAL_LOOPS    (2U)
#define UART_TX_BUFFER_SIZE         (160U)
#define UART_RX_CMD_BUFFER_SIZE     (32U)

/* =========================
 * HX711 pin mapping
 * ========================= */
#define HX1_DOUT_PIN                BSP_IO_PORT_00_PIN_14
#define HX1_SCK_PIN                 BSP_IO_PORT_00_PIN_15

#define HX2_DOUT_PIN                BSP_IO_PORT_05_PIN_01
#define HX2_SCK_PIN                 BSP_IO_PORT_05_PIN_00

#define HX3_DOUT_PIN                BSP_IO_PORT_07_PIN_06
#define HX3_SCK_PIN                 BSP_IO_PORT_05_PIN_02

#define HX4_DOUT_PIN                BSP_IO_PORT_07_PIN_03
#define HX4_SCK_PIN                 BSP_IO_PORT_07_PIN_02

/* =========================
 * Global variables for Watch
 * ========================= */

/* 主循环状态 */
volatile uint32_t g_code_version = 2026070502U;
volatile uint32_t g_loop_count = 0;
volatile uint32_t g_phase_temp_count = 0;
volatile uint32_t g_phase_hx711_count = 0;
volatile uint32_t g_phase_hx1_count = 0;
volatile uint32_t g_phase_hx2_count = 0;
volatile uint32_t g_phase_hx3_count = 0;
volatile uint32_t g_phase_hx4_count = 0;
volatile uint32_t g_phase_uart_count = 0;
volatile uint32_t g_phase_delay_count = 0;

/* 全局请求 */
volatile uint8_t g_tare_all_request = 0;

/* Plate state machine */
volatile uint32_t g_plate_state = PLATE_STATE_IDLE;
volatile uint32_t g_plate_start_cmd_count = 0;
volatile uint32_t g_plate_tare_done_count = 0;
volatile uint32_t g_plate_state_error = 0;
volatile uint32_t g_uart_rx_count = 0;
volatile uint32_t g_uart_cmd_start_count = 0;
volatile uint32_t g_uart_cmd_error_count = 0;

/* UART 状态 */
volatile uint32_t g_uart_seq = 0;
volatile uint32_t g_uart_send_count = 0;
volatile uint32_t g_uart_tx_done_count = 0;
volatile uint32_t g_uart_error_count = 0;
volatile uint8_t  g_uart_tx_busy = 0;
volatile uint8_t  g_uart_opened = 0;

static char g_uart_tx_buf[UART_TX_BUFFER_SIZE];
static uint32_t g_uart_loop_divider = 0;
static char g_uart_rx_cmd_buf[UART_RX_CMD_BUFFER_SIZE];
static volatile uint32_t g_uart_rx_cmd_len = 0;
static volatile uint8_t g_uart_rx_cmd_ready = 0;

/* ADC 状态 */
volatile uint32_t g_adc_error_count = 0;

/* 三路温度 ADC 原始值 */
volatile uint16_t g_temp1_raw = 0;
volatile uint16_t g_temp2_raw = 0;
volatile uint16_t g_temp3_raw = 0;

/* 三路温度 ADC 比例 */
volatile float g_temp1_ratio = 0.0f;
volatile float g_temp2_ratio = 0.0f;
volatile float g_temp3_ratio = 0.0f;

/* 三路 PT100 电阻 */
volatile float g_temp1_res_ohm = 0.0f;
volatile float g_temp2_res_ohm = 0.0f;
volatile float g_temp3_res_ohm = 0.0f;

/* 三路温度原始计算值 */
volatile float g_temp1_c = 0.0f;
volatile float g_temp2_c = 0.0f;
volatile float g_temp3_c = 0.0f;

/* 三路温度滤波值与展示值 */
volatile float   g_temp1_filtered_c = 0.0f;
volatile float   g_temp2_filtered_c = 0.0f;
volatile float   g_temp3_filtered_c = 0.0f;

volatile int32_t g_temp1_display_c = 0;
volatile int32_t g_temp2_display_c = 0;
volatile int32_t g_temp3_display_c = 0;

volatile uint8_t g_temp1_valid = 0;
volatile uint8_t g_temp2_valid = 0;
volatile uint8_t g_temp3_valid = 0;

volatile uint8_t g_temp1_filter_initialized = 0;
volatile uint8_t g_temp2_filter_initialized = 0;
volatile uint8_t g_temp3_filter_initialized = 0;

/*
 * HX error:
 * 0 = normal
 * 1 = timeout, DOUT not ready
 * 2 = calibration failed, known weight signal too small
 */

/* HX1 */
volatile uint8_t  g_hx1_dout_level = 0;
volatile uint8_t  g_hx1_sck_level = 0;
volatile uint32_t g_hx1_ready_count = 0;
volatile uint32_t g_hx1_timeout_count = 0;
volatile uint32_t g_hx1_error = 0;
volatile int32_t  g_hx1_raw = 0;
volatile int32_t  g_hx1_zero = 0;
volatile int32_t  g_hx1_net = 0;

volatile float    g_hx1_scale_counts_per_g = HX1_SCALE_DEFAULT;
volatile float    g_hx1_weight_inst_g = 0.0f;
volatile float    g_hx1_weight_filtered_g = 0.0f;
volatile float    g_hx1_weight_candidate_g = 0.0f;
volatile float    g_hx1_weight_display_g = 0.0f;
volatile float    g_hx1_weight_g = 0.0f;

volatile uint8_t  g_hx1_stable = 0;
volatile uint8_t  g_hx1_stable_count = 0;

volatile uint8_t  g_hx1_tare_request = 0;
volatile uint8_t  g_hx1_calibrate_request = 0;
volatile float    g_hx1_known_weight_g = 100.0f;
volatile int32_t  g_hx1_calibration_net = 0;

/* HX2 */
volatile uint8_t  g_hx2_dout_level = 0;
volatile uint8_t  g_hx2_sck_level = 0;
volatile uint32_t g_hx2_ready_count = 0;
volatile uint32_t g_hx2_timeout_count = 0;
volatile uint32_t g_hx2_error = 0;
volatile int32_t  g_hx2_raw = 0;
volatile int32_t  g_hx2_zero = 0;
volatile int32_t  g_hx2_net = 0;

volatile float    g_hx2_scale_counts_per_g = HX2_SCALE_DEFAULT;
volatile float    g_hx2_weight_inst_g = 0.0f;
volatile float    g_hx2_weight_filtered_g = 0.0f;
volatile float    g_hx2_weight_candidate_g = 0.0f;
volatile float    g_hx2_weight_display_g = 0.0f;
volatile float    g_hx2_weight_g = 0.0f;

volatile uint8_t  g_hx2_stable = 0;
volatile uint8_t  g_hx2_stable_count = 0;

volatile uint8_t  g_hx2_tare_request = 0;
volatile uint8_t  g_hx2_calibrate_request = 0;
volatile float    g_hx2_known_weight_g = 100.0f;
volatile int32_t  g_hx2_calibration_net = 0;

/* HX3 */
volatile uint8_t  g_hx3_dout_level = 0;
volatile uint8_t  g_hx3_sck_level = 0;
volatile uint32_t g_hx3_ready_count = 0;
volatile uint32_t g_hx3_timeout_count = 0;
volatile uint32_t g_hx3_error = 0;
volatile int32_t  g_hx3_raw = 0;
volatile int32_t  g_hx3_zero = 0;
volatile int32_t  g_hx3_net = 0;

volatile float    g_hx3_scale_counts_per_g = HX3_SCALE_DEFAULT;
volatile float    g_hx3_weight_inst_g = 0.0f;
volatile float    g_hx3_weight_filtered_g = 0.0f;
volatile float    g_hx3_weight_candidate_g = 0.0f;
volatile float    g_hx3_weight_display_g = 0.0f;
volatile float    g_hx3_weight_g = 0.0f;

volatile uint8_t  g_hx3_stable = 0;
volatile uint8_t  g_hx3_stable_count = 0;

volatile uint8_t  g_hx3_tare_request = 0;
volatile uint8_t  g_hx3_calibrate_request = 0;
volatile float    g_hx3_known_weight_g = 100.0f;
volatile int32_t  g_hx3_calibration_net = 0;

/* HX4 */
volatile uint8_t  g_hx4_dout_level = 0;
volatile uint8_t  g_hx4_sck_level = 0;
volatile uint32_t g_hx4_ready_count = 0;
volatile uint32_t g_hx4_timeout_count = 0;
volatile uint32_t g_hx4_error = 0;
volatile int32_t  g_hx4_raw = 0;
volatile int32_t  g_hx4_zero = 0;
volatile int32_t  g_hx4_net = 0;

volatile float    g_hx4_scale_counts_per_g = HX4_SCALE_DEFAULT;
volatile float    g_hx4_weight_inst_g = 0.0f;
volatile float    g_hx4_weight_filtered_g = 0.0f;
volatile float    g_hx4_weight_candidate_g = 0.0f;
volatile float    g_hx4_weight_display_g = 0.0f;
volatile float    g_hx4_weight_g = 0.0f;

volatile uint8_t  g_hx4_stable = 0;
volatile uint8_t  g_hx4_stable_count = 0;

volatile uint8_t  g_hx4_tare_request = 0;
volatile uint8_t  g_hx4_calibrate_request = 0;
volatile float    g_hx4_known_weight_g = 100.0f;
volatile int32_t  g_hx4_calibration_net = 0;

/* =========================
 * Function declarations
 * ========================= */
static void adc_init_once(void);
void adc_read_all_temperatures(void);
void hx711_process_all_channels(void);
void temp_thread_start(void);
void hx711_thread_start(void);
void uart_thread_start(void);
static void update_one_pt100(uint16_t raw,
                             volatile float * p_ratio,
                             volatile float * p_res_ohm,
                             volatile float * p_temp_c);

static void update_temperature_display(volatile float * p_temp_c,
                                       volatile float * p_filtered_c,
                                       volatile int32_t * p_display_c,
                                       volatile uint8_t * p_valid,
                                       volatile uint8_t * p_initialized);

static void hx711_sck_write(bsp_io_port_pin_t sck_pin, bsp_io_level_t level);
static void hx711_sck_low(bsp_io_port_pin_t sck_pin);
static void hx711_sck_high(bsp_io_port_pin_t sck_pin);
static bsp_io_level_t hx711_dout_read(bsp_io_port_pin_t dout_pin, volatile uint8_t * p_dout_level);
static void hx711_update_sck_level(bsp_io_port_pin_t sck_pin, volatile uint8_t * p_sck_level);

static int hx711_wait_ready(bsp_io_port_pin_t dout_pin,
                            bsp_io_port_pin_t sck_pin,
                            volatile uint8_t * p_dout_level,
                            volatile uint8_t * p_sck_level,
                            volatile uint32_t * p_ready_count,
                            volatile uint32_t * p_timeout_count,
                            volatile uint32_t * p_error);

static int32_t hx711_read_raw_once(bsp_io_port_pin_t dout_pin,
                                   bsp_io_port_pin_t sck_pin,
                                   volatile uint8_t * p_dout_level,
                                   volatile uint8_t * p_sck_level,
                                   volatile uint32_t * p_ready_count,
                                   volatile uint32_t * p_timeout_count,
                                   volatile uint32_t * p_error);

static int32_t hx711_read_average(bsp_io_port_pin_t dout_pin,
                                  bsp_io_port_pin_t sck_pin,
                                  volatile uint8_t * p_dout_level,
                                  volatile uint8_t * p_sck_level,
                                  volatile uint32_t * p_ready_count,
                                  volatile uint32_t * p_timeout_count,
                                  volatile uint32_t * p_error,
                                  uint8_t times);

static void hx711_process_channel(bsp_io_port_pin_t dout_pin,
                                  bsp_io_port_pin_t sck_pin,
                                  volatile uint8_t * p_dout_level,
                                  volatile uint8_t * p_sck_level,
                                  volatile uint32_t * p_ready_count,
                                  volatile uint32_t * p_timeout_count,
                                  volatile uint32_t * p_error,
                                  volatile int32_t * p_raw,
                                  volatile int32_t * p_zero,
                                  volatile int32_t * p_net,
                                  volatile float * p_scale_counts_per_g,
                                  volatile float * p_weight_inst_g,
                                  volatile float * p_weight_filtered_g,
                                  volatile float * p_weight_candidate_g,
                                  volatile float * p_weight_display_g,
                                  volatile float * p_weight_g,
                                  volatile uint8_t * p_stable,
                                  volatile uint8_t * p_stable_count,
                                  volatile uint8_t * p_tare_request,
                                  volatile uint8_t * p_calibrate_request,
                                  volatile float * p_known_weight_g,
                                  volatile int32_t * p_calibration_net);

void tare_all_hx711(void);
void hx711_process_all_channels(void)
{
    if (g_tare_all_request)
    {
        tare_all_hx711();
        g_tare_all_request = 0;
    }

    hx711_process_channel(HX1_DOUT_PIN, HX1_SCK_PIN,
                          &g_hx1_dout_level, &g_hx1_sck_level,
                          &g_hx1_ready_count, &g_hx1_timeout_count,
                          &g_hx1_error,
                          &g_hx1_raw, &g_hx1_zero, &g_hx1_net,
                          &g_hx1_scale_counts_per_g,
                          &g_hx1_weight_inst_g,
                          &g_hx1_weight_filtered_g,
                          &g_hx1_weight_candidate_g,
                          &g_hx1_weight_display_g,
                          &g_hx1_weight_g,
                          &g_hx1_stable,
                          &g_hx1_stable_count,
                          &g_hx1_tare_request,
                          &g_hx1_calibrate_request,
                          &g_hx1_known_weight_g,
                          &g_hx1_calibration_net);
    g_phase_hx1_count++;

    hx711_process_channel(HX2_DOUT_PIN, HX2_SCK_PIN,
                          &g_hx2_dout_level, &g_hx2_sck_level,
                          &g_hx2_ready_count, &g_hx2_timeout_count,
                          &g_hx2_error,
                          &g_hx2_raw, &g_hx2_zero, &g_hx2_net,
                          &g_hx2_scale_counts_per_g,
                          &g_hx2_weight_inst_g,
                          &g_hx2_weight_filtered_g,
                          &g_hx2_weight_candidate_g,
                          &g_hx2_weight_display_g,
                          &g_hx2_weight_g,
                          &g_hx2_stable,
                          &g_hx2_stable_count,
                          &g_hx2_tare_request,
                          &g_hx2_calibrate_request,
                          &g_hx2_known_weight_g,
                          &g_hx2_calibration_net);
    g_phase_hx2_count++;

    hx711_process_channel(HX3_DOUT_PIN, HX3_SCK_PIN,
                          &g_hx3_dout_level, &g_hx3_sck_level,
                          &g_hx3_ready_count, &g_hx3_timeout_count,
                          &g_hx3_error,
                          &g_hx3_raw, &g_hx3_zero, &g_hx3_net,
                          &g_hx3_scale_counts_per_g,
                          &g_hx3_weight_inst_g,
                          &g_hx3_weight_filtered_g,
                          &g_hx3_weight_candidate_g,
                          &g_hx3_weight_display_g,
                          &g_hx3_weight_g,
                          &g_hx3_stable,
                          &g_hx3_stable_count,
                          &g_hx3_tare_request,
                          &g_hx3_calibrate_request,
                          &g_hx3_known_weight_g,
                          &g_hx3_calibration_net);
    g_phase_hx3_count++;

    hx711_process_channel(HX4_DOUT_PIN, HX4_SCK_PIN,
                          &g_hx4_dout_level, &g_hx4_sck_level,
                          &g_hx4_ready_count, &g_hx4_timeout_count,
                          &g_hx4_error,
                          &g_hx4_raw, &g_hx4_zero, &g_hx4_net,
                          &g_hx4_scale_counts_per_g,
                          &g_hx4_weight_inst_g,
                          &g_hx4_weight_filtered_g,
                          &g_hx4_weight_candidate_g,
                          &g_hx4_weight_display_g,
                          &g_hx4_weight_g,
                          &g_hx4_stable,
                          &g_hx4_stable_count,
                          &g_hx4_tare_request,
                          &g_hx4_calibrate_request,
                          &g_hx4_known_weight_g,
                          &g_hx4_calibration_net);
    g_phase_hx4_count++;
    g_phase_hx711_count++;
}
static void load_default_calibration(void);

static void reset_weight_display(volatile float * p_inst,
                                 volatile float * p_filtered,
                                 volatile float * p_candidate,
                                 volatile float * p_display,
                                 volatile float * p_weight_g,
                                 volatile uint8_t * p_stable,
                                 volatile uint8_t * p_stable_count);

static void update_weight_display(volatile int32_t * p_net,
                                  volatile float * p_scale_counts_per_g,
                                  volatile float * p_inst,
                                  volatile float * p_filtered,
                                  volatile float * p_candidate,
                                  volatile float * p_display,
                                  volatile float * p_weight_g,
                                  volatile uint8_t * p_stable,
                                  volatile uint8_t * p_stable_count);

static void uart_init_once(void);
void uart_send_periodic(void);
static uint8_t build_stable_mask(void);
static uint8_t build_error_mask(void);
static void uart_rx_push_char(uint8_t data);
static int uart_cmd_is_start(const char * p_cmd);

static float abs_float(float x);
static float clamp_float(float x, float min_value, float max_value);
static float round_to_gram(float x);
static int32_t round_to_int32(float x);

/* =========================
 * main entry
 * ========================= */
void hal_entry(void)
{
    adc_init_once();

    uart_init_once();

    load_default_calibration();

    hx711_sck_low(HX1_SCK_PIN);
    hx711_sck_low(HX2_SCK_PIN);
    hx711_sck_low(HX3_SCK_PIN);
    hx711_sck_low(HX4_SCK_PIN);

    R_BSP_SoftwareDelay(500, BSP_DELAY_UNITS_MILLISECONDS);

    /* Wait for $CMD,START before tare and sampling. */

    temp_thread_start();
    hx711_thread_start();
    uart_thread_start();

    while (1)
    {
        g_loop_count++;


        g_phase_delay_count++;
        rt_thread_mdelay(100);
    }
}

/* =========================
 * 固化校准参数加载
 * ========================= */
static void load_default_calibration(void)
{
    g_hx1_scale_counts_per_g = HX1_SCALE_DEFAULT;
    g_hx2_scale_counts_per_g = HX2_SCALE_DEFAULT;
    g_hx3_scale_counts_per_g = HX3_SCALE_DEFAULT;
    g_hx4_scale_counts_per_g = HX4_SCALE_DEFAULT;
}

/* =========================
 * ADC initialization
 * ========================= */
static void adc_init_once(void)
{
    fsp_err_t err;

    err = g_adc0.p_api->open(g_adc0.p_ctrl, g_adc0.p_cfg);
    if (FSP_SUCCESS != err)
    {
        g_adc_error_count++;
        while (1)
        {
        }
    }

    err = g_adc0.p_api->scanCfg(g_adc0.p_ctrl, g_adc0.p_channel_cfg);
    if (FSP_SUCCESS != err)
    {
        g_adc_error_count++;
        while (1)
        {
        }
    }
}

/* =========================
 * Read 3 PT100 channels
 * ========================= */
void adc_read_all_temperatures(void)
{
    fsp_err_t err;
    adc_status_t status;

    err = g_adc0.p_api->scanStart(g_adc0.p_ctrl);
    if (FSP_SUCCESS != err)
    {
        g_adc_error_count++;
        return;
    }

    do
    {
        err = g_adc0.p_api->scanStatusGet(g_adc0.p_ctrl, &status);
        if (FSP_SUCCESS != err)
        {
            g_adc_error_count++;
            return;
        }
    } while (ADC_STATE_SCAN_IN_PROGRESS == status.state);

    /*
     * PT100_1 -> AN001 -> ADC_CHANNEL_1
     * PT100_3 -> AN002 -> ADC_CHANNEL_2
     * PT100_2 -> AN003 -> ADC_CHANNEL_3
     */
    err = g_adc0.p_api->read(g_adc0.p_ctrl, ADC_CHANNEL_1, (uint16_t *) &g_temp1_raw);
    if (FSP_SUCCESS != err)
    {
        g_adc_error_count++;
    }

    err = g_adc0.p_api->read(g_adc0.p_ctrl, ADC_CHANNEL_3, (uint16_t *) &g_temp2_raw);
    if (FSP_SUCCESS != err)
    {
        g_adc_error_count++;
    }

    err = g_adc0.p_api->read(g_adc0.p_ctrl, ADC_CHANNEL_2, (uint16_t *) &g_temp3_raw);
    if (FSP_SUCCESS != err)
    {
        g_adc_error_count++;
    }

    update_one_pt100(g_temp1_raw, &g_temp1_ratio, &g_temp1_res_ohm, &g_temp1_c);
    update_one_pt100(g_temp2_raw, &g_temp2_ratio, &g_temp2_res_ohm, &g_temp2_c);
    update_one_pt100(g_temp3_raw, &g_temp3_ratio, &g_temp3_res_ohm, &g_temp3_c);

    update_temperature_display(&g_temp1_c,
                               &g_temp1_filtered_c,
                               &g_temp1_display_c,
                               &g_temp1_valid,
                               &g_temp1_filter_initialized);

    update_temperature_display(&g_temp2_c,
                               &g_temp2_filtered_c,
                               &g_temp2_display_c,
                               &g_temp2_valid,
                               &g_temp2_filter_initialized);

    update_temperature_display(&g_temp3_c,
                               &g_temp3_filtered_c,
                               &g_temp3_display_c,
                               &g_temp3_valid,
                               &g_temp3_filter_initialized);
}

/* =========================
 * PT100 calculation
 * ========================= */
static void update_one_pt100(uint16_t raw,
                             volatile float * p_ratio,
                             volatile float * p_res_ohm,
                             volatile float * p_temp_c)
{
    float ratio;
    float resistance;
    float temp_c;

    ratio = ((float) raw) / ADC_FULL_SCALE;

    if (ratio <= 0.0001f)
    {
        resistance = 0.0f;
        temp_c = -999.0f;
    }
    else if (ratio >= 0.9999f)
    {
        resistance = 999999.0f;
        temp_c = 999.0f;
    }
    else
    {
        resistance = PT100_REF_RESISTOR_OHM * ratio / (1.0f - ratio);
        temp_c = (resistance - PT100_R0_OHM) / PT100_ALPHA_OHM_PER_C;
    }

    *p_ratio = ratio;
    *p_res_ohm = resistance;
    *p_temp_c = temp_c;
}

/* =========================
 * Temperature display filter
 * ========================= */
static void update_temperature_display(volatile float * p_temp_c,
                                       volatile float * p_filtered_c,
                                       volatile int32_t * p_display_c,
                                       volatile uint8_t * p_valid,
                                       volatile uint8_t * p_initialized)
{
    float temp;
    float filtered;

    temp = *p_temp_c;

    if ((temp < TEMP_MIN_DISPLAY_C) || (temp > TEMP_MAX_DISPLAY_C))
    {
        *p_valid = 0U;
        return;
    }

    *p_valid = 1U;

    temp = clamp_float(temp, TEMP_MIN_DISPLAY_C, TEMP_MAX_DISPLAY_C);

    if (!(*p_initialized))
    {
        filtered = temp;
        *p_initialized = 1U;
    }
    else
    {
        if (abs_float(temp - *p_filtered_c) > TEMP_JUMP_RESET_C)
        {
            filtered = temp;
        }
        else
        {
            filtered = (*p_filtered_c) + TEMP_FILTER_ALPHA * (temp - (*p_filtered_c));
        }
    }

    filtered = clamp_float(filtered, TEMP_MIN_DISPLAY_C, TEMP_MAX_DISPLAY_C);

    *p_filtered_c = filtered;
    *p_display_c = round_to_int32(filtered);
}

/* =========================
 * HX711 low-level functions
 * ========================= */
static void hx711_sck_write(bsp_io_port_pin_t sck_pin, bsp_io_level_t level)
{
    R_IOPORT_PinWrite(&g_ioport_ctrl, sck_pin, level);
}

static void hx711_sck_low(bsp_io_port_pin_t sck_pin)
{
    hx711_sck_write(sck_pin, BSP_IO_LEVEL_LOW);
}

static void hx711_sck_high(bsp_io_port_pin_t sck_pin)
{
    hx711_sck_write(sck_pin, BSP_IO_LEVEL_HIGH);
}

static bsp_io_level_t hx711_dout_read(bsp_io_port_pin_t dout_pin, volatile uint8_t * p_dout_level)
{
    bsp_io_level_t level = BSP_IO_LEVEL_HIGH;

    R_IOPORT_PinRead(&g_ioport_ctrl, dout_pin, &level);

    *p_dout_level = (level == BSP_IO_LEVEL_HIGH) ? 1U : 0U;

    return level;
}

static void hx711_update_sck_level(bsp_io_port_pin_t sck_pin, volatile uint8_t * p_sck_level)
{
    bsp_io_level_t level = BSP_IO_LEVEL_LOW;

    R_IOPORT_PinRead(&g_ioport_ctrl, sck_pin, &level);

    *p_sck_level = (level == BSP_IO_LEVEL_HIGH) ? 1U : 0U;
}

static int hx711_wait_ready(bsp_io_port_pin_t dout_pin,
                            bsp_io_port_pin_t sck_pin,
                            volatile uint8_t * p_dout_level,
                            volatile uint8_t * p_sck_level,
                            volatile uint32_t * p_ready_count,
                            volatile uint32_t * p_timeout_count,
                            volatile uint32_t * p_error)
{
    uint32_t timeout_ms = HX711_READY_TIMEOUT_MS;

    while (timeout_ms--)
    {
        hx711_sck_low(sck_pin);
        hx711_update_sck_level(sck_pin, p_sck_level);

        if (BSP_IO_LEVEL_LOW == hx711_dout_read(dout_pin, p_dout_level))
        {
            (*p_ready_count)++;
            *p_error = 0;
            return 0;
        }

        R_BSP_SoftwareDelay(1, BSP_DELAY_UNITS_MILLISECONDS);
    }

    (*p_timeout_count)++;
    *p_error = 1;
    return -1;
}

static int32_t hx711_read_raw_once(bsp_io_port_pin_t dout_pin,
                                   bsp_io_port_pin_t sck_pin,
                                   volatile uint8_t * p_dout_level,
                                   volatile uint8_t * p_sck_level,
                                   volatile uint32_t * p_ready_count,
                                   volatile uint32_t * p_timeout_count,
                                   volatile uint32_t * p_error)
{
    uint32_t data = 0;

    if (0 != hx711_wait_ready(dout_pin, sck_pin,
                              p_dout_level, p_sck_level,
                              p_ready_count, p_timeout_count,
                              p_error))
    {
        return 0;
    }

    for (uint8_t i = 0; i < 24; i++)
    {
        hx711_sck_high(sck_pin);
        R_BSP_SoftwareDelay(1, BSP_DELAY_UNITS_MICROSECONDS);

        data <<= 1;

        if (BSP_IO_LEVEL_HIGH == hx711_dout_read(dout_pin, p_dout_level))
        {
            data |= 1U;
        }

        hx711_sck_low(sck_pin);
        R_BSP_SoftwareDelay(1, BSP_DELAY_UNITS_MICROSECONDS);
    }

    /*
     * 第25个脉冲：
     * 选择 A 通道，增益 128
     */
    hx711_sck_high(sck_pin);
    R_BSP_SoftwareDelay(1, BSP_DELAY_UNITS_MICROSECONDS);
    hx711_sck_low(sck_pin);
    R_BSP_SoftwareDelay(1, BSP_DELAY_UNITS_MICROSECONDS);

    hx711_update_sck_level(sck_pin, p_sck_level);

    /*
     * 24-bit 二进制补码符号扩展到 int32_t
     */
    if (data & 0x800000UL)
    {
        data |= 0xFF000000UL;
    }

    *p_error = 0;
    return (int32_t) data;
}

static int32_t hx711_read_average(bsp_io_port_pin_t dout_pin,
                                  bsp_io_port_pin_t sck_pin,
                                  volatile uint8_t * p_dout_level,
                                  volatile uint8_t * p_sck_level,
                                  volatile uint32_t * p_ready_count,
                                  volatile uint32_t * p_timeout_count,
                                  volatile uint32_t * p_error,
                                  uint8_t times)
{
    int64_t sum = 0;
    uint8_t valid_count = 0;

    for (uint8_t i = 0; i < times; i++)
    {
        int32_t value = hx711_read_raw_once(dout_pin, sck_pin,
                                            p_dout_level, p_sck_level,
                                            p_ready_count, p_timeout_count,
                                            p_error);

        if (*p_error == 0)
        {
            sum += value;
            valid_count++;
        }

        R_BSP_SoftwareDelay(5, BSP_DELAY_UNITS_MILLISECONDS);
    }

    if (valid_count == 0)
    {
        return 0;
    }

    return (int32_t) (sum / valid_count);
}

static void hx711_process_channel(bsp_io_port_pin_t dout_pin,
                                  bsp_io_port_pin_t sck_pin,
                                  volatile uint8_t * p_dout_level,
                                  volatile uint8_t * p_sck_level,
                                  volatile uint32_t * p_ready_count,
                                  volatile uint32_t * p_timeout_count,
                                  volatile uint32_t * p_error,
                                  volatile int32_t * p_raw,
                                  volatile int32_t * p_zero,
                                  volatile int32_t * p_net,
                                  volatile float * p_scale_counts_per_g,
                                  volatile float * p_weight_inst_g,
                                  volatile float * p_weight_filtered_g,
                                  volatile float * p_weight_candidate_g,
                                  volatile float * p_weight_display_g,
                                  volatile float * p_weight_g,
                                  volatile uint8_t * p_stable,
                                  volatile uint8_t * p_stable_count,
                                  volatile uint8_t * p_tare_request,
                                  volatile uint8_t * p_calibrate_request,
                                  volatile float * p_known_weight_g,
                                  volatile int32_t * p_calibration_net)
{
    hx711_sck_low(sck_pin);
    hx711_update_sck_level(sck_pin, p_sck_level);
    hx711_dout_read(dout_pin, p_dout_level);

    if (*p_tare_request)
    {
        *p_zero = hx711_read_average(dout_pin, sck_pin,
                                     p_dout_level, p_sck_level,
                                     p_ready_count, p_timeout_count,
                                     p_error, HX711_TARE_AVERAGE_TIMES);

        reset_weight_display(p_weight_inst_g,
                             p_weight_filtered_g,
                             p_weight_candidate_g,
                             p_weight_display_g,
                             p_weight_g,
                             p_stable,
                             p_stable_count);

        *p_tare_request = 0;
    }

    *p_raw = hx711_read_average(dout_pin, sck_pin,
                                p_dout_level, p_sck_level,
                                p_ready_count, p_timeout_count,
                                p_error, HX711_AVERAGE_TIMES);

    *p_net = *p_raw - *p_zero;

    if (*p_calibrate_request)
    {
        *p_calibration_net = *p_net;

        if ((*p_calibration_net > -1000) && (*p_calibration_net < 1000))
        {
            *p_error = 2;
        }
        else
        {
            *p_scale_counts_per_g = (float) (*p_calibration_net) / (*p_known_weight_g);
            *p_error = 0;

            reset_weight_display(p_weight_inst_g,
                                 p_weight_filtered_g,
                                 p_weight_candidate_g,
                                 p_weight_display_g,
                                 p_weight_g,
                                 p_stable,
                                 p_stable_count);
        }

        *p_calibrate_request = 0;
    }

    update_weight_display(p_net,
                          p_scale_counts_per_g,
                          p_weight_inst_g,
                          p_weight_filtered_g,
                          p_weight_candidate_g,
                          p_weight_display_g,
                          p_weight_g,
                          p_stable,
                          p_stable_count);
}

void tare_all_hx711(void)
{
    g_hx1_zero = hx711_read_average(HX1_DOUT_PIN, HX1_SCK_PIN,
                                    &g_hx1_dout_level, &g_hx1_sck_level,
                                    &g_hx1_ready_count, &g_hx1_timeout_count,
                                    &g_hx1_error, HX711_TARE_AVERAGE_TIMES);

    g_hx2_zero = hx711_read_average(HX2_DOUT_PIN, HX2_SCK_PIN,
                                    &g_hx2_dout_level, &g_hx2_sck_level,
                                    &g_hx2_ready_count, &g_hx2_timeout_count,
                                    &g_hx2_error, HX711_TARE_AVERAGE_TIMES);

    g_hx3_zero = hx711_read_average(HX3_DOUT_PIN, HX3_SCK_PIN,
                                    &g_hx3_dout_level, &g_hx3_sck_level,
                                    &g_hx3_ready_count, &g_hx3_timeout_count,
                                    &g_hx3_error, HX711_TARE_AVERAGE_TIMES);

    g_hx4_zero = hx711_read_average(HX4_DOUT_PIN, HX4_SCK_PIN,
                                    &g_hx4_dout_level, &g_hx4_sck_level,
                                    &g_hx4_ready_count, &g_hx4_timeout_count,
                                    &g_hx4_error, HX711_TARE_AVERAGE_TIMES);

    reset_weight_display(&g_hx1_weight_inst_g,
                         &g_hx1_weight_filtered_g,
                         &g_hx1_weight_candidate_g,
                         &g_hx1_weight_display_g,
                         &g_hx1_weight_g,
                         &g_hx1_stable,
                         &g_hx1_stable_count);

    reset_weight_display(&g_hx2_weight_inst_g,
                         &g_hx2_weight_filtered_g,
                         &g_hx2_weight_candidate_g,
                         &g_hx2_weight_display_g,
                         &g_hx2_weight_g,
                         &g_hx2_stable,
                         &g_hx2_stable_count);

    reset_weight_display(&g_hx3_weight_inst_g,
                         &g_hx3_weight_filtered_g,
                         &g_hx3_weight_candidate_g,
                         &g_hx3_weight_display_g,
                         &g_hx3_weight_g,
                         &g_hx3_stable,
                         &g_hx3_stable_count);

    reset_weight_display(&g_hx4_weight_inst_g,
                         &g_hx4_weight_filtered_g,
                         &g_hx4_weight_candidate_g,
                         &g_hx4_weight_display_g,
                         &g_hx4_weight_g,
                         &g_hx4_stable,
                         &g_hx4_stable_count);
}

/* =========================
 * Weight display filter
 * ========================= */
static void reset_weight_display(volatile float * p_inst,
                                 volatile float * p_filtered,
                                 volatile float * p_candidate,
                                 volatile float * p_display,
                                 volatile float * p_weight_g,
                                 volatile uint8_t * p_stable,
                                 volatile uint8_t * p_stable_count)
{
    *p_inst = 0.0f;
    *p_filtered = 0.0f;
    *p_candidate = 0.0f;
    *p_display = 0.0f;
    *p_weight_g = 0.0f;
    *p_stable = 1U;
    *p_stable_count = WEIGHT_STABLE_COUNT_TARGET;
}

static void update_weight_display(volatile int32_t * p_net,
                                  volatile float * p_scale_counts_per_g,
                                  volatile float * p_inst,
                                  volatile float * p_filtered,
                                  volatile float * p_candidate,
                                  volatile float * p_display,
                                  volatile float * p_weight_g,
                                  volatile uint8_t * p_stable,
                                  volatile uint8_t * p_stable_count)
{
    float scale;
    float inst;
    float filtered;
    float candidate;
    float diff_candidate;
    float diff_display;

    scale = *p_scale_counts_per_g;

    if (abs_float(scale) < SCALE_MIN_ABS)
    {
        inst = 0.0f;
    }
    else
    {
        inst = ((float) (*p_net)) / scale;
    }

    if (abs_float(inst) < WEIGHT_ZERO_DEADBAND_G)
    {
        inst = 0.0f;
    }

    inst = clamp_float(inst, WEIGHT_MIN_DISPLAY_G, WEIGHT_MAX_DISPLAY_G);

    *p_inst = inst;

    if (abs_float(inst - *p_filtered) > WEIGHT_JUMP_RESET_G)
    {
        filtered = inst;
    }
    else
    {
        filtered = (*p_filtered) + WEIGHT_FILTER_ALPHA * (inst - (*p_filtered));
    }

    if (abs_float(filtered) < WEIGHT_ZERO_DEADBAND_G)
    {
        filtered = 0.0f;
    }

    filtered = clamp_float(filtered, WEIGHT_MIN_DISPLAY_G, WEIGHT_MAX_DISPLAY_G);

    *p_filtered = filtered;

    candidate = round_to_gram(filtered);

    if (abs_float(candidate) < WEIGHT_ZERO_DEADBAND_G)
    {
        candidate = 0.0f;
    }

    candidate = clamp_float(candidate, WEIGHT_MIN_DISPLAY_G, WEIGHT_MAX_DISPLAY_G);

    diff_candidate = abs_float(candidate - (*p_candidate));
    diff_display   = abs_float(candidate - (*p_display));

    if (diff_display >= WEIGHT_FAST_UPDATE_G)
    {
        *p_candidate = candidate;
        *p_display = candidate;
        *p_weight_g = candidate;
        *p_stable = 0U;
        *p_stable_count = 0U;
        return;
    }

    if (diff_candidate <= WEIGHT_STABLE_THRESHOLD_G)
    {
        if (*p_stable_count < 250U)
        {
            (*p_stable_count)++;
        }
    }
    else
    {
        *p_candidate = candidate;
        *p_stable_count = 0U;
        *p_stable = 0U;
    }

    if (*p_stable_count >= WEIGHT_STABLE_COUNT_TARGET)
    {
        *p_stable = 1U;
        *p_display = *p_candidate;
    }
    else
    {
        *p_stable = 0U;
    }

    *p_weight_g = *p_display;
}

/* =========================
 * UART communication
 * ========================= */
static void uart_init_once(void)
{
    fsp_err_t err;

    err = g_uart0.p_api->open(g_uart0.p_ctrl, g_uart0.p_cfg);

    if (FSP_SUCCESS == err)
    {
        g_uart_opened = 1U;
        g_uart_tx_busy = 0U;
    }
    else
    {
        g_uart_opened = 0U;
        g_uart_error_count++;
    }
}

void uart0_callback(uart_callback_args_t * p_args)
{
    if (NULL == p_args)
    {
        return;
    }

    if (UART_EVENT_TX_COMPLETE == p_args->event)
    {
        g_uart_tx_busy = 0U;
        g_uart_tx_done_count++;
    }
    else if (UART_EVENT_RX_CHAR == p_args->event)
    {
        uart_rx_push_char((uint8_t) (p_args->data & 0xFFU));
    }
    else if ((UART_EVENT_ERR_OVERFLOW == p_args->event) ||
             (UART_EVENT_ERR_FRAMING == p_args->event) ||
             (UART_EVENT_ERR_PARITY == p_args->event) ||
             (UART_EVENT_BREAK_DETECT == p_args->event))
    {
        g_uart_tx_busy = 0U;
        g_uart_error_count++;
    }
}

static void uart_rx_push_char(uint8_t data)
{
    g_uart_rx_count++;

    if (0U != g_uart_rx_cmd_ready)
    {
        return;
    }

    if (g_uart_rx_cmd_len >= (UART_RX_CMD_BUFFER_SIZE - 1U))
    {
        g_uart_rx_cmd_len = 0U;
        g_uart_cmd_error_count++;
        return;
    }

    g_uart_rx_cmd_buf[g_uart_rx_cmd_len] = (char) data;
    g_uart_rx_cmd_len++;

    if ('\n' == (char) data)
    {
        g_uart_rx_cmd_buf[g_uart_rx_cmd_len] = '\0';
        g_uart_rx_cmd_ready = 1U;
    }
}

static int uart_cmd_is_start(const char * p_cmd)
{
    static const char expected[] = "$CMD,START\r\n";
    uint32_t i = 0U;

    while ('\0' != expected[i])
    {
        if (p_cmd[i] != expected[i])
        {
            return 0;
        }
        i++;
    }

    return ('\0' == p_cmd[i]);
}

void uart_process_rx_command(void)
{
    char cmd[UART_RX_CMD_BUFFER_SIZE];
    uint32_t len;
    uint32_t i;
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    if (0U == g_uart_rx_cmd_ready)
    {
        rt_hw_interrupt_enable(level);
        return;
    }

    len = g_uart_rx_cmd_len;
    if (len >= UART_RX_CMD_BUFFER_SIZE)
    {
        len = UART_RX_CMD_BUFFER_SIZE - 1U;
    }

    for (i = 0U; i < len; i++)
    {
        cmd[i] = g_uart_rx_cmd_buf[i];
    }
    cmd[len] = '\0';

    g_uart_rx_cmd_ready = 0U;
    g_uart_rx_cmd_len = 0U;
    rt_hw_interrupt_enable(level);

    if (uart_cmd_is_start(cmd))
    {
        g_uart_cmd_start_count++;
        g_plate_start_cmd_count++;
        g_plate_state = PLATE_STATE_TARING;
    }
    else
    {
        g_uart_cmd_error_count++;
    }
}

void uart_send_periodic(void)
{
    fsp_err_t err;
    int len;
    uint8_t stable_mask;
    uint8_t error_mask;

    if (!g_uart_opened)
    {
        return;
    }

    g_uart_loop_divider++;

    if (g_uart_loop_divider < UART_SEND_INTERVAL_LOOPS)
    {
        return;
    }

    g_uart_loop_divider = 0U;

    if (g_uart_tx_busy)
    {
        return;
    }

    stable_mask = build_stable_mask();
    error_mask = build_error_mask();

    /*
     * Frame format:
     * $HP,seq,t1,t2,t3,w1,w2,w3,w4,stable,error\r\n
     *
     * t1/t2/t3: integer Celsius
     * w1/w2/w3/w4: integer gram
     * stable/error: hex mask
     */
    len = snprintf(g_uart_tx_buf,
                   UART_TX_BUFFER_SIZE,
                   "$HP,%lu,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%02X,%02X\r\n",
                   (unsigned long) g_uart_seq,
                   (long) g_temp1_display_c,
                   (long) g_temp2_display_c,
                   (long) g_temp3_display_c,
                   (long) g_hx1_weight_display_g,
                   (long) g_hx2_weight_display_g,
                   (long) g_hx3_weight_display_g,
                   (long) g_hx4_weight_display_g,
                   (unsigned int) stable_mask,
                   (unsigned int) error_mask);

    if ((len <= 0) || (len >= (int) UART_TX_BUFFER_SIZE))
    {
        g_uart_error_count++;
        return;
    }

    g_uart_tx_busy = 1U;

    err = g_uart0.p_api->write(g_uart0.p_ctrl,
                               (uint8_t *) g_uart_tx_buf,
                               (uint32_t) len);

    if (FSP_SUCCESS == err)
    {
        g_uart_seq++;
        g_uart_send_count++;
    }
    else
    {
        g_uart_tx_busy = 0U;
        g_uart_error_count++;
    }
}

static uint8_t build_stable_mask(void)
{
    uint8_t mask = 0U;

    if (g_hx1_stable)   { mask |= 0x01U; }
    if (g_hx2_stable)   { mask |= 0x02U; }
    if (g_hx3_stable)   { mask |= 0x04U; }
    if (g_hx4_stable)   { mask |= 0x08U; }

    if (g_temp1_valid)  { mask |= 0x10U; }
    if (g_temp2_valid)  { mask |= 0x20U; }
    if (g_temp3_valid)  { mask |= 0x40U; }

    return mask;
}

static uint8_t build_error_mask(void)
{
    uint8_t mask = 0U;

    if (0U != g_hx1_error)        { mask |= 0x01U; }
    if (0U != g_hx2_error)        { mask |= 0x02U; }
    if (0U != g_hx3_error)        { mask |= 0x04U; }
    if (0U != g_hx4_error)        { mask |= 0x08U; }
    if (0U != g_adc_error_count)  { mask |= 0x10U; }
    if (0U != g_uart_error_count) { mask |= 0x20U; }

    return mask;
}

/* =========================
 * Utility functions
 * ========================= */
static float abs_float(float x)
{
    if (x >= 0.0f)
    {
        return x;
    }
    else
    {
        return -x;
    }
}

static float clamp_float(float x, float min_value, float max_value)
{
    if (x < min_value)
    {
        return min_value;
    }

    if (x > max_value)
    {
        return max_value;
    }

    return x;
}

static float round_to_gram(float x)
{
    if (x >= 0.0f)
    {
        return (float) ((int32_t) (x + 0.5f));
    }
    else
    {
        return (float) ((int32_t) (x - 0.5f));
    }
}

static int32_t round_to_int32(float x)
{
    if (x >= 0.0f)
    {
        return (int32_t) (x + 0.5f);
    }
    else
    {
        return (int32_t) (x - 0.5f);
    }
}