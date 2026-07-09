#include <rtthread.h>
#include "hal_data.h"
#include <rtdevice.h>
#include <board.h>
#include <stdlib.h>
#include <string.h>
#include "sensor.h"
#include <lcd_port.h>
#include "model.h"
#include "pmu_ethosu.h"

#include "yolo_rtthread.h"
#include "smart_plate_config.h"
#include "smart_plate_log_config.h"
#define DBG_TAG     "main"
#define DBG_LVL     DBG_INFO
#include "rtdbg.h"
#include "tjc/tjc.h"
#include "smart_plate/smart_plate_ui.h"
#include "smart_plate/smart_plate_state.h"
#define LED_PIN     BSP_IO_PORT_00_PIN_12
#define CAM_WIDTH   640
#define CAM_HEIGHT  480
#define HAL_VERBOSE_DEBUG SMART_PLATE_AI_VERBOSE_LOG
#define MODEL_INPUT_STATS_DEBUG_ENABLE SMART_PLATE_AI_VERBOSE_LOG
#define MODEL_OUTPUT_STATS_DEBUG_ENABLE SMART_PLATE_AI_VERBOSE_LOG
#define YOLO_CLASS_TOTAL_DEBUG_ENABLE SMART_PLATE_AI_VERBOSE_LOG
#define ENABLE_RPMSG_MASTER 0
#define TJC_SCREEN_THREAD_STACK_SIZE 4096
#define TJC_SCREEN_THREAD_PRIORITY   9
#define TJC_SCREEN_THREAD_TICK       10
#define TJC_START_RX_THREAD_STACK_SIZE 2048
#define TJC_START_RX_THREAD_PRIORITY   11
#define TJC_START_RX_THREAD_TICK       10
#define TJC_FIXED_RICE_CLASS_ID      8
#define TJC_EMPTY_CLASS_ID           (-1)
#define TJC_DISPLAY_DEBUG_ENABLE     SMART_PLATE_TJC_VERBOSE_LOG
#define HP_UART5_THREAD_STACK_SIZE   2048
#define HP_UART5_THREAD_PRIORITY     12
#define HP_UART5_THREAD_TICK         10
#define HP_UART5_NAME                "uart5"
#define HP_UART5_DEBUG_ENABLE        SMART_PLATE_HP_VERBOSE_LOG
#define HP_LINE_MAX                  96
#define HP_CMD_START                 "$CMD,START\r\n"
#define HP_RICE_TEMP_C               41
#define HP_FOOD_STABLE_FRAMES        30U
#define HP_WEIGHT_IGNORE_DELTA_G     5
#define HP_WEIGHT_JUMP_DELTA_G       20
#define HP_TEMP_IGNORE_DELTA_C       1
#define HP_TEMP_JUMP_DELTA_C         3
#define HP_MID_DELTA_CONFIRM_COUNT   3
#define AI_COLLECT_WINDOW_MS         5000U
#define AI_COLLECT_IDLE_DELAY_MS     50U
#define AI_COLLECT_MIN_HITS          2U
#define AI_COLLECT_MIN_CONFIDENCE    30U
#define VISION_FAIL_TRIGGER_COUNT    1U
#define VISION_FAIL_BOX_COOLDOWN_MS  10000U
#define FOOD_KCAL_PER_100_BROCCOLI              35
#define FOOD_KCAL_PER_100_EGGPLANT              100
#define FOOD_KCAL_PER_100_SHREDDED_PORK_GARLIC 111
#define FOOD_KCAL_PER_100_SHREDDED_CABBAGE      76
#define FOOD_KCAL_PER_100_MAPO_TOFU             126
#define FOOD_KCAL_PER_100_SHREDDED_POTATO       120
#define FOOD_KCAL_PER_100_BEAN_SPROUTS          35
#define FOOD_KCAL_PER_100_TOMATO_EGGS           161
#define FOOD_KCAL_PER_100_RICE                  130
#define FOOD_KCAL_PER_100_SHREDDED_PORK_ONION   100
#define FOOD_KCAL_PER_100_BRAISED_EGG           150
#define ROI_SLOT_COUNT                           4
#define ROI_SLOT_EDGE_DEAD_ZONE                  8
#define ROI_COLOR_SLOT0                          0x07FFU /* cyan */
#define ROI_COLOR_SLOT1                          0xFFE0U /* yellow */
#define ROI_COLOR_SLOT2                          0xF81FU /* magenta */
#define ROI_COLOR_SLOT3                          0xFFFFU /* white */
#define ROI_COLOR_DETECTION                      0x07E0U /* green */
#define ROI_COLOR_CENTER                         0xF800U /* red */
#define WIFI_INIT_WAIT_BEFORE_APP_MS             0U
#define CAMERA_AI_FRAME_DELAY_MS                 0U
extern int GetLastModelInvokeRet(void);
extern int whd_port_get_init_state(void);
#define LED_PIN_0    BSP_IO_PORT_00_PIN_12 /* Onboard LED pins */
static volatile bool led_status = false;
#if ENABLE_RPMSG_MASTER
extern int rp_master(void);
#endif

extern sensor_t sensor;
static uint8_t g_image_rgb565_sdram_buffer[CAM_WIDTH * CAM_HEIGHT * 2] BSP_PLACE_IN_SECTION(".ospi1_cs0_noinit") BSP_ALIGN_VARIABLE(8);

static const char *g_class_names[CLASS_NUM] = {
  "broccoli",
  "eggplant",
  "shredded_pork_garlic",
  "shredded_cabbage",
  "mapo_tofu",
  "shredded_potato",
  "bean_sprouts",
  "tomato_scrambled_eggs",
  "rice",
  "shredded_pork_onion",
  "braised_egg",
};

typedef struct
{
    int16_t x1;
    int16_t y1;
    int16_t x2;
    int16_t y2;
    uint16_t color;
    uint8_t hx_channel;
    uint8_t temp_channel;
    int8_t fixed_temp_c;
} tray_slot_roi_t;

/*
 * LCD-space calibration values. Slot order is fixed:
 * 0=top-left long, 1=top-right, 2=bottom-left, 3=bottom-middle.
 * Bottom-right is the tray display and intentionally has no ROI.
 */
static const tray_slot_roi_t g_tray_slot_rois[ROI_SLOT_COUNT] = {
    {  0,   0, 319, 399, ROI_COLOR_SLOT0, 4, 0, 42},
    {320,   0, 479, 399, ROI_COLOR_SLOT1, 3, 3, -1},
    {  0, 400, 159, 799, ROI_COLOR_SLOT2, 2, 1, -1},
    {160, 400, 319, 799, ROI_COLOR_SLOT3, 1, 2, -1},
};

static const int g_food_kcal_per_100g[CLASS_NUM] = {
  FOOD_KCAL_PER_100_BROCCOLI,
  FOOD_KCAL_PER_100_EGGPLANT,
  FOOD_KCAL_PER_100_SHREDDED_PORK_GARLIC,
  FOOD_KCAL_PER_100_SHREDDED_CABBAGE,
  FOOD_KCAL_PER_100_MAPO_TOFU,
  FOOD_KCAL_PER_100_SHREDDED_POTATO,
  FOOD_KCAL_PER_100_BEAN_SPROUTS,
  FOOD_KCAL_PER_100_TOMATO_EGGS,
  FOOD_KCAL_PER_100_RICE,
  FOOD_KCAL_PER_100_SHREDDED_PORK_ONION,
  FOOD_KCAL_PER_100_BRAISED_EGG,
};

static const char *g_tjc_class_names_zh[CLASS_NUM] = {
  "\xCE\xF7\xC0\xBC\xBB\xA8",          /* xi lan hua */
  "\xC7\xD1\xD7\xD3",                  /* qie zi */
  "\xCB\xE2\xCC\xA6\xC8\xE2\xCB\xBF",  /* suan tai rou si */
  "\xB0\xFC\xB2\xCB",                  /* bao cai */
  "\xC2\xE9\xC6\xC5\xB6\xB9\xB8\xAF",  /* ma po dou fu */
  "\xCD\xC1\xB6\xB9\xCB\xBF",          /* tu dou si */
  "\xB6\xB9\xD1\xBF",                  /* dou ya */
  "\xB7\xAC\xC7\xD1\xB3\xB4\xB5\xB0",  /* fan qie chao dan */
  "\xC3\xD7\xB7\xB9",                  /* mi fan */
  "\xD1\xF3\xB4\xD0\xC8\xE2\xCB\xBF",  /* yang cong rou si */
  "\xC2\xB1\xB5\xB0",                  /* lu dan */
};

static int tray_slot_from_center(int32_t cx, int32_t cy);
static void wait_wifi_before_camera_ai(void);
static int hp_refresh_sensor_cache(void);
static int smart_plate_apply_hp_sensor_sample(smart_plate_slot_sample_t slots[SMART_PLATE_SLOT_NUM],
                                              const int slot_classes[SMART_PLATE_SLOT_NUM]);
static rt_err_t tjc_post_ui_action(smart_plate_action_t action);

typedef struct
{
    char name[32];
    int weight_g;
    int temp_c;
    int kcal;
} screen_food_info_t;

typedef struct
{
    uint32_t frame;
    int count;
    screen_food_info_t foods[TJC_MAX_FOOD_NUM];
} tjc_screen_msg_t;

typedef struct
{
    uint32_t seq;
    int temp_c[3];
    int weight_g[4];
    uint8_t stable_mask;
    uint8_t error_mask;
    uint8_t valid;
    uint32_t update_count;
} hp_latest_t;

typedef enum
{
    AI_COLLECT_IDLE = 0,
    AI_COLLECT_COLLECTING,
} ai_collect_state_t;

typedef struct
{
    ai_collect_state_t state;
    int sample_id;
    rt_tick_t start_tick;
    uint32_t frame_count;
    uint8_t hits[SMART_PLATE_SLOT_NUM][CLASS_NUM];
    uint8_t best_confidence[SMART_PLATE_SLOT_NUM][CLASS_NUM];
} ai_collect_context_t;

