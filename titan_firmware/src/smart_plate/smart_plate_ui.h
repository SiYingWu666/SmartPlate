#ifndef __SMART_PLATE_UI_H__
#define __SMART_PLATE_UI_H__

#include <rtthread.h>

#define SMART_PLATE_SLOT_COUNT   4
#define SMART_PLATE_RECORD_COUNT 3

typedef enum
{
    SMART_PLATE_ACTION_NONE = 0,
    SMART_PLATE_ACTION_START,
    SMART_PLATE_ACTION_SAVE,
    SMART_PLATE_ACTION_HIST,
    SMART_PLATE_ACTION_STAT,
    SMART_PLATE_ACTION_WIFI_CONNECT,
    SMART_PLATE_ACTION_WIFI_STATUS,
    SMART_PLATE_ACTION_HOME,
    SMART_PLATE_ACTION_GUEST,
    SMART_PLATE_ACTION_ACCOUNT,
    SMART_PLATE_ACTION_LOGIN_1,
    SMART_PLATE_ACTION_LOGIN_2,
    SMART_PLATE_ACTION_LOG_BACK,
    SMART_PLATE_ACTION_LOGIN_CANCEL,
    SMART_PLATE_ACTION_ZERO_CAL,
    SMART_PLATE_ACTION_BOX_AFTER,
    SMART_PLATE_ACTION_BOX_TOWIFI,
    SMART_PLATE_ACTION_BOX_TOWIFI2,
    SMART_PLATE_ACTION_BOX_ACCOUNT,
    SMART_PLATE_ACTION_BOX_WEIGHT,
    SMART_PLATE_ACTION_BOX_VISION,
    SMART_PLATE_ACTION_BOX_HARDWARE,
    SMART_PLATE_ACTION_BOX_HEALTH,
    SMART_PLATE_ACTION_PAGE7,
    SMART_PLATE_ACTION_LOGIN_1_WIFI_OFF,
    SMART_PLATE_ACTION_LOGIN_2_WIFI_OFF,
    SMART_PLATE_ACTION_LOGIN_1_WIFI_ON,
    SMART_PLATE_ACTION_LOGIN_2_WIFI_ON,
    SMART_PLATE_ACTION_WEIGHT_NEGATIVE,
    SMART_PLATE_ACTION_WEIGHT_OVERLOAD,
    SMART_PLATE_ACTION_WEIGHT_UNSTABLE,
    SMART_PLATE_ACTION_WEIGHT_MOVED,
    SMART_PLATE_ACTION_WARN_CHECK,
    SMART_PLATE_ACTION_AI_SAMPLE_DONE,
} smart_plate_action_t;

typedef enum
{
    SMART_USER_GUEST = 0,
    SMART_USER_ELDER,
    SMART_USER_WORKER,
} smart_user_t;

typedef enum
{
    SMART_WEIGHT_NEGATIVE = 0,
    SMART_WEIGHT_OVERLOAD,
    SMART_WEIGHT_UNSTABLE,
    SMART_WEIGHT_PLATE_MOVED,
} smart_weight_event_t;

typedef struct
{
    int slot_id;
    char food_name[32];
    int weight_g;
    int temp_c;
    int kcal;
} smart_plate_slot_t;

typedef struct
{
    int record_id;
    char time_str[32];
    int total_kcal;
    int synced;
    smart_plate_slot_t slots[SMART_PLATE_SLOT_COUNT];
} meal_record_t;

void smart_plate_ui_init(void);
void smart_plate_ui_show_current_meal(void);
void tjc_refresh_page0_from_state(void);
void tjc_return_page0_and_refresh(void);
void smart_plate_handle_action(smart_plate_action_t action);
void smart_plate_handle_start(void);
void smart_plate_handle_save(void);
void smart_plate_handle_hist(void);
void smart_plate_handle_stat(void);
void smart_plate_handle_wifi_connect(void);
void smart_plate_show_box_account(void);
void smart_plate_show_weight_error(smart_weight_event_t event);
void smart_plate_check_temperature_warning(void);
void smart_plate_show_allergy_warning(void);
const char *smart_plate_get_user_type(void);
int smart_plate_wifi_connect(const char *ssid, const char *password);
int smart_plate_request_ai_sample(int sample_id);
int smart_plate_try_store_ai_sample(uint32_t timeout_ms);
int smart_plate_try_store_live_sample(uint32_t timeout_ms);

#endif
