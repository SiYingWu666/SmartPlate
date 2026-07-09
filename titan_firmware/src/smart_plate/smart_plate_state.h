#ifndef __SMART_PLATE_STATE_H__
#define __SMART_PLATE_STATE_H__

#include <rtthread.h>

#define SMART_PLATE_SLOT_NUM 4
#define SMART_PLATE_SAMPLE_BEFORE 0
#define SMART_PLATE_SAMPLE_AFTER  1
#define SMART_PLATE_SAMPLE_NUM    2

typedef enum
{
    PLATE_WIFI_DISCONNECTED = 0,
    PLATE_WIFI_CONNECTING,
    PLATE_WIFI_CONNECTED,
    PLATE_WIFI_GOT_IP
} plate_wifi_state_t;

typedef enum
{
    PLATE_CLOUD_IDLE = 0,
    PLATE_CLOUD_UPLOADING,
    PLATE_CLOUD_SYNCED,
    PLATE_CLOUD_PENDING,
    PLATE_CLOUD_FAILED
} plate_cloud_state_t;

typedef struct
{
    int valid;
    char food_name_gbk[32];
    char food_name_utf8[48];
    int weight_g;
    int temp_c;
    int kcal;
    int confidence;
} smart_plate_slot_sample_t;

typedef struct
{
    int slot_id;
    smart_plate_slot_sample_t sample[SMART_PLATE_SAMPLE_NUM];
} smart_plate_slot_state_t;

typedef struct
{
    smart_plate_slot_state_t slots[SMART_PLATE_SLOT_NUM];

    int before_valid;
    int after_valid;
    int current_display_sample;

    int total_kcal_before;
    int total_kcal_after;
    int total_consumed_kcal;

    plate_wifi_state_t wifi_state;
    plate_cloud_state_t cloud_state;

    char ip_addr[32];
    int last_upload_ok;
    int pending_count;

    int recognition_count;
    int allergy_check_sent;
} smart_plate_state_t;

void smart_plate_state_init(void);

int smart_plate_state_has_display_data(void);
int smart_plate_state_get_display_sample(void);
int smart_plate_state_get_recognition_count(void);

void smart_plate_state_set_wifi_connecting(void);
void smart_plate_state_set_wifi_connected(const char *ip);
void smart_plate_state_set_wifi_disconnected(void);
void smart_plate_state_set_cloud_state(plate_cloud_state_t state);
void smart_plate_state_set_upload_result(int ok);
void smart_plate_state_set_pending_count(int pending_count);
void smart_plate_state_set_allergy_check_sent(int sent);

const smart_plate_state_t *smart_plate_state_get(void);
void smart_plate_state_get_copy(smart_plate_state_t *out_state);
int smart_plate_state_snapshot(smart_plate_state_t *out_state);

int smart_plate_state_next_start_sample_id(void);
void smart_plate_state_prepare_ai_sample(int sample_id);
int smart_plate_state_handle_start_samples(const smart_plate_slot_sample_t slots[SMART_PLATE_SLOT_NUM]);
int smart_plate_state_handle_start_samples_at(int sample_id,
                                              const smart_plate_slot_sample_t slots[SMART_PLATE_SLOT_NUM]);

#endif