static rt_sem_t g_tjc_screen_sem = RT_NULL;
static rt_sem_t g_tjc_action_sem = RT_NULL;
static rt_mutex_t g_tjc_action_mutex = RT_NULL;
static smart_plate_action_t g_tjc_action_type = SMART_PLATE_ACTION_NONE;
static uint8_t g_tjc_action_pending = 0U;
static volatile int g_tjc_screen_ready = 0;
static volatile int g_tjc_latest_valid = 0;
static tjc_screen_msg_t g_tjc_latest_msg;
static hp_latest_t g_hp_latest;
static rt_device_t g_hp_uart5_device = RT_NULL;
static rt_mutex_t g_hp_uart5_tx_mutex = RT_NULL;
static int g_hp_last_good_weight_g[4];
static int g_hp_last_good_temp_c[3];
static uint8_t g_hp_last_good_weight_valid[4];
static uint8_t g_hp_last_good_temp_valid[3];
static tjc_screen_msg_t g_tjc_last_display_msg;
static uint8_t g_tjc_last_display_valid = 0U;
static uint8_t g_tjc_weight_mid_count[TJC_MAX_FOOD_NUM];
static uint8_t g_tjc_temp_mid_count[TJC_MAX_FOOD_NUM];
static uint32_t g_tjc_last_food_change_frame = 0U;
static uint32_t g_tjc_latest_ai_frame = 0U;
static uint8_t g_tjc_collect_complete = 0U;
static int g_tjc_food_result_confidence[TJC_MAX_FOOD_NUM];
static ai_collect_context_t g_ai_collect_ctx;
static uint8_t g_vision_fail_count = 0U;
static rt_tick_t g_vision_fail_last_box_tick = 0;
static int g_tjc_food_result_classes[TJC_MAX_FOOD_NUM] = {
    TJC_EMPTY_CLASS_ID,
    TJC_EMPTY_CLASS_ID,
    TJC_EMPTY_CLASS_ID,
    TJC_EMPTY_CLASS_ID,
};

static const char *get_tjc_class_name(int cls)
{
    if (cls >= 0 && cls < CLASS_NUM)
    {
        return g_tjc_class_names_zh[cls];
    }

    return "未知";
}

static void wait_wifi_before_camera_ai(void)
{
    uint32_t waited_ms = 0;

#if WIFI_INIT_WAIT_BEFORE_APP_MS == 0U
    return;
#endif

    while (waited_ms < WIFI_INIT_WAIT_BEFORE_APP_MS)
    {
        int state = whd_port_get_init_state();

        if (state > 0)
        {
            return;
        }

        if (state < 0)
        {
            return;
        }

        rt_thread_mdelay(100);
        waited_ms += 100U;
    }
}

static void tjc_food_result_clear(void)
{
    rt_enter_critical();
    for (int i = 0; i < TJC_MAX_FOOD_NUM; ++i)
    {
        g_tjc_food_result_classes[i] = TJC_EMPTY_CLASS_ID;
        g_tjc_food_result_confidence[i] = 0;
    }
    g_tjc_collect_complete = 0U;
    g_tjc_last_food_change_frame = g_tjc_latest_ai_frame;
    rt_exit_critical();
}

static int tjc_food_result_count(void)
{
    int count = 0;

    for (int i = 0; i < TJC_MAX_FOOD_NUM; ++i)
    {
        if (g_tjc_food_result_classes[i] != TJC_EMPTY_CLASS_ID)
        {
            count = i + 1;
        }
    }

    return count;
}

static int tjc_food_result_has_non_rice(void)
{
    for (int i = 0; i < TJC_MAX_FOOD_NUM; ++i)
    {
        if (g_tjc_food_result_classes[i] != TJC_EMPTY_CLASS_ID)
        {
            return 1;
        }
    }

    return 0;
}

static int abs_int(int value)
{
    return (value < 0) ? -value : value;
}

static int calc_food_kcal(int cls, int weight_g)
{
    if (cls < 0 || cls >= CLASS_NUM || weight_g <= 0)
    {
        return 0;
    }

    return (weight_g * g_food_kcal_per_100g[cls] + 50) / 100;
}

static void smart_plate_fill_base_class_ids(int classes[SMART_PLATE_SLOT_NUM])
{
    classes[0] = 8; /* rice */
    classes[1] = 5; /* shredded_potato */
    classes[2] = 9; /* shredded_pork_onion */
    classes[3] = 6; /* bean_sprouts */
}

int smart_plate_try_store_live_sample(uint32_t timeout_ms)
{
    smart_plate_slot_sample_t slots[SMART_PLATE_SLOT_NUM];
    int classes[SMART_PLATE_SLOT_NUM];
    int confidences[SMART_PLATE_SLOT_NUM];
    int slot_classes[SMART_PLATE_SLOT_NUM];
    int detected_count = 0;
    int sensor_count = 0;
    int hp_ready = 0;
    uint32_t waited_ms = 0U;

    smart_plate_fill_base_class_ids(slot_classes);
    tjc_food_result_clear();

    while (waited_ms < timeout_ms)
    {
        int complete;

        rt_enter_critical();
        detected_count = tjc_food_result_count();
        complete = g_tjc_collect_complete ? 1 : 0;
        rt_exit_critical();

        hp_ready = hp_refresh_sensor_cache();
        if (detected_count > 0 && complete && hp_ready)
        {
            break;
        }

        rt_thread_mdelay(100);
        waited_ms += 100U;
    }

    hp_ready = hp_refresh_sensor_cache();

    rt_enter_critical();
    detected_count = tjc_food_result_count();
    for (int i = 0; i < SMART_PLATE_SLOT_NUM; ++i)
    {
        classes[i] = g_tjc_food_result_classes[i];
        confidences[i] = g_tjc_food_result_confidence[i];
    }
    rt_exit_critical();

    memset(slots, 0, sizeof(slots));
    for (int slot = 0; slot < SMART_PLATE_SLOT_NUM; ++slot)
    {
        const int cls = classes[slot];

        if (cls >= 0 && cls < CLASS_NUM)
        {
            slots[slot].valid = 1;
            slot_classes[slot] = cls;
            rt_strncpy(slots[slot].food_name_gbk,
                       get_tjc_class_name(cls),
                       sizeof(slots[slot].food_name_gbk) - 1U);
            rt_strncpy(slots[slot].food_name_utf8,
                       g_class_names[cls],
                       sizeof(slots[slot].food_name_utf8) - 1U);
            slots[slot].confidence = confidences[slot];
        }
    }

    if (hp_ready)
    {
        sensor_count = smart_plate_apply_hp_sensor_sample(slots, slot_classes);
    }

    if (detected_count <= 0)
    {
        rt_kprintf("live sample timeout: no stable food\n");
        return -RT_ETIMEOUT;
    }

    if (sensor_count <= 0)
    {
        rt_kprintf("live sample rejected: no valid weight/temp data\n");
        return -RT_ERROR;
    }

    smart_plate_state_handle_start_samples(slots);
    rt_kprintf("live sample stored: ai_slots=%d sensor_values=%d\n", detected_count, sensor_count);
    return detected_count + sensor_count;
}

int smart_plate_try_store_ai_sample(uint32_t timeout_ms)
{
    return smart_plate_try_store_live_sample(timeout_ms);
}

static int hp_weight_is_displayable(const hp_latest_t *hp, int hx_index)
{
    const uint8_t bit = (uint8_t)(1U << hx_index);

    return hp->valid &&
           ((hp->stable_mask & bit) != 0U) &&
           ((hp->error_mask & bit) == 0U);
}

static int hp_temp_is_displayable(const hp_latest_t *hp, int temp_index)
{
    const uint8_t valid_bit = (uint8_t)(1U << (temp_index + 4));
    const uint8_t adc_error_bit = (uint8_t)(1U << 4);

    return hp->valid &&
           ((hp->stable_mask & valid_bit) != 0U) &&
           ((hp->error_mask & adc_error_bit) == 0U);
}

static int tjc_display_hx_index_for_slot(int slot)
{
    if (slot < 0 || slot >= ROI_SLOT_COUNT)
    {
        return -1;
    }

    return (int)g_tray_slot_rois[slot].hx_channel - 1;
}

static int tjc_display_temp_index_for_slot(int slot)
{
    if (slot < 0 || slot >= ROI_SLOT_COUNT || g_tray_slot_rois[slot].fixed_temp_c >= 0)
    {
        return -1;
    }

    return (int)g_tray_slot_rois[slot].temp_channel - 1;
}

static int tjc_display_fixed_temp_for_slot(int slot)
{
    if (slot < 0 || slot >= ROI_SLOT_COUNT)
    {
        return -1;
    }

    return (int)g_tray_slot_rois[slot].fixed_temp_c;
}

static void hp_update_last_good_values(const hp_latest_t *hp)
{
    if (!hp->valid)
    {
        return;
    }

    for (int i = 0; i < 4; ++i)
    {
        if (hp_weight_is_displayable(hp, i))
        {
            g_hp_last_good_weight_g[i] = hp->weight_g[i];
            g_hp_last_good_weight_valid[i] = 1U;
        }
    }

    for (int i = 0; i < 3; ++i)
    {
        if (hp_temp_is_displayable(hp, i))
        {
            g_hp_last_good_temp_c[i] = hp->temp_c[i];
            g_hp_last_good_temp_valid[i] = 1U;
        }
    }
}

static int hp_has_display_data(void)
{
    for (int i = 0; i < 4; ++i)
    {
        if (g_hp_last_good_weight_valid[i])
        {
            return 1;
        }
    }

    for (int i = 0; i < 3; ++i)
    {
        if (g_hp_last_good_temp_valid[i])
        {
            return 1;
        }
    }

    return 0;
}

static int hp_cached_sensor_count_unlocked(void)
{
    int count = 0;

    for (int i = 0; i < 4; ++i)
    {
        if (g_hp_last_good_weight_valid[i])
        {
            ++count;
        }
    }

    for (int i = 0; i < 3; ++i)
    {
        if (g_hp_last_good_temp_valid[i])
        {
            ++count;
        }
    }

    return count;
}

static int hp_refresh_sensor_cache(void)
{
    hp_latest_t hp;
    int count;

    rt_enter_critical();
    hp = g_hp_latest;
    hp_update_last_good_values(&hp);
    count = hp_cached_sensor_count_unlocked();
    rt_exit_critical();

    return count;
}

static int smart_plate_apply_hp_sensor_sample(smart_plate_slot_sample_t slots[SMART_PLATE_SLOT_NUM],
                                              const int slot_classes[SMART_PLATE_SLOT_NUM])
{
    int count = 0;

    if (slots == RT_NULL || slot_classes == RT_NULL)
    {
        return 0;
    }

    rt_enter_critical();
    for (int slot = 0; slot < SMART_PLATE_SLOT_NUM; ++slot)
    {
        const int hx_index = tjc_display_hx_index_for_slot(slot);
        const int temp_index = tjc_display_temp_index_for_slot(slot);
        const int fixed_temp_c = tjc_display_fixed_temp_for_slot(slot);
        const int cls = slot_classes[slot];

        if (!slots[slot].valid)
        {
            continue;
        }

        if (hx_index >= 0 && hx_index < 4 && g_hp_last_good_weight_valid[hx_index])
        {
            slots[slot].weight_g = g_hp_last_good_weight_g[hx_index];
            ++count;
        }

        if (fixed_temp_c >= 0)
        {
            slots[slot].temp_c = fixed_temp_c;
        }
        else if (temp_index >= 0 && temp_index < 3 && g_hp_last_good_temp_valid[temp_index])
        {
            slots[slot].temp_c = g_hp_last_good_temp_c[temp_index];
            ++count;
        }

        slots[slot].kcal = calc_food_kcal(cls, slots[slot].weight_g);
    }
    rt_exit_critical();

    return count;
}

