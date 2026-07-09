#ifndef APPLICATIONS_CLOUD_UPLOAD_CLOUD_UPLOAD_H_
#define APPLICATIONS_CLOUD_UPLOAD_CLOUD_UPLOAD_H_

#include "smart_plate_state.h"

#define CLOUD_UPLOAD_HOST "192.168.5.66"
#define CLOUD_UPLOAD_PORT 5000
#define CLOUD_UPLOAD_PATH "/upload"

#define CLOUD_UPLOAD_SLOT_COUNT 4

typedef struct
{
    int slot_id;
    int occupied;
    const char *hx_source;
    const char *temp_source;
    const char *food_name;
    int weight_g;
    int temperature_c;
    int calories;
    float confidence;
} tray_slot_upload_item_t;

typedef struct
{
    const char *device_id;
    const char *user_id;
    const char *meal_type;
    tray_slot_upload_item_t slots[CLOUD_UPLOAD_SLOT_COUNT];
} meal_upload_packet_t;

typedef void (*cloud_upload_result_callback_t)(int success);

void cloud_upload_set_result_callback(cloud_upload_result_callback_t callback);
int cloud_upload_send_meal(const meal_upload_packet_t *packet);
int cloud_upload_request_state_async(void);
int cloud_upload_request_allergy_check_async(void);
int cloud_upload_build_json_from_state(const smart_plate_state_t *state,
                                       char *buf,
                                       int bufsz);
int cloud_upload_build_allergy_check_json_from_state(const smart_plate_state_t *state,
                                                     char *buf,
                                                     int bufsz);
int cloud_upload_send_meal_state(const smart_plate_state_t *state);
int cloud_upload_send_allergy_check_state(const smart_plate_state_t *state);

#endif /* APPLICATIONS_CLOUD_UPLOAD_CLOUD_UPLOAD_H_ */