static uint32_t ai_collect_elapsed_ms(rt_tick_t now_tick, rt_tick_t start_tick)
{
    return (uint32_t)(((now_tick - start_tick) * 1000U) / RT_TICK_PER_SECOND);
}

static int ai_collect_is_collecting(void)
{
    int collecting;

    rt_enter_critical();
    collecting = (g_ai_collect_ctx.state == AI_COLLECT_COLLECTING) ? 1 : 0;
    rt_exit_critical();

    return collecting;
}

int smart_plate_request_ai_sample(int sample_id)
{
    if (sample_id < SMART_PLATE_SAMPLE_BEFORE || sample_id > SMART_PLATE_SAMPLE_AFTER)
    {
        return -RT_EINVAL;
    }

    rt_enter_critical();
    if (g_ai_collect_ctx.state == AI_COLLECT_COLLECTING)
    {
        rt_exit_critical();
        return -RT_EBUSY;
    }

    memset(&g_ai_collect_ctx, 0, sizeof(g_ai_collect_ctx));
    g_ai_collect_ctx.state = AI_COLLECT_COLLECTING;
    g_ai_collect_ctx.sample_id = sample_id;
    g_ai_collect_ctx.start_tick = rt_tick_get();
    rt_exit_critical();

    smart_plate_state_prepare_ai_sample(sample_id);
    tjc_food_result_clear();
    rt_kprintf("[AI] collect start sample=%d window=%u ms\n",
               sample_id,
               (unsigned int)AI_COLLECT_WINDOW_MS);
    return RT_EOK;
}

static void ai_collect_add_detections(const det_box_t *boxes, int32_t out_n)
{
    if (boxes == RT_NULL || out_n <= 0)
    {
        return;
    }

    rt_enter_critical();
    if (g_ai_collect_ctx.state != AI_COLLECT_COLLECTING)
    {
        rt_exit_critical();
        return;
    }

    for (int32_t i = 0; i < out_n; ++i)
    {
        const int cls = (int)boxes[i].cls;
        const int32_t cx = (boxes[i].x1 + boxes[i].x2) / 2;
        const int32_t cy = (boxes[i].y1 + boxes[i].y2) / 2;
        const int slot = tray_slot_from_center(cx, cy);
        int confidence = (int)(boxes[i].score * 100.0f + 0.5f);

        if (slot < 0 || slot >= SMART_PLATE_SLOT_NUM || cls < 0 || cls >= CLASS_NUM)
        {
            continue;
        }

        if (confidence < 0)
        {
            confidence = 0;
        }
        else if (confidence > 100)
        {
            confidence = 100;
        }

        if (g_ai_collect_ctx.hits[slot][cls] < 255U)
        {
            ++g_ai_collect_ctx.hits[slot][cls];
        }
        if ((uint8_t)confidence > g_ai_collect_ctx.best_confidence[slot][cls])
        {
            g_ai_collect_ctx.best_confidence[slot][cls] = (uint8_t)confidence;
        }
    }

    ++g_ai_collect_ctx.frame_count;
    rt_exit_critical();
}

static void ai_collect_pick_results(const ai_collect_context_t *ctx,
                                    int classes[SMART_PLATE_SLOT_NUM],
                                    int confidences[SMART_PLATE_SLOT_NUM],
                                    uint8_t hit_counts[SMART_PLATE_SLOT_NUM])
{
    uint8_t best_hits[SMART_PLATE_SLOT_NUM] = {0};

    for (int slot = 0; slot < SMART_PLATE_SLOT_NUM; ++slot)
    {
        classes[slot] = TJC_EMPTY_CLASS_ID;
        confidences[slot] = 0;
        hit_counts[slot] = 0U;

        for (int cls = 0; cls < CLASS_NUM; ++cls)
        {
            const uint8_t hits = ctx->hits[slot][cls];
            const uint8_t conf = ctx->best_confidence[slot][cls];

            if (hits < AI_COLLECT_MIN_HITS || conf < AI_COLLECT_MIN_CONFIDENCE)
            {
                continue;
            }

            if (classes[slot] == TJC_EMPTY_CLASS_ID ||
                hits > best_hits[slot] ||
                (hits == best_hits[slot] && conf > confidences[slot]))
            {
                classes[slot] = cls;
                confidences[slot] = conf;
                best_hits[slot] = hits;
                hit_counts[slot] = hits;
            }
        }
    }

    for (int a = 0; a < SMART_PLATE_SLOT_NUM; ++a)
    {
        if (classes[a] == TJC_EMPTY_CLASS_ID)
        {
            continue;
        }

        for (int b = a + 1; b < SMART_PLATE_SLOT_NUM; ++b)
        {
            if (classes[b] != classes[a])
            {
                continue;
            }

            const int keep_a = (hit_counts[a] > hit_counts[b]) ||
                               (hit_counts[a] == hit_counts[b] && confidences[a] >= confidences[b]);
            const int drop = keep_a ? b : a;
            classes[drop] = TJC_EMPTY_CLASS_ID;
            confidences[drop] = 0;
            hit_counts[drop] = 0U;
        }
    }
}

static smart_plate_action_t ai_collect_note_vision_result(int valid_count)
{
    if (valid_count > 0)
    {
        if (g_vision_fail_count != 0U)
        {
            rt_kprintf("[VISION] stable food detected, clear fail count\n");
        }
        g_vision_fail_count = 0U;
        return SMART_PLATE_ACTION_AI_SAMPLE_DONE;
    }

    if (g_vision_fail_count < 255U)
    {
        ++g_vision_fail_count;
    }

    rt_kprintf("[VISION] collect fail count=%u\n", (unsigned int)g_vision_fail_count);
    if (g_vision_fail_count >= VISION_FAIL_TRIGGER_COUNT)
    {
        const rt_tick_t now_tick = rt_tick_get();
        const uint32_t elapsed_ms =
            (uint32_t)((now_tick - g_vision_fail_last_box_tick) * 1000U / RT_TICK_PER_SECOND);

        if (g_vision_fail_last_box_tick == 0 || elapsed_ms >= VISION_FAIL_BOX_COOLDOWN_MS)
        {
            g_vision_fail_last_box_tick = now_tick;
            rt_kprintf("[VISION] show box_vision\n");
            return SMART_PLATE_ACTION_BOX_VISION;
        }

        rt_kprintf("[VISION] box cooldown active, elapsed=%lums\n", (unsigned long)elapsed_ms);
    }

    return SMART_PLATE_ACTION_AI_SAMPLE_DONE;
}

static void ai_collect_finish(uint32_t frame)
{
    ai_collect_context_t ctx;
    int classes[SMART_PLATE_SLOT_NUM];
    int confidences[SMART_PLATE_SLOT_NUM];
    uint8_t hit_counts[SMART_PLATE_SLOT_NUM];
    smart_plate_slot_sample_t slots[SMART_PLATE_SLOT_NUM];
    int valid_count = 0;
    int sensor_count = 0;

    memset(&ctx, 0, sizeof(ctx));
    memset(slots, 0, sizeof(slots));

    rt_enter_critical();
    if (g_ai_collect_ctx.state != AI_COLLECT_COLLECTING)
    {
        rt_exit_critical();
        return;
    }
    ctx = g_ai_collect_ctx;
    memset(&g_ai_collect_ctx, 0, sizeof(g_ai_collect_ctx));
    g_ai_collect_ctx.state = AI_COLLECT_IDLE;
    g_ai_collect_ctx.sample_id = -1;
    rt_exit_critical();

    ai_collect_pick_results(&ctx, classes, confidences, hit_counts);

    for (int slot = 0; slot < SMART_PLATE_SLOT_NUM; ++slot)
    {
        const int cls = classes[slot];

        if (cls == TJC_EMPTY_CLASS_ID)
        {
            continue;
        }

        slots[slot].valid = 1;
        rt_strncpy(slots[slot].food_name_gbk, get_tjc_class_name(cls), sizeof(slots[slot].food_name_gbk) - 1U);
        rt_strncpy(slots[slot].food_name_utf8, g_class_names[cls], sizeof(slots[slot].food_name_utf8) - 1U);
        slots[slot].confidence = confidences[slot];
        ++valid_count;
    }

    if (valid_count > 0)
    {
        sensor_count = hp_refresh_sensor_cache();
        sensor_count = smart_plate_apply_hp_sensor_sample(slots, classes);
        if (sensor_count > 0 && smart_plate_state_handle_start_samples_at(ctx.sample_id, slots) >= 0)
        {
            rt_enter_critical();
            for (int slot = 0; slot < SMART_PLATE_SLOT_NUM; ++slot)
            {
                g_tjc_food_result_classes[slot] = classes[slot];
                g_tjc_food_result_confidence[slot] = confidences[slot];
            }
            g_tjc_collect_complete = 1U;
            rt_exit_critical();
        }
    }

    rt_kprintf("[AI] collect end sample=%d frames=%lu valid=%d sensors=%d\n",
               ctx.sample_id,
               (unsigned long)ctx.frame_count,
               valid_count,
               sensor_count);

    if (valid_count == 0)
    {
        rt_kprintf("[AI] collect no stable food, state returned to idle\n");
    }
    else if (sensor_count <= 0)
    {
        rt_kprintf("[AI] collect no valid weight/temp data, state returned to idle\n");
    }

    if (valid_count == 0)
    {
        tjc_post_ui_action(ai_collect_note_vision_result(valid_count));
    }
    else if (sensor_count <= 0)
    {
        if (g_vision_fail_count != 0U)
        {
            rt_kprintf("[VISION] stable food detected, clear fail count\n");
            g_vision_fail_count = 0U;
        }
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_WEIGHT);
    }
    else
    {
        tjc_post_ui_action(ai_collect_note_vision_result(valid_count));
    }
    (void)frame;
}

static int ai_collect_finish_if_due(uint32_t frame)
{
    int due = 0;
    rt_tick_t start_tick = 0;

    rt_enter_critical();
    if (g_ai_collect_ctx.state == AI_COLLECT_COLLECTING)
    {
        start_tick = g_ai_collect_ctx.start_tick;
        due = (ai_collect_elapsed_ms(rt_tick_get(), start_tick) >= AI_COLLECT_WINDOW_MS) ? 1 : 0;
    }
    rt_exit_critical();

    if (due)
    {
        ai_collect_finish(frame);
    }

    return due;
}

static void tjc_build_hp_only_display_msg(uint32_t frame, tjc_screen_msg_t *msg)
{
    memset(msg, 0, sizeof(*msg));
    msg->frame = frame;
    msg->count = TJC_MAX_FOOD_NUM;

    for (int i = 0; i < TJC_MAX_FOOD_NUM; ++i)
    {
        const int hx_index = tjc_display_hx_index_for_slot(i);
        const int temp_index = tjc_display_temp_index_for_slot(i);
        const int fixed_temp_c = tjc_display_fixed_temp_for_slot(i);

        rt_strncpy(msg->foods[i].name, "---", sizeof(msg->foods[i].name) - 1U);
        msg->foods[i].weight_g = (hx_index >= 0 && hx_index < 4 && g_hp_last_good_weight_valid[hx_index]) ?
                                  g_hp_last_good_weight_g[hx_index] : 0;
        if (fixed_temp_c >= 0)
        {
            msg->foods[i].temp_c = fixed_temp_c;
        }
        else
        {
            msg->foods[i].temp_c = (temp_index >= 0 && temp_index < 3 && g_hp_last_good_temp_valid[temp_index]) ?
                                   g_hp_last_good_temp_c[temp_index] : 0;
        }
        msg->foods[i].kcal = 0;
    }
}

static void tjc_build_display_msg(uint32_t frame, tjc_screen_msg_t *msg)
{
    hp_latest_t hp;
    const int has_food_name = tjc_food_result_has_non_rice();

    memset(msg, 0, sizeof(*msg));

    rt_enter_critical();
    hp = g_hp_latest;
    hp_update_last_good_values(&hp);
    rt_exit_critical();

    if (!has_food_name)
    {
        tjc_build_hp_only_display_msg(frame, msg);
        return;
    }

    msg->frame = frame;
    msg->count = TJC_MAX_FOOD_NUM;

    for (int i = 0; i < msg->count; ++i)
    {
        const int cls = g_tjc_food_result_classes[i];
        const int hx_index = tjc_display_hx_index_for_slot(i);
        const int temp_index = tjc_display_temp_index_for_slot(i);
        const int fixed_temp_c = tjc_display_fixed_temp_for_slot(i);

        if (cls != TJC_EMPTY_CLASS_ID)
        {
            rt_strncpy(msg->foods[i].name, get_tjc_class_name(cls), sizeof(msg->foods[i].name) - 1U);
        }
        else
        {
            rt_strncpy(msg->foods[i].name, "---", sizeof(msg->foods[i].name) - 1U);
        }

        if (hx_index >= 0 && hx_index < 4 && g_hp_last_good_weight_valid[hx_index])
        {
            msg->foods[i].weight_g = g_hp_last_good_weight_g[hx_index];
        }
        else
        {
            msg->foods[i].weight_g = 0;
        }

        if (fixed_temp_c >= 0)
        {
            msg->foods[i].temp_c = fixed_temp_c;
        }
        else if (temp_index >= 0 && temp_index < 3 && g_hp_last_good_temp_valid[temp_index])
        {
            msg->foods[i].temp_c = g_hp_last_good_temp_c[temp_index];
        }
        else
        {
            msg->foods[i].temp_c = 0;
        }

        msg->foods[i].kcal = (cls != TJC_EMPTY_CLASS_ID) ? calc_food_kcal(cls, msg->foods[i].weight_g) : 0;
    }
}

static void tjc_reset_mid_delta_counts(void)
{
    memset(g_tjc_weight_mid_count, 0, sizeof(g_tjc_weight_mid_count));
    memset(g_tjc_temp_mid_count, 0, sizeof(g_tjc_temp_mid_count));
}

static int tjc_should_refresh_display(const tjc_screen_msg_t *msg, int force)
{
    if (force || !g_tjc_last_display_valid)
    {
        tjc_reset_mid_delta_counts();
        return 1;
    }

    if (msg->count != g_tjc_last_display_msg.count)
    {
        tjc_reset_mid_delta_counts();
        return 1;
    }

    for (int i = 0; i < msg->count; ++i)
    {
        if (rt_strncmp(msg->foods[i].name,
                       g_tjc_last_display_msg.foods[i].name,
                       sizeof(msg->foods[i].name)) != 0)
        {
            tjc_reset_mid_delta_counts();
            return 1;
        }

        const int weight_delta = abs_int(msg->foods[i].weight_g - g_tjc_last_display_msg.foods[i].weight_g);
        const int temp_delta = abs_int(msg->foods[i].temp_c - g_tjc_last_display_msg.foods[i].temp_c);

        if (weight_delta >= HP_WEIGHT_JUMP_DELTA_G || temp_delta >= HP_TEMP_JUMP_DELTA_C)
        {
            tjc_reset_mid_delta_counts();
            return 1;
        }

        if (weight_delta >= HP_WEIGHT_IGNORE_DELTA_G)
        {
            if (++g_tjc_weight_mid_count[i] >= HP_MID_DELTA_CONFIRM_COUNT)
            {
                tjc_reset_mid_delta_counts();
                return 1;
            }
        }
        else
        {
            g_tjc_weight_mid_count[i] = 0U;
        }

        if (temp_delta >= HP_TEMP_IGNORE_DELTA_C)
        {
            if (++g_tjc_temp_mid_count[i] >= HP_MID_DELTA_CONFIRM_COUNT)
            {
                tjc_reset_mid_delta_counts();
                return 1;
            }
        }
        else
        {
            g_tjc_temp_mid_count[i] = 0U;
        }
    }

    return 0;
}

static void tjc_request_refresh(uint32_t frame, int force)
{
    if (g_tjc_screen_sem == RT_NULL || !g_tjc_screen_ready)
    {
        return;
    }

    if (ai_collect_is_collecting())
    {
        return;
    }

    tjc_screen_msg_t msg;
    tjc_build_display_msg(frame, &msg);

    if (!tjc_food_result_has_non_rice() && !hp_has_display_data())
    {
        return;
    }

    if (force)
    {
        tjc_reset_mid_delta_counts();
    }

    if (!force && g_tjc_collect_complete && !tjc_should_refresh_display(&msg, 0))
    {
        return;
    }

    if (!force && !g_tjc_collect_complete && !tjc_should_refresh_display(&msg, 0))
    {
        return;
    }

    rt_enter_critical();
    g_tjc_latest_msg = msg;
    g_tjc_latest_valid = 1;
    g_tjc_last_display_msg = msg;
    g_tjc_last_display_valid = 1U;
    rt_exit_critical();

    rt_err_t ret = rt_sem_release(g_tjc_screen_sem);
#if TJC_DISPLAY_DEBUG_ENABLE
    rt_kprintf("[TJC] request display frame=%lu count=%d force=%d collect=%d ret=%d\n",
               (unsigned long)frame,
               msg.count,
               force,
               g_tjc_collect_complete,
               ret);
#endif
    if (ret != RT_EOK)
    {
        /* The latest message stays cached; the screen thread will pick up a later update. */
    }
}

static smart_plate_action_t tjc_parse_ui_command(const char *cmd)
{
    if (cmd == RT_NULL)
    {
        return SMART_PLATE_ACTION_NONE;
    }
    if (rt_strcmp(cmd, "START") == 0)
    {
        return SMART_PLATE_ACTION_START;
    }
    if (rt_strcmp(cmd, "SAVE") == 0)
    {
        return SMART_PLATE_ACTION_SAVE;
    }
    if (rt_strcmp(cmd, "HIST") == 0)
    {
        return SMART_PLATE_ACTION_HIST;
    }
    if (rt_strcmp(cmd, "STAT") == 0)
    {
        return SMART_PLATE_ACTION_STAT;
    }
    if (rt_strcmp(cmd, "WIFI_CONNECT") == 0)
    {
        return SMART_PLATE_ACTION_WIFI_CONNECT;
    }
    if (rt_strcmp(cmd, "WIFI_STATUS") == 0)
    {
        return SMART_PLATE_ACTION_WIFI_STATUS;
    }
    if (rt_strcmp(cmd, "HOME") == 0 || rt_strcmp(cmd, "SHOW_HOME") == 0)
    {
        return SMART_PLATE_ACTION_HOME;
    }
    if (rt_strcmp(cmd, "GUEST") == 0)
    {
        return SMART_PLATE_ACTION_GUEST;
    }
    if (rt_strcmp(cmd, "ACCOUNT") == 0)
    {
        return SMART_PLATE_ACTION_ACCOUNT;
    }
    if (rt_strcmp(cmd, "L1_REQ") == 0 || rt_strcmp(cmd, "LOGIN_1") == 0)
    {
        return SMART_PLATE_ACTION_LOGIN_1;
    }
    if (rt_strcmp(cmd, "L2_REQ") == 0 || rt_strcmp(cmd, "LOGIN_2") == 0)
    {
        return SMART_PLATE_ACTION_LOGIN_2;
    }
    if (rt_strcmp(cmd, "LCANCEL") == 0)
    {
        return SMART_PLATE_ACTION_LOGIN_CANCEL;
    }
    if (rt_strcmp(cmd, "LOG_BACK") == 0)
    {
        return SMART_PLATE_ACTION_LOG_BACK;
    }
    if (rt_strcmp(cmd, "ZERO_CAL") == 0)
    {
        return SMART_PLATE_ACTION_ZERO_CAL;
    }

    return SMART_PLATE_ACTION_NONE;
}

static rt_err_t tjc_post_ui_action(smart_plate_action_t action)
{
    uint8_t should_release = 0U;
    rt_err_t release_ret = RT_EOK;

    if (action == SMART_PLATE_ACTION_NONE ||
        g_tjc_action_mutex == RT_NULL ||
        g_tjc_action_sem == RT_NULL)
    {
        return -RT_ERROR;
    }

    if (rt_mutex_take(g_tjc_action_mutex, RT_WAITING_FOREVER) != RT_EOK)
    {
        return -RT_ERROR;
    }

    g_tjc_action_type = action;
    if (!g_tjc_action_pending)
    {
        should_release = 1U;
    }
    g_tjc_action_pending = 1U;

    rt_mutex_release(g_tjc_action_mutex);

    if (should_release)
    {
        release_ret = rt_sem_release(g_tjc_action_sem);
    }

    return release_ret;
}

static int tjc_take_ui_action(smart_plate_action_t *action)
{
    int has_action = 0;

    if (action == RT_NULL || g_tjc_action_mutex == RT_NULL)
    {
        return 0;
    }

    if (rt_mutex_take(g_tjc_action_mutex, RT_WAITING_FOREVER) != RT_EOK)
    {
        return 0;
    }

    if (g_tjc_action_pending)
    {
        *action = g_tjc_action_type;
        g_tjc_action_type = SMART_PLATE_ACTION_NONE;
        g_tjc_action_pending = 0U;
        has_action = 1;
    }

    rt_mutex_release(g_tjc_action_mutex);
    return has_action;
}

static void tjc_screen_thread_entry(void *parameter)
{
    RT_UNUSED(parameter);

    int ret = tjc_init();
    if (ret == 0)
    {
        smart_plate_ui_init();
#if SMART_PLATE_TJC_VERBOSE_LOG
        rt_kprintf("[TJC] screen thread ready\n");
#else
        rt_kprintf("TJC OK\n");
#endif
        g_tjc_screen_ready = 1;
    }
    else
    {
        rt_kprintf("[TJC] screen thread init failed, ret=%d\n", ret);
    }

    while (1)
    {
        tjc_screen_msg_t msg;

        if (g_tjc_action_sem != RT_NULL && rt_sem_take(g_tjc_action_sem, 50) == RT_EOK)
        {
            smart_plate_action_t action = SMART_PLATE_ACTION_NONE;
#if SMART_PLATE_TJC_VERBOSE_LOG
            rt_kprintf("[TJC SCR] action wakeup\n");
#endif
            if (ret == 0 && tjc_take_ui_action(&action))
            {
                if (action == SMART_PLATE_ACTION_START)
                {
#if SMART_PLATE_TJC_VERBOSE_LOG
                    rt_kprintf("[TJC SCR] handle START\n");
#endif
                }
                smart_plate_handle_action(action);
            }
            continue;
        }

        if (rt_sem_take(g_tjc_screen_sem, 0) != RT_EOK)
        {
            continue;
        }

        if (ret != 0)
        {
            continue;
        }

        rt_enter_critical();
        if (!g_tjc_latest_valid)
        {
            rt_exit_critical();
            continue;
        }
        msg = g_tjc_latest_msg;
        g_tjc_latest_valid = 0;
        rt_exit_critical();

        tjc_food_info_t foods[TJC_MAX_FOOD_NUM];
        int count = msg.count;
        if (count > TJC_MAX_FOOD_NUM)
        {
            count = TJC_MAX_FOOD_NUM;
        }
        if (count < 0)
        {
            count = 0;
        }

        for (int i = 0; i < count; ++i)
        {
            foods[i].name = msg.foods[i].name;
            foods[i].weight_g = msg.foods[i].weight_g;
            foods[i].temp_c = msg.foods[i].temp_c;
            foods[i].kcal = msg.foods[i].kcal;
        }

#if TJC_DISPLAY_DEBUG_ENABLE
        rt_kprintf("[TJC] recv display frame=%lu count=%d\n", (unsigned long)msg.frame, count);
#endif
        tjc_show_food_list(foods, count);
    }
}

static int tjc_screen_start(void)
{
    g_tjc_screen_sem = rt_sem_create("tjc_sem", 0, RT_IPC_FLAG_FIFO);
    if (g_tjc_screen_sem == RT_NULL)
    {
        rt_kprintf("[TJC] create screen sem failed\n");
        return -1;
    }

    g_tjc_action_mutex = rt_mutex_create("tjc_act_m", RT_IPC_FLAG_FIFO);
    if (g_tjc_action_mutex == RT_NULL)
    {
        rt_kprintf("[TJC] create action mutex failed\n");
        return -2;
    }

    g_tjc_action_sem = rt_sem_create("tjc_act", 0, RT_IPC_FLAG_FIFO);
    if (g_tjc_action_sem == RT_NULL)
    {
        rt_kprintf("[TJC] create action sem failed\n");
        return -3;
    }

    rt_thread_t tid = rt_thread_create("tjc_scr",
                                       tjc_screen_thread_entry,
                                       RT_NULL,
                                       TJC_SCREEN_THREAD_STACK_SIZE,
                                       TJC_SCREEN_THREAD_PRIORITY,
                                       TJC_SCREEN_THREAD_TICK);
    if (tid == RT_NULL)
    {
        rt_kprintf("[TJC] create screen thread failed\n");
        return -4;
    }

    rt_thread_startup(tid);

    for (int i = 0; i < 200; ++i)
    {
        if (g_tjc_screen_ready)
        {
            return 0;
        }
        rt_thread_mdelay(10);
    }

    rt_kprintf("[TJC] screen thread init timeout\n");
    return 0;
}

static int hp_parse_int(const char *text, int base, int *value)
{
    char *end = RT_NULL;
    long parsed;

    if (text == RT_NULL || value == RT_NULL || *text == '\0')
    {
        return 0;
    }

    parsed = strtol(text, &end, base);
    if (end == text || *end != '\0')
    {
        return 0;
    }

    *value = (int)parsed;
    return 1;
}

static int hp_parse_line(char *line, hp_latest_t *out)
{
    char *fields[11];
    int field_count = 0;
    char *p = line;

    if (line == RT_NULL || out == RT_NULL)
    {
        return 0;
    }

    while (*p != '\0' && field_count < (int)(sizeof(fields) / sizeof(fields[0])))
    {
        fields[field_count++] = p;
        while (*p != '\0' && *p != ',')
        {
            ++p;
        }
        if (*p == ',')
        {
            *p = '\0';
            ++p;
        }
    }

    if (field_count != 11 || *p != '\0' || rt_strcmp(fields[0], "$HP") != 0)
    {
        return 0;
    }

    memset(out, 0, sizeof(*out));

    int value = 0;
    if (!hp_parse_int(fields[1], 10, &value))
    {
        return 0;
    }
    out->seq = (uint32_t)value;

    for (int i = 0; i < 3; ++i)
    {
        if (!hp_parse_int(fields[2 + i], 10, &out->temp_c[i]))
        {
            return 0;
        }
    }

    for (int i = 0; i < 4; ++i)
    {
        if (!hp_parse_int(fields[5 + i], 10, &out->weight_g[i]))
        {
            return 0;
        }
    }

    if (!hp_parse_int(fields[9], 16, &value))
    {
        return 0;
    }
    out->stable_mask = (uint8_t)value;

    if (!hp_parse_int(fields[10], 16, &value))
    {
        return 0;
    }
    out->error_mask = (uint8_t)value;
    out->valid = 1U;

    return 1;
}

static void hp_uart5_thread_entry(void *parameter)
{
    RT_UNUSED(parameter);

    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
    rt_device_t uart = rt_device_find(HP_UART5_NAME);
    char line[HP_LINE_MAX];
    rt_size_t line_len = 0U;

    if (uart == RT_NULL)
    {
        rt_kprintf("[HP] cannot find %s\n", HP_UART5_NAME);
        return;
    }

    config.baud_rate = BAUD_RATE_115200;
    config.data_bits = DATA_BITS_8;
    config.stop_bits = STOP_BITS_1;
    config.parity = PARITY_NONE;

    if (rt_device_control(uart, RT_DEVICE_CTRL_CONFIG, &config) != RT_EOK)
    {
        rt_kprintf("[HP] config %s failed\n", HP_UART5_NAME);
        return;
    }

    if (rt_device_open(uart, RT_DEVICE_FLAG_RDWR | RT_DEVICE_FLAG_INT_RX) != RT_EOK)
    {
        rt_kprintf("[HP] open %s failed\n", HP_UART5_NAME);
        return;
    }

    rt_enter_critical();
    g_hp_uart5_device = uart;
    rt_exit_critical();

#if SMART_PLATE_HP_VERBOSE_LOG
    rt_kprintf("[HP] uart5 receiver ready: %s, baud=115200\n", HP_UART5_NAME);
#endif

    while (1)
    {
        char ch;
        rt_size_t n = rt_device_read(uart, 0, &ch, 1);
        if (n != 1U)
        {
            rt_thread_mdelay(5);
            continue;
        }

        if (ch == '\r' || ch == '\n')
        {
            if (line_len > 0U)
            {
                hp_latest_t parsed;
                line[line_len] = '\0';
                if (hp_parse_line(line, &parsed))
                {
                    rt_enter_critical();
                    parsed.update_count = g_hp_latest.update_count + 1U;
                    g_hp_latest = parsed;
                    rt_exit_critical();

#if HP_UART5_DEBUG_ENABLE
                    rt_kprintf("[HP] seq=%lu t=%d,%d,%d hx=%d,%d,%d,%d stable=0x%02x err=0x%02x\n",
                               (unsigned long)parsed.seq,
                               parsed.temp_c[0],
                               parsed.temp_c[1],
                               parsed.temp_c[2],
                               parsed.weight_g[0],
                               parsed.weight_g[1],
                               parsed.weight_g[2],
                               parsed.weight_g[3],
                               parsed.stable_mask,
                               parsed.error_mask);
#endif
                    tjc_request_refresh(g_tjc_latest_ai_frame, 0);
                }
#if HP_UART5_DEBUG_ENABLE
                else
                {
                    rt_kprintf("[HP] drop malformed frame\n");
                }
#endif
                line_len = 0U;
            }
            continue;
        }

        if (ch == '$')
        {
            line_len = 0U;
        }

        if (line_len < (HP_LINE_MAX - 1U))
        {
            line[line_len++] = ch;
        }
        else
        {
            line_len = 0U;
        }
    }
}

static int hp_uart5_start(void)
{
    rt_thread_t tid = rt_thread_create("hp_uart5",
                                       hp_uart5_thread_entry,
                                       RT_NULL,
                                       HP_UART5_THREAD_STACK_SIZE,
                                       HP_UART5_THREAD_PRIORITY,
                                       HP_UART5_THREAD_TICK);
    if (g_hp_uart5_tx_mutex == RT_NULL)
    {
        g_hp_uart5_tx_mutex = rt_mutex_create("hp_tx", RT_IPC_FLAG_PRIO);
        if (g_hp_uart5_tx_mutex == RT_NULL)
        {
            rt_kprintf("[HP] create uart5 tx mutex failed\n");
            return -1;
        }
    }

    if (tid == RT_NULL)
    {
        rt_kprintf("[HP] create uart5 receiver thread failed\n");
        return -1;
    }

    rt_thread_startup(tid);
    return 0;
}

int smart_plate_zero_cal_start(void)
{
    rt_device_t uart;
    const char cmd[] = HP_CMD_START;
    rt_size_t len = (rt_size_t)(sizeof(cmd) - 1U);
    rt_size_t written;

    rt_enter_critical();
    uart = g_hp_uart5_device;
    rt_exit_critical();

    if (uart == RT_NULL || g_hp_uart5_tx_mutex == RT_NULL)
    {
        rt_kprintf("[HP] cannot send zero-cal start: uart5 not ready\n");
        return -RT_ENOSYS;
    }

    if (rt_mutex_take(g_hp_uart5_tx_mutex, rt_tick_from_millisecond(500)) != RT_EOK)
    {
        rt_kprintf("[HP] cannot send zero-cal start: tx busy\n");
        return -RT_ETIMEOUT;
    }

    written = rt_device_write(uart, 0, cmd, len);
    rt_mutex_release(g_hp_uart5_tx_mutex);

    if (written != len)
    {
        rt_kprintf("[HP] send zero-cal start failed written=%u/%u\n",
                   (unsigned int)written,
                   (unsigned int)len);
        return -RT_ERROR;
    }

    rt_kprintf("[HP] send to RA6M5: %s", cmd);
    return 0;
}

static void tjc_start_rx_thread_entry(void *parameter)
{
    char cmd[32];
    uint8_t cmd_len = 0U;
    uint8_t end_count = 0U;

    RT_UNUSED(parameter);

#if SMART_PLATE_TJC_VERBOSE_LOG
    rt_kprintf("[TJC RX] command receiver ready on uart0\n");
#endif

    while (1)
    {
        uint8_t byte;

        if (!tjc_read_byte(&byte))
        {
            rt_thread_mdelay(5);
            continue;
        }

        if (byte == 0xFFU)
        {
            end_count++;
            if (end_count >= 3U)
            {
                smart_plate_action_t action;

                cmd[cmd_len] = '\0';
                action = tjc_parse_ui_command(cmd);
                if (action != SMART_PLATE_ACTION_NONE)
                {
                    rt_err_t post_ret;
#if SMART_PLATE_TJC_VERBOSE_LOG
                    rt_kprintf("[TJC RX] %s\n", cmd);
#endif
                    if (action == SMART_PLATE_ACTION_START)
                    {
#if SMART_PLATE_TJC_VERBOSE_LOG
                        rt_kprintf("[TJC RX] post action START\n");
#endif
                    }
                    post_ret = tjc_post_ui_action(action);
                    if (action == SMART_PLATE_ACTION_START)
                    {
                        if (post_ret == RT_EOK)
                        {
#if SMART_PLATE_TJC_VERBOSE_LOG
                            rt_kprintf("[TJC RX] action START posted\n");
#endif
                        }
                        else
                        {
                            rt_kprintf("[TJC RX] action START post failed ret=%d\n", post_ret);
                        }
                    }
                }
                else if (cmd_len > 0U)
                {
                    rt_kprintf("[TJC RX] unknown command: %s\n", cmd);
                }

                cmd_len = 0U;
                end_count = 0U;
            }
            continue;
        }

        end_count = 0U;

        if (cmd_len < (uint8_t)(sizeof(cmd) - 1U))
        {
            cmd[cmd_len++] = (char)byte;
        }
        else
        {
            cmd_len = 0U;
        }
    }
}

static int tjc_start_rx_start(void)
{
    rt_thread_t tid = rt_thread_create("tjc_rx",
                                       tjc_start_rx_thread_entry,
                                       RT_NULL,
                                       TJC_START_RX_THREAD_STACK_SIZE,
                                       TJC_START_RX_THREAD_PRIORITY,
                                       TJC_START_RX_THREAD_TICK);
    if (tid == RT_NULL)
    {
        rt_kprintf("[TJC RX] create command receiver thread failed\n");
        return -1;
    }

    rt_thread_startup(tid);
    return 0;
}

#if SMART_PLATE_DEV_TEST_ENABLE
static void smart_box_test_usage(void)
{
    rt_kprintf("usage: smart_box_test <after|towifi|towifi2|weight|weight_neg|weight_over|weight_unstable|moved|vision|hardware|health|account|page7>\n");
}

static void smart_box_test(int argc, char **argv)
{
    if (argc < 2 || argv == RT_NULL || argv[1] == RT_NULL)
    {
        smart_box_test_usage();
        return;
    }

    if (rt_strcmp(argv[1], "after") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_AFTER);
    }
    else if (rt_strcmp(argv[1], "towifi") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_TOWIFI);
    }
    else if (rt_strcmp(argv[1], "towifi2") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_TOWIFI2);
    }
    else if (rt_strcmp(argv[1], "weight") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_WEIGHT);
    }
    else if (rt_strcmp(argv[1], "weight_neg") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_WEIGHT_NEGATIVE);
    }
    else if (rt_strcmp(argv[1], "weight_over") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_WEIGHT_OVERLOAD);
    }
    else if (rt_strcmp(argv[1], "weight_unstable") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_WEIGHT_UNSTABLE);
    }
    else if (rt_strcmp(argv[1], "moved") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_WEIGHT_MOVED);
    }
    else if (rt_strcmp(argv[1], "vision") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_VISION);
    }
    else if (rt_strcmp(argv[1], "hardware") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_HARDWARE);
    }
    else if (rt_strcmp(argv[1], "health") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_HEALTH);
    }
    else if (rt_strcmp(argv[1], "account") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_BOX_ACCOUNT);
    }
    else if (rt_strcmp(argv[1], "page7") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_PAGE7);
    }
    else
    {
        smart_box_test_usage();
    }
}
MSH_CMD_EXPORT(smart_box_test, test smart plate HMI boxes);

static void smart_login_test_usage(void)
{
    rt_kprintf("usage: smart_login_test <acc1_wifi_off|acc2_wifi_off|acc1_wifi_on|acc2_wifi_on>\n");
}

static void smart_login_test(int argc, char **argv)
{
    if (argc < 2 || argv == RT_NULL || argv[1] == RT_NULL)
    {
        smart_login_test_usage();
        return;
    }

    if (rt_strcmp(argv[1], "acc1_wifi_off") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_LOGIN_1_WIFI_OFF);
    }
    else if (rt_strcmp(argv[1], "acc2_wifi_off") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_LOGIN_2_WIFI_OFF);
    }
    else if (rt_strcmp(argv[1], "acc1_wifi_on") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_LOGIN_1_WIFI_ON);
    }
    else if (rt_strcmp(argv[1], "acc2_wifi_on") == 0)
    {
        tjc_post_ui_action(SMART_PLATE_ACTION_LOGIN_2_WIFI_ON);
    }
    else
    {
        smart_login_test_usage();
    }
}
MSH_CMD_EXPORT(smart_login_test, test smart plate login branches);

static void smart_vision_fail_test_usage(void)
{
    rt_kprintf("usage: smart_vision_fail_test <fail|success|reset>\n");
}

static void smart_vision_fail_test(int argc, char **argv)
{
    smart_plate_action_t action = SMART_PLATE_ACTION_NONE;

    if (argc < 2 || argv == RT_NULL || argv[1] == RT_NULL)
    {
        smart_vision_fail_test_usage();
        return;
    }

    if (rt_strcmp(argv[1], "fail") == 0)
    {
        action = ai_collect_note_vision_result(0);
    }
    else if (rt_strcmp(argv[1], "success") == 0)
    {
        action = ai_collect_note_vision_result(1);
    }
    else if (rt_strcmp(argv[1], "reset") == 0)
    {
        g_vision_fail_count = 0U;
        g_vision_fail_last_box_tick = 0;
        rt_kprintf("[VISION] fail state reset\n");
        return;
    }
    else
    {
        smart_vision_fail_test_usage();
        return;
    }

    tjc_post_ui_action(action);
}
MSH_CMD_EXPORT(smart_vision_fail_test, test smart plate vision fail box);
#endif

#if YOLO_TOP2_DEBUG_ENABLE
static void print_detection_top2_debug(uint32_t frame, int32_t index, const det_box_t *box)
{
    const int top1_cls = (int)box->cls;
    const int top2_cls = (box->top2_cls == YOLO_TOP2_DEBUG_INVALID_CLASS) ? -1 : (int)box->top2_cls;
    const char *top1_name = "unknown";
    const char *top2_name = "unknown";
    const int top1_score = (int)(box->score * 1000.0f);
    const int top2_score = (top2_cls >= 0) ? (int)(box->top2_score * 1000.0f) : -1;

    if (top1_cls >= 0 && top1_cls < CLASS_NUM)
    {
        top1_name = g_class_names[top1_cls];
    }
    if (top2_cls >= 0 && top2_cls < CLASS_NUM)
    {
        top2_name = g_class_names[top2_cls];
    }

    rt_kprintf("frame[%lu] dish[%d] top2: top1=%s(%d) score=%d top2=%s(%d) score=%d gap=%d\n",
               (unsigned long)frame,
               index,
               top1_name,
               top1_cls,
               top1_score,
               top2_name,
               top2_cls,
               top2_score,
               top1_score - top2_score);
}
#else
#define print_detection_top2_debug(frame_, index_, box_)  \
    do                                                    \
    {                                                     \
        RT_UNUSED(frame_);                                \
        RT_UNUSED(index_);                                \
        RT_UNUSED(box_);                                  \
    } while (0)
#endif

#if YOLO_CLASS_MAX_DEBUG_ENABLE
static void print_class_max_debug(uint32_t frame)
{
    rt_kprintf("frame[%lu] cls_max:", (unsigned long)frame);
    for (int i = 0; i < CLASS_NUM; ++i)
    {
        rt_kprintf(" %s=%d", g_class_names[i], (int)(yolo_class_max_debug_get(i) * 1000.0f));
    }
    rt_kprintf("\n");
}
#else
#define print_class_max_debug(frame_) \
    do                                \
    {                                 \
        RT_UNUSED(frame_);            \
    } while (0)
#endif

#if YOLO_CLASS_TOTAL_DEBUG_ENABLE
static void print_class_total_debug(uint32_t frame, const det_box_t *boxes, int16_t total)
{
    int16_t counts[CLASS_NUM] = {0};

    for (int16_t i = 0; i < total; ++i)
    {
        const int cls = (int)boxes[i].cls;
        if (cls >= 0 && cls < CLASS_NUM)
        {
            counts[cls]++;
        }
    }

    rt_kprintf("frame[%lu] cls_total:", (unsigned long)frame);
    for (int i = 0; i < CLASS_NUM; ++i)
    {
        rt_kprintf(" %s=%d", g_class_names[i], counts[i]);
    }
    rt_kprintf("\n");
}
#else
#define print_class_total_debug(frame_, boxes_, total_) \
    do                                                  \
    {                                                   \
        RT_UNUSED(frame_);                              \
        RT_UNUSED(boxes_);                              \
        RT_UNUSED(total_);                              \
    } while (0)
#endif

static void sync_dcache_for_buffer(void *ptr, uint32_t size)
{
#if defined (__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    uintptr_t addr = (uintptr_t)ptr;
    uintptr_t aligned_addr = addr & ~(uintptr_t)(32U - 1U);
    uint32_t aligned_size = size + (uint32_t)(addr - aligned_addr);
    aligned_size = (aligned_size + 31U) & ~(uint32_t)(32U - 1U);
    SCB_CleanInvalidateDCache_by_Addr((uint32_t *)aligned_addr, aligned_size);
    __DSB();
    __ISB();
#else
    RT_UNUSED(ptr);
    RT_UNUSED(size);
#endif
}

static void lcd_copy_camera_to_fb_cpu(const uint16_t *src, int32_t src_w, int32_t src_h)
{
    uint16_t *fb = (uint16_t *)&fb_background[0][0];

    for (int32_t y = 0; y < LCD_HEIGHT; ++y)
    {
        int32_t sy = (y * src_h) / LCD_HEIGHT;
        uint16_t *dst_row = fb + y * DISPLAY_BUFFER_STRIDE_PIXELS_INPUT0;

        for (int32_t x = 0; x < LCD_WIDTH; ++x)
        {
            int32_t sx = (x * src_w) / LCD_WIDTH;
            dst_row[x] = src[sy * src_w + sx];
        }
    }
}

static void draw_box_on_fb(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint16_t color)
{
    uint16_t *fb = (uint16_t *)&fb_background[0][0];

    x1 = CLAMP(x1, 0, LCD_WIDTH - 1);
    y1 = CLAMP(y1, 0, LCD_HEIGHT - 1);
    x2 = CLAMP(x2, 0, LCD_WIDTH - 1);
    y2 = CLAMP(y2, 0, LCD_HEIGHT - 1);
    if (x2 <= x1 || y2 <= y1)
    {
        return;
    }

    for (int32_t x = x1; x <= x2; ++x)
    {
        fb[y1 * DISPLAY_BUFFER_STRIDE_PIXELS_INPUT0 + x] = color;
        fb[y2 * DISPLAY_BUFFER_STRIDE_PIXELS_INPUT0 + x] = color;
    }

    for (int32_t y = y1; y <= y2; ++y)
    {
        fb[y * DISPLAY_BUFFER_STRIDE_PIXELS_INPUT0 + x1] = color;
        fb[y * DISPLAY_BUFFER_STRIDE_PIXELS_INPUT0 + x2] = color;
    }
}

#if FOOD_DETECT_ROI_SLOT_DEBUG_ENABLE
static void draw_cross_on_fb(int32_t cx, int32_t cy, uint16_t color)
{
    uint16_t *fb = (uint16_t *)&fb_background[0][0];
    const int32_t arm = 5;

    for (int32_t x = MAX(0, cx - arm); x <= MIN(LCD_WIDTH - 1, cx + arm); ++x)
    {
        if (cy >= 0 && cy < LCD_HEIGHT)
        {
            fb[cy * DISPLAY_BUFFER_STRIDE_PIXELS_INPUT0 + x] = color;
        }
    }
    for (int32_t y = MAX(0, cy - arm); y <= MIN(LCD_HEIGHT - 1, cy + arm); ++y)
    {
        if (cx >= 0 && cx < LCD_WIDTH)
        {
            fb[y * DISPLAY_BUFFER_STRIDE_PIXELS_INPUT0 + cx] = color;
        }
    }
}
#endif

static int tray_slot_from_center(int32_t cx, int32_t cy)
{
    for (int slot = 0; slot < ROI_SLOT_COUNT; ++slot)
    {
        const tray_slot_roi_t *roi = &g_tray_slot_rois[slot];

        if (cx > (roi->x1 + ROI_SLOT_EDGE_DEAD_ZONE) &&
            cx < (roi->x2 - ROI_SLOT_EDGE_DEAD_ZONE) &&
            cy > (roi->y1 + ROI_SLOT_EDGE_DEAD_ZONE) &&
            cy < (roi->y2 - ROI_SLOT_EDGE_DEAD_ZONE))
        {
            return slot;
        }
    }

    return -1;
}

static void lcd_draw_roi_boundaries_cpu(void)
{
#if FOOD_DETECT_ROI_SLOT_DEBUG_ENABLE
    for (int slot = 0; slot < ROI_SLOT_COUNT; ++slot)
    {
        const tray_slot_roi_t *roi = &g_tray_slot_rois[slot];
        draw_box_on_fb(roi->x1, roi->y1, roi->x2, roi->y2, roi->color);
    }
#endif
}

static void print_roi_configuration(void)
{
#if SMART_PLATE_ROI_VERBOSE_LOG
#if FOOD_DETECT_ROI_CALIBRATION_ONLY
    rt_kprintf("[ROI] calibration-only mode\n");
#else
    rt_kprintf("[ROI] AI center/slot debug mode\n");
#endif

    for (int slot = 0; slot < ROI_SLOT_COUNT; ++slot)
    {
        const tray_slot_roi_t *roi = &g_tray_slot_rois[slot];

        if (roi->fixed_temp_c >= 0)
        {
            rt_kprintf("[ROI] slot%d=(%d,%d)-(%d,%d) weight=HX%d temp=fixed%d\n",
                       slot, roi->x1, roi->y1, roi->x2, roi->y2,
                       roi->hx_channel, roi->fixed_temp_c);
        }
        else
        {
            rt_kprintf("[ROI] slot%d=(%d,%d)-(%d,%d) weight=HX%d temp=TEMP%d\n",
                       slot, roi->x1, roi->y1, roi->x2, roi->y2,
                       roi->hx_channel, roi->temp_channel);
        }
    }
#endif
}

#if FOOD_DETECT_ROI_CALIBRATION_ONLY
static void lcd_draw_roi_calibration_cpu(void)
{
#if FOOD_DETECT_ROI_SLOT_DEBUG_ENABLE
    lcd_draw_roi_boundaries_cpu();
    sync_dcache_for_buffer(&fb_background[0][0],
                           DISPLAY_BUFFER_STRIDE_BYTES_INPUT0 * LCD_HEIGHT);
#endif
}
#endif

static void lcd_draw_boxes_cpu(const det_box_t *boxes, int32_t box_num)
{
    lcd_draw_roi_boundaries_cpu();

    for (int32_t i = 0; i < box_num; ++i)
    {
        draw_box_on_fb(boxes[i].x1, boxes[i].y1, boxes[i].x2, boxes[i].y2,
                       ROI_COLOR_DETECTION);
#if FOOD_DETECT_ROI_SLOT_DEBUG_ENABLE
        const int32_t cx = (boxes[i].x1 + boxes[i].x2) / 2;
        const int32_t cy = (boxes[i].y1 + boxes[i].y2) / 2;
        draw_cross_on_fb(cx, cy, ROI_COLOR_CENTER);
#endif
    }

    sync_dcache_for_buffer(&fb_background[0][0], DISPLAY_BUFFER_STRIDE_BYTES_INPUT0 * LCD_HEIGHT);
}

static void invalidate_dcache_for_buffer(void *ptr, uint32_t size)
{
#if defined (__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    uintptr_t addr = (uintptr_t)ptr;
    uintptr_t aligned_addr = addr & ~(uintptr_t)(32U - 1U);
    uint32_t aligned_size = size + (uint32_t)(addr - aligned_addr);
    aligned_size = (aligned_size + 31U) & ~(uint32_t)(32U - 1U);
    SCB_InvalidateDCache_by_Addr((uint32_t *)aligned_addr, aligned_size);
    __DSB();
    __ISB();
#else
    RT_UNUSED(ptr);
    RT_UNUSED(size);
#endif
}

#if MODEL_INPUT_STATS_DEBUG_ENABLE
static void dump_model_input_channel_stats(const float *input)
{
    const int plane = INPUT_W * INPUT_H;

    for (int c = 0; c < 3; ++c)
    {
        const float *ch = input + (c * plane);
        float min_v = ch[0];
        float max_v = ch[0];
        double sum_v = 0.0;

        for (int i = 0; i < plane; ++i)
        {
            const float v = ch[i];
            min_v = (v < min_v) ? v : min_v;
            max_v = (v > max_v) ? v : max_v;
            sum_v += (double)v;
        }

        rt_kprintf("[input stats] %c min=%d max=%d mean=%d\n",
                   (c == 0) ? 'R' : ((c == 1) ? 'G' : 'B'),
                   (int)(min_v * 1000.0f),
                   (int)(max_v * 1000.0f),
                   (int)((sum_v / (double)plane) * 1000.0));
    }
}
#else
#define dump_model_input_channel_stats(input_) \
    do                                         \
    {                                          \
        RT_UNUSED(input_);                     \
    } while (0)
#endif

#if MODEL_OUTPUT_STATS_DEBUG_ENABLE
static void dump_model_output_stats(const char *tag, const float *buf, int len)
{
    float min_v = buf[0];
    float max_v = buf[0];
    double sum_v = 0.0;

    for (int i = 0; i < len; ++i)
    {
        const float v = buf[i];
        min_v = (v < min_v) ? v : min_v;
        max_v = (v > max_v) ? v : max_v;
        sum_v += (double)v;
    }

    rt_kprintf("[out stats] %s min=%d max=%d mean=%d\n",
               tag,
               (int)(min_v * 1000.0f),
               (int)(max_v * 1000.0f),
               (int)((sum_v / (double)len) * 1000.0));
}
#else
#define dump_model_output_stats(tag_, buf_, len_) \
    do                                            \
    {                                             \
        RT_UNUSED(tag_);                          \
        RT_UNUSED(buf_);                          \
        RT_UNUSED(len_);                          \
    } while (0)
#endif

#if HAL_VERBOSE_DEBUG
static void dump_tensor_head(const char *tag, const float *buf, int len, int head_count)
{
    /* debug only: print a small tensor prefix plus the full-tensor min/max. */
    int n = MIN(len, head_count);
    float min_v = buf[0];
    float max_v = buf[0];

    for (int i = 1; i < len; ++i)
    {
        min_v = (buf[i] < min_v) ? buf[i] : min_v;
        max_v = (buf[i] > max_v) ? buf[i] : max_v;
    }

    rt_kprintf("[yolo dbg] %s=", tag);
    for (int i = 0; i < n; ++i)
    {
        rt_kprintf("%s%d", (i == 0) ? "" : ",", (int)(buf[i] * 1000.0f));
    }
    rt_kprintf(" min=%d max=%d\n",
               (int)(min_v * 1000.0f),
               (int)(max_v * 1000.0f));
}

static void dump_input_consistency_probe(const char *tag, const float *buf, int len)
{
    /* debug only: compare the full input tensor using three windows plus sum/abs_sum. */
    const int window = 32;
    const int mid_start = (len / 2) - (window / 2);
    const int tail_start = len - window;
    double sum_v = 0.0;
    double abs_sum_v = 0.0;
    float min_v = buf[0];
    float max_v = buf[0];

    for (int i = 0; i < len; ++i)
    {
        double v = (double)buf[i];
        sum_v += v;
        abs_sum_v += (v < 0.0) ? -v : v;
        min_v = (buf[i] < min_v) ? buf[i] : min_v;
        max_v = (buf[i] > max_v) ? buf[i] : max_v;
    }

    rt_kprintf("[yolo dbg] %s first32=", tag);
    for (int i = 0; i < window; ++i)
    {
        rt_kprintf("%s%d", (i == 0) ? "" : ",", (int)(buf[i] * 1000.0f));
    }
    rt_kprintf("\n");

    rt_kprintf("[yolo dbg] %s mid32=", tag);
    for (int i = 0; i < window; ++i)
    {
        rt_kprintf("%s%d", (i == 0) ? "" : ",", (int)(buf[mid_start + i] * 1000.0f));
    }
    rt_kprintf("\n");

    rt_kprintf("[yolo dbg] %s last32=", tag);
    for (int i = 0; i < window; ++i)
    {
        rt_kprintf("%s%d", (i == 0) ? "" : ",", (int)(buf[tail_start + i] * 1000.0f));
    }
    rt_kprintf("\n");

    rt_kprintf("[yolo dbg] %s sum=%d abs_sum=%d min=%d max=%d\n",
               tag,
               (int)(sum_v * 1000.0),
               (int)(abs_sum_v * 1000.0),
               (int)(min_v * 1000.0f),
               (int)(max_v * 1000.0f));
}
#endif


void hal_entry(void)
{
#if !SMART_PLATE_QUIET_LOG
    rt_kprintf("\n==================================================\n");
    rt_kprintf("Smart Plate AI System\n");
    rt_kprintf("==================================================\n");
#endif
#if ENABLE_RPMSG_MASTER
    rt_kprintf("[main] wait core1 startup before rpmsg init...\n");
    rt_thread_mdelay(3000);
    rt_kprintf("[main] calling rp_master()...\n");
    rp_master();
    rt_kprintf("[main] rp_master() returned\n");
#else
#if !SMART_PLATE_QUIET_LOG
    rt_kprintf("[main] rpmsg master disabled for single-core smart plate runtime\n");
#endif
#endif

#if !SMART_PLATE_QUIET_LOG
    rt_kprintf("[main] HyperRAM init handled before lcd framebuffer\n");
#endif

    wait_wifi_before_camera_ai();

    sensor_init();
    sensor_reset();
    sensor_set_pixformat(PIXFORMAT_RGB565);
    sensor_set_framesize(FRAMESIZE_VGA);
#if SMART_PLATE_QUIET_LOG
    rt_kprintf("Camera OK\n");
#endif

#if !FOOD_DETECT_ROI_CALIBRATION_ONLY
    if (RM_ETHOSU_Open(&g_rm_ethosu0_ctrl, &g_rm_ethosu0_cfg) != FSP_SUCCESS)
    {
        LOG_E("Failed to start NPU");
        return;
    }

    float *model_input = GetModelInputPtr_images();
    float *output_small = GetModelOutputPtr__837_70448_70593();
    float *output_large = GetModelOutputPtr_output0_70440_70594();

    if (!model_input || !output_small || !output_large){
        LOG_E("model buffers are not ready");
        return;
    }
#endif

    uint32_t frame_id = 0U;
    print_roi_configuration();

#if FOOD_DETECT_TJC_RUNTIME_ENABLE
    if (tjc_screen_start() != 0)
    {
        rt_kprintf("[TJC] screen output disabled\n");
    }
    else if (tjc_start_rx_start() != 0)
    {
        rt_kprintf("[TJC RX] START receiver disabled\n");
    }
#else
#if SMART_PLATE_TJC_VERBOSE_LOG
    rt_kprintf("[TJC] runtime disabled for ROI calibration\n");
#endif
#endif

#if FOOD_DETECT_UART5_RUNTIME_ENABLE
    if (hp_uart5_start() != 0)
    {
        rt_kprintf("[HP] uart5 receiver disabled\n");
    }
#else
#if SMART_PLATE_HP_VERBOSE_LOG
    rt_kprintf("[HP] uart5 runtime disabled for ROI calibration\n");
#endif
#endif

#if SMART_PLATE_QUIET_LOG
    rt_kprintf("Smart Plate ready\n");
#endif

    while (1)
    {
#if FOOD_DETECT_ROI_CALIBRATION_ONLY
        sensor_snapshot(&sensor, g_image_rgb565_sdram_buffer, 0);
        invalidate_dcache_for_buffer(g_image_rgb565_sdram_buffer,
                                     CAM_WIDTH * CAM_HEIGHT * 2U);
        lcd_copy_camera_to_fb_cpu((const uint16_t *)g_image_rgb565_sdram_buffer,
                                  CAM_WIDTH, CAM_HEIGHT);
        lcd_draw_roi_calibration_cpu();

        led_status = !led_status;
        rt_pin_write(LED_PIN, led_status ? PIN_HIGH : PIN_LOW);
        rt_thread_mdelay(30);
        continue;
#else
#if SMART_PLATE_AI_VERBOSE_LOG
        rt_tick_t start = rt_tick_get();
#endif
        int16_t total = 0;
        int32_t kept;
        int32_t out_n;
        uint32_t current_frame;
        static det_box_t pool[GRID_SIZE_1 * GRID_SIZE_1 * ANCHORS + GRID_SIZE_2 * GRID_SIZE_2 * ANCHORS];

        if (!ai_collect_is_collecting())
        {
            rt_thread_mdelay(AI_COLLECT_IDLE_DELAY_MS);
            continue;
        }

        current_frame = frame_id++;
        if (ai_collect_finish_if_due(current_frame))
        {
            rt_thread_mdelay(AI_COLLECT_IDLE_DELAY_MS);
            continue;
        }

        sensor_snapshot(&sensor, g_image_rgb565_sdram_buffer, 0);
        invalidate_dcache_for_buffer(g_image_rgb565_sdram_buffer, CAM_WIDTH * CAM_HEIGHT * 2U);

        lcd_copy_camera_to_fb_cpu((const uint16_t *)g_image_rgb565_sdram_buffer, CAM_WIDTH, CAM_HEIGHT);
        rgb565_to_rgb888_resize_float((const uint16_t *)g_image_rgb565_sdram_buffer, CAM_WIDTH, CAM_HEIGHT, model_input);

        /* debug only: compare the whole model input tensor with the PC side. */
#if HAL_VERBOSE_DEBUG
        dump_input_consistency_probe("model_input", model_input, INPUT_FLOAT_SIZE);
#endif

        dump_model_input_channel_stats(model_input);

        RunModel(FOOD_DETECT_CLEAN_NPU_OUTPUTS != 0);
        dump_model_output_stats("small", output_small, 3072);
        dump_model_output_stats("large", output_large, 12288);

        /* debug only: print the two final heads after RunModel() for PC-vs-board comparison. */
#if HAL_VERBOSE_DEBUG
        dump_tensor_head("out_small", output_small, 3072, 16);
        dump_tensor_head("out_large", output_large, 12288, 16);
#endif

        /* 8x8 head -> large anchors, 16x16 head -> small anchors. */
        yolo_class_max_debug_reset();
        total += decode_output_layer(output_small, GRID_SIZE_1, 1, LCD_WIDTH, LCD_HEIGHT, CONF_THRESH,
                                     pool + total, (int16_t)(sizeof(pool) / sizeof(pool[0])) - total);
        total += decode_output_layer(output_large, GRID_SIZE_2, 0, LCD_WIDTH, LCD_HEIGHT, CONF_THRESH,
                                     pool + total, (int16_t)(sizeof(pool) / sizeof(pool[0])) - total);

        kept = nms_filter(pool, total, NMS_THRESH);
        uint8_t class_seen[CLASS_NUM] = {0};
        int16_t unique_kept = 0;
        for (int16_t i = 0; i < kept && unique_kept < MAX_BOXES; ++i)
        {
            const int cls = (int)pool[i].cls;
            if (cls >= 0 && cls < CLASS_NUM)
            {
                if (class_seen[cls])
                {
                    continue;
                }
                class_seen[cls] = 1U;
            }

            if (unique_kept != i)
            {
                pool[unique_kept] = pool[i];
            }
            unique_kept++;
        }

        out_n = unique_kept;
        lcd_draw_boxes_cpu(pool, out_n);

        if (out_n > 0)
        {
            print_class_max_debug(current_frame);
            print_class_total_debug(current_frame, pool, total);
        }

        if (out_n > 0)
        {
#if SMART_PLATE_AI_VERBOSE_LOG
            rt_kprintf("frame[%lu]: total=%d kept=%d out=%d invoke=%d time=%dms\n",
                       (unsigned long)current_frame,
                       total,
                       kept,
                       out_n,
                       GetLastModelInvokeRet(),
                       (int)((rt_tick_get() - start) * (1000 / RT_TICK_PER_SECOND)));
            for (int32_t i = 0; i < out_n; ++i)
            {
                int cls = (int)pool[i].cls;
                const char *name = "unknown";

                if (cls >= 0 && cls < CLASS_NUM)
                {
                    name = g_class_names[cls];
                }

                const int32_t cx = (pool[i].x1 + pool[i].x2) / 2;
                const int32_t cy = (pool[i].y1 + pool[i].y2) / 2;
                const int slot = tray_slot_from_center(cx, cy);

                rt_kprintf("frame[%lu] dish[%d]: %s score=%d x1=%d y1=%d x2=%d y2=%d center=(%d,%d) slot=%d\n",
                           (unsigned long)current_frame,
                           i,
                           name,
                           (int)(pool[i].score * 1000.0f),
                           pool[i].x1,
                           pool[i].y1,
                           pool[i].x2,
                           pool[i].y2,
                           cx,
                           cy,
                           slot);
                print_detection_top2_debug(current_frame, i, &pool[i]);
            }
#endif
#if FOOD_DETECT_TJC_RUNTIME_ENABLE
            ai_collect_add_detections(pool, out_n);
#endif
        }
        else
        {
            ai_collect_add_detections(pool, out_n);
        }

        ai_collect_finish_if_due(current_frame);

        /* debug only: keep the three stages separate so we can tell whether the boxes are
         * coming from decode, surviving NMS, or only being clipped by MAX_BOXES. */
//        rt_kprintf("detect total=%d kept=%d out=%d invoke ret=%d\n",
//                   total, kept, out_n, GetLastModelInvokeRet());
//        rt_kprintf("Time elapsed: %d ms\n", (rt_tick_get() - start) * (1000 / RT_TICK_PER_SECOND));

#if CAMERA_AI_FRAME_DELAY_MS > 0U
        rt_thread_mdelay(CAMERA_AI_FRAME_DELAY_MS);
#endif

        led_status = !led_status;
        rt_pin_write(LED_PIN, led_status ? PIN_HIGH : PIN_LOW);
#endif
    }
}
