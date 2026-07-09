#include <rtthread.h>
#include <finsh.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <sys/socket.h>
#include <sys/time.h>
#include <netdb.h>

#include "cloud_upload.h"
#include "smart_plate_ui.h"
#include "smart_plate_log_config.h"

#define CLOUD_HTTP_REQ_BUFSZ 4096
#define CLOUD_HTTP_RECV_BUFSZ 512
#define CLOUD_HTTP_RESPONSE_BUFSZ 512
#define CLOUD_JSON_BUFSZ 1536
#define CLOUD_STATE_JSON_BUFSZ 4096
#define CLOUD_ALLERGY_JSON_BUFSZ 1536
#define CLOUD_HTTP_RECV_TIMEOUT_MS 3000
#define CLOUD_HTTP_RECV_MAX_CHUNKS 8
#define CLOUD_UPLOAD_REQ_QUEUE_LEN 4
#define CLOUD_UPLOAD_THREAD_STACK_SIZE 8192
#define CLOUD_UPLOAD_THREAD_PRIORITY 22
#define CLOUD_UPLOAD_THREAD_TICK 10
#define CLOUD_SLOT_MAPPING "slot0=HX4/fixed_42C,slot1=HX3/TEMP3,slot2=HX2/TEMP1,slot3=HX1/TEMP2"

static char g_cloud_http_request[CLOUD_HTTP_REQ_BUFSZ];
static char g_cloud_http_recv_buf[CLOUD_HTTP_RECV_BUFSZ];
static char g_cloud_http_response_buf[CLOUD_HTTP_RESPONSE_BUFSZ];
static char g_cloud_json_buf[CLOUD_JSON_BUFSZ];
static char g_cloud_state_json_buf[CLOUD_STATE_JSON_BUFSZ];
static char g_cloud_allergy_json_buf[CLOUD_ALLERGY_JSON_BUFSZ];
static rt_sem_t g_cloud_upload_sem = RT_NULL;
static rt_mutex_t g_cloud_upload_mutex = RT_NULL;
static rt_mutex_t g_cloud_upload_req_mutex = RT_NULL;
static int g_cloud_upload_verbose = 1;
static cloud_upload_result_callback_t g_cloud_upload_result_callback = RT_NULL;

typedef enum
{
    CLOUD_UPLOAD_REQ_STATE = 0,
    CLOUD_UPLOAD_REQ_ALLERGY_CHECK,
} cloud_upload_request_type_t;

typedef struct
{
    cloud_upload_request_type_t type;
    smart_plate_state_t state;
} cloud_upload_request_t;

static cloud_upload_request_t g_cloud_upload_req_queue[CLOUD_UPLOAD_REQ_QUEUE_LEN];
static int g_cloud_upload_req_head = 0;
static int g_cloud_upload_req_tail = 0;
static int g_cloud_upload_req_count = 0;

#define CLOUD_UPLOAD_LOG(...)                         \
    do                                                \
    {                                                 \
        if (g_cloud_upload_verbose)                   \
        {                                             \
            rt_kprintf(__VA_ARGS__);                  \
        }                                             \
    } while (0)

static const char *cloud_upload_safe_str(const char *str)
{
    return str ? str : "";
}

static int cloud_upload_response_has_food_warning(const char *response)
{
    if (response == RT_NULL)
    {
        return 0;
    }

    return (strstr(response, "FOOD_WARNING") != RT_NULL ||
            strstr(response, "ALLERGY_WARNING") != RT_NULL ||
            strstr(response, "DIET_WARNING") != RT_NULL) ? 1 : 0;
}

void cloud_upload_set_result_callback(cloud_upload_result_callback_t callback)
{
    g_cloud_upload_result_callback = callback;
}

static int cloud_upload_enqueue_request(cloud_upload_request_type_t type,
                                        const smart_plate_state_t *state)
{
    if (g_cloud_upload_sem == RT_NULL)
    {
        return -1;
    }

    if (g_cloud_upload_req_mutex != RT_NULL)
    {
        rt_mutex_take(g_cloud_upload_req_mutex, RT_WAITING_FOREVER);
    }

    if (g_cloud_upload_req_count >= CLOUD_UPLOAD_REQ_QUEUE_LEN)
    {
        if (g_cloud_upload_req_mutex != RT_NULL)
        {
            rt_mutex_release(g_cloud_upload_req_mutex);
        }
        return -RT_EBUSY;
    }

    g_cloud_upload_req_queue[g_cloud_upload_req_tail].type = type;
    if (state != RT_NULL)
    {
        g_cloud_upload_req_queue[g_cloud_upload_req_tail].state = *state;
    }
    else
    {
        memset(&g_cloud_upload_req_queue[g_cloud_upload_req_tail].state,
               0,
               sizeof(g_cloud_upload_req_queue[g_cloud_upload_req_tail].state));
    }

    g_cloud_upload_req_tail = (g_cloud_upload_req_tail + 1) % CLOUD_UPLOAD_REQ_QUEUE_LEN;
    ++g_cloud_upload_req_count;

    if (g_cloud_upload_req_mutex != RT_NULL)
    {
        rt_mutex_release(g_cloud_upload_req_mutex);
    }

    return rt_sem_release(g_cloud_upload_sem);
}

static int cloud_upload_dequeue_request(cloud_upload_request_t *request)
{
    if (request == RT_NULL)
    {
        return -RT_EINVAL;
    }

    if (g_cloud_upload_req_mutex != RT_NULL)
    {
        rt_mutex_take(g_cloud_upload_req_mutex, RT_WAITING_FOREVER);
    }

    if (g_cloud_upload_req_count <= 0)
    {
        if (g_cloud_upload_req_mutex != RT_NULL)
        {
            rt_mutex_release(g_cloud_upload_req_mutex);
        }
        return -RT_ERROR;
    }

    *request = g_cloud_upload_req_queue[g_cloud_upload_req_head];
    g_cloud_upload_req_head = (g_cloud_upload_req_head + 1) % CLOUD_UPLOAD_REQ_QUEUE_LEN;
    --g_cloud_upload_req_count;

    if (g_cloud_upload_req_mutex != RT_NULL)
    {
        rt_mutex_release(g_cloud_upload_req_mutex);
    }

    return RT_EOK;
}

static int cloud_upload_confidence_x100(float confidence)
{
    int value = (int)(confidence * 100.0f + 0.5f);

    if (value < 0)
    {
        value = 0;
    }
    else if (value > 100)
    {
        value = 100;
    }

    return value;
}

static int cloud_upload_send_all(int sock, const char *data, int length)
{
    int sent_total = 0;

    while (sent_total < length)
    {
        int sent = send(sock, data + sent_total, length - sent_total, 0);

        if (sent <= 0)
        {
            CLOUD_UPLOAD_LOG("[cloud] send failed, sent=%d, errno=%d\n", sent, errno);
            return -1;
        }

        sent_total += sent;
        CLOUD_UPLOAD_LOG("[cloud] send chunk=%d, total=%d/%d\n", sent, sent_total, length);
    }

    return sent_total;
}

static int cloud_upload_http_post_json_ex(const char *json_body, char *response_buf_out, int response_bufsz)
{
    int sock = -1;
    int ret = -1;
    int json_len = 0;
    int request_len = 0;
    int sent_len = 0;
    int recv_len = 0;
    int recv_chunks = 0;
    int response_offset = 0;
    int found_200_ok = 0;
    struct timeval recv_timeout;
    char *request = g_cloud_http_request;
    char *recv_buf = g_cloud_http_recv_buf;
    struct hostent *host = RT_NULL;
    struct sockaddr_in server_addr;

    if (json_body == RT_NULL)
    {
        CLOUD_UPLOAD_LOG("[cloud] json body is null\n");
        return -1;
    }

    if (response_buf_out != RT_NULL && response_bufsz > 0)
    {
        response_buf_out[0] = '\0';
    }

    CLOUD_UPLOAD_LOG("[cloud] target host=%s, port=%d, path=%s\n",
            CLOUD_UPLOAD_HOST, CLOUD_UPLOAD_PORT, CLOUD_UPLOAD_PATH);
    CLOUD_UPLOAD_LOG("[cloud] protocol=http, tls=off, mqtt=off\n");
    CLOUD_UPLOAD_LOG("[cloud] direct IP is used; no DNS lookup is required by design\n");
    CLOUD_UPLOAD_LOG("[cloud] json body:\n%s\n", json_body);

    json_len = (int)strlen(json_body);
    CLOUD_UPLOAD_LOG("[cloud] json length=%d\n", json_len);

    request_len = rt_snprintf(request, CLOUD_HTTP_REQ_BUFSZ,
            "POST %s HTTP/1.1\r\n"
            "Host: %s:%d\r\n"
            "Content-Type: application/json\r\n"
            "Content-Length: %d\r\n"
            "Connection: close\r\n"
            "\r\n"
            "%s",
            CLOUD_UPLOAD_PATH,
            CLOUD_UPLOAD_HOST,
            CLOUD_UPLOAD_PORT,
            json_len,
            json_body);

    if (request_len < 0 || request_len >= CLOUD_HTTP_REQ_BUFSZ)
    {
        CLOUD_UPLOAD_LOG("[cloud] request buffer too small, request_len=%d, bufsz=%d\n",
                request_len, CLOUD_HTTP_REQ_BUFSZ);
        return -1;
    }

    CLOUD_UPLOAD_LOG("[cloud] http request length=%d\n", request_len);

    host = gethostbyname(CLOUD_UPLOAD_HOST);
    if (host == RT_NULL)
    {
        CLOUD_UPLOAD_LOG("[cloud] address conversion failed for %s, errno=%d\n",
                CLOUD_UPLOAD_HOST, errno);
        return -2;
    }
    CLOUD_UPLOAD_LOG("[cloud] address conversion ok for %s\n", CLOUD_UPLOAD_HOST);

    sock = socket(AF_INET, SOCK_STREAM, 0);
    CLOUD_UPLOAD_LOG("[cloud] socket result=%d\n", sock);
    if (sock < 0)
    {
        CLOUD_UPLOAD_LOG("[cloud] socket create failed, errno=%d\n", errno);
        return -3;
    }

    recv_timeout.tv_sec = CLOUD_HTTP_RECV_TIMEOUT_MS / 1000;
    recv_timeout.tv_usec = (CLOUD_HTTP_RECV_TIMEOUT_MS % 1000) * 1000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &recv_timeout, sizeof(recv_timeout));

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(CLOUD_UPLOAD_PORT);
    server_addr.sin_addr = *((struct in_addr *)host->h_addr);

    CLOUD_UPLOAD_LOG("[cloud] connecting to %s:%d ...\n",
            CLOUD_UPLOAD_HOST, CLOUD_UPLOAD_PORT);
    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        CLOUD_UPLOAD_LOG("[cloud] connect failed, errno=%d\n", errno);
        ret = -4;
        goto __exit;
    }
    CLOUD_UPLOAD_LOG("[cloud] connect ok\n");

    sent_len = cloud_upload_send_all(sock, request, request_len);
    if (sent_len < 0)
    {
        ret = -5;
        goto __exit;
    }
    CLOUD_UPLOAD_LOG("[cloud] send done, bytes=%d\n", sent_len);

    CLOUD_UPLOAD_LOG("[cloud] waiting for http response...\n");
    while (recv_chunks < CLOUD_HTTP_RECV_MAX_CHUNKS)
    {
        recv_len = recv(sock, recv_buf, CLOUD_HTTP_RECV_BUFSZ - 1, 0);
        if (recv_len < 0)
        {
            CLOUD_UPLOAD_LOG("[cloud] recv failed, errno=%d\n", errno);
            if (found_200_ok)
            {
                break;
            }
            ret = -6;
            goto __exit;
        }
        else if (recv_len == 0)
        {
            CLOUD_UPLOAD_LOG("[cloud] server closed connection\n");
            break;
        }

        ++recv_chunks;
        recv_buf[recv_len] = '\0';
        CLOUD_UPLOAD_LOG("[cloud] recv bytes=%d\n%s\n", recv_len, recv_buf);

        if (response_buf_out != RT_NULL && response_bufsz > 0 && response_offset < response_bufsz - 1)
        {
            int copy_len = recv_len;
            if (copy_len > response_bufsz - 1 - response_offset)
            {
                copy_len = response_bufsz - 1 - response_offset;
            }
            memcpy(response_buf_out + response_offset, recv_buf, copy_len);
            response_offset += copy_len;
            response_buf_out[response_offset] = '\0';
        }

        if (strstr(recv_buf, "200 OK") != RT_NULL)
        {
            found_200_ok = 1;
        }
    }

    if (found_200_ok)
    {
        CLOUD_UPLOAD_LOG("[cloud] HTTP 200 OK detected, upload success\n");
        ret = 0;
    }
    else
    {
        CLOUD_UPLOAD_LOG("[cloud] HTTP 200 OK not found, upload may have failed\n");
        ret = -7;
    }

__exit:
    if (sock >= 0)
    {
        closesocket(sock);
        CLOUD_UPLOAD_LOG("[cloud] socket closed\n");
    }

    if (ret == 0)
    {
        CLOUD_UPLOAD_LOG("[cloud] upload request finished successfully\n");
    }
    else
    {
        CLOUD_UPLOAD_LOG("[cloud] upload request failed, ret=%d\n", ret);
    }

    return ret;
}

static int cloud_upload_http_post_json(const char *json_body)
{
    return cloud_upload_http_post_json_ex(json_body, RT_NULL, 0);
}

static int cloud_upload_send_meal_unlocked(const meal_upload_packet_t *packet)
{
    int i;
    int offset = 0;
    int written = 0;
    char *json = g_cloud_json_buf;

    if (packet == RT_NULL)
    {
        CLOUD_UPLOAD_LOG("[cloud] meal packet is null\n");
        return -1;
    }

    CLOUD_UPLOAD_LOG("[cloud] physical slot mapping:\n");
    CLOUD_UPLOAD_LOG("[cloud]   slot0 -> HX4 -> fixed 42 C\n");
    CLOUD_UPLOAD_LOG("[cloud]   slot1 -> HX3 -> TEMP3\n");
    CLOUD_UPLOAD_LOG("[cloud]   slot2 -> HX2 -> TEMP1\n");
    CLOUD_UPLOAD_LOG("[cloud]   slot3 -> HX1 -> TEMP2\n");
    CLOUD_UPLOAD_LOG("[cloud] upload order is physical slot order, not AI detection order\n");

    for (i = 0; i < CLOUD_UPLOAD_SLOT_COUNT; i++)
    {
        if (packet->slots[i].slot_id != i)
        {
            CLOUD_UPLOAD_LOG("[cloud] slot order error: slots[%d].slot_id=%d, expected=%d\n",
                    i, packet->slots[i].slot_id, i);
            return -2;
        }
    }

#define CLOUD_JSON_APPEND(fmt, ...)                                                   \
    do                                                                                \
    {                                                                                 \
        written = rt_snprintf(json + offset, CLOUD_JSON_BUFSZ - offset, fmt, __VA_ARGS__); \
        if (written < 0 || written >= (CLOUD_JSON_BUFSZ - offset))                   \
        {                                                                             \
            CLOUD_UPLOAD_LOG("[cloud] json buffer too small at offset=%d\n", offset); \
            return -3;                                                                \
        }                                                                             \
        offset += written;                                                            \
    } while (0)

    CLOUD_JSON_APPEND("{\"device_id\":\"%s\",",
            cloud_upload_safe_str(packet->device_id));
    CLOUD_JSON_APPEND("\"user_id\":\"%s\",",
            cloud_upload_safe_str(packet->user_id));
    CLOUD_JSON_APPEND("\"meal_type\":\"%s\",",
            cloud_upload_safe_str(packet->meal_type));
    CLOUD_JSON_APPEND("\"slot_mapping\":\"%s\",", CLOUD_SLOT_MAPPING);
    CLOUD_JSON_APPEND("\"slots\":[%s", "");

    for (i = 0; i < CLOUD_UPLOAD_SLOT_COUNT; i++)
    {
        const tray_slot_upload_item_t *slot = &packet->slots[i];
        int confidence_x100 = cloud_upload_confidence_x100(slot->confidence);

        CLOUD_JSON_APPEND("%s{\"slot\":%d,"
                "\"occupied\":%d,"
                "\"hx_source\":\"%s\","
                "\"temp_source\":\"%s\","
                "\"food_name\":\"%s\","
                "\"weight_g\":%d,"
                "\"temperature_c\":%d,"
                "\"calories\":%d,"
                "\"confidence\":%d.%02d}",
                (i == 0) ? "" : ",",
                slot->slot_id,
                slot->occupied ? 1 : 0,
                cloud_upload_safe_str(slot->hx_source),
                cloud_upload_safe_str(slot->temp_source),
                cloud_upload_safe_str(slot->food_name),
                slot->weight_g,
                slot->temperature_c,
                slot->calories,
                confidence_x100 / 100,
                confidence_x100 % 100);
    }

    CLOUD_JSON_APPEND("]}%s", "");

#undef CLOUD_JSON_APPEND

    CLOUD_UPLOAD_LOG("[cloud] meal json built, slots=%d, bytes=%d\n",
            CLOUD_UPLOAD_SLOT_COUNT, offset);
    return cloud_upload_http_post_json(json);
}

int cloud_upload_send_meal(const meal_upload_packet_t *packet)
{
    int ret;

    if (g_cloud_upload_mutex != RT_NULL)
    {
        rt_mutex_take(g_cloud_upload_mutex, RT_WAITING_FOREVER);
    }

    ret = cloud_upload_send_meal_unlocked(packet);

    if (g_cloud_upload_mutex != RT_NULL)
    {
        rt_mutex_release(g_cloud_upload_mutex);
    }

    return ret;
}

static const char *cloud_upload_wifi_state_str(plate_wifi_state_t state)
{
    switch (state)
    {
    case PLATE_WIFI_CONNECTING:
        return "connecting";
    case PLATE_WIFI_CONNECTED:
    case PLATE_WIFI_GOT_IP:
        return "connected";
    case PLATE_WIFI_DISCONNECTED:
    default:
        return "disconnected";
    }
}

static const char *cloud_upload_cloud_state_str(plate_cloud_state_t state)
{
    switch (state)
    {
    case PLATE_CLOUD_UPLOADING:
        return "uploading";
    case PLATE_CLOUD_SYNCED:
        return "synced";
    case PLATE_CLOUD_PENDING:
        return "pending";
    case PLATE_CLOUD_FAILED:
        return "failed";
    case PLATE_CLOUD_IDLE:
    default:
        return "idle";
    }
}

int cloud_upload_build_json_from_state(const smart_plate_state_t *state,
                                       char *buf,
                                       int bufsz)
{
    int offset = 0;
    int written = 0;
    int total_consumed_kcal = 0;

    if (state == RT_NULL || buf == RT_NULL || bufsz <= 0)
    {
        return -1;
    }

    if (!state->before_valid || !state->after_valid)
    {
        return -2;
    }

#define CLOUD_STATE_JSON_APPEND(fmt, ...)                                             \
    do                                                                                \
    {                                                                                 \
        written = rt_snprintf(buf + offset, bufsz - offset, fmt, __VA_ARGS__);        \
        if (written < 0 || written >= (bufsz - offset))                               \
        {                                                                             \
            return -3;                                                                \
        }                                                                             \
        offset += written;                                                            \
    } while (0)

    CLOUD_STATE_JSON_APPEND("{\"device_id\":\"%s\",", "titan_ra8p1");
    CLOUD_STATE_JSON_APPEND("\"user_type\":\"%s\",", smart_plate_get_user_type());
    CLOUD_STATE_JSON_APPEND("\"meal_mode\":\"%s\",", "before_after");
    CLOUD_STATE_JSON_APPEND("\"slots\":[%s", "");

    for (int i = 0; i < SMART_PLATE_SLOT_NUM; ++i)
    {
        const smart_plate_slot_sample_t *before = &state->slots[i].sample[SMART_PLATE_SAMPLE_BEFORE];
        const smart_plate_slot_sample_t *after = &state->slots[i].sample[SMART_PLATE_SAMPLE_AFTER];
        const char *food_name = before->food_name_utf8;
        int consumed_g = 0;
        int consumed_kcal = 0;

        if (state->slots[i].slot_id != i)
        {
            return -4;
        }

        if (!before->valid || !after->valid)
        {
            return -5;
        }

        if (food_name == RT_NULL || food_name[0] == '\0')
        {
            food_name = "unknown";
        }

        consumed_g = before->weight_g - after->weight_g;
        if (consumed_g < 0)
        {
            consumed_g = 0;
        }

        if (before->weight_g > 0)
        {
            consumed_kcal = (before->kcal * consumed_g) / before->weight_g;
        }
        total_consumed_kcal += consumed_kcal;

        CLOUD_STATE_JSON_APPEND("%s{\"slot\":%d,"
                "\"food_name\":\"%s\","
                "\"weight_before_g\":%d,"
                "\"weight_after_g\":%d,"
                "\"consumed_g\":%d,"
                "\"temp_before_c\":%d,"
                "\"temp_after_c\":%d,"
                "\"kcal_before\":%d,"
                "\"consumed_kcal\":%d}",
                (i == 0) ? "" : ",",
                i,
                cloud_upload_safe_str(food_name),
                before->weight_g,
                after->weight_g,
                consumed_g,
                before->temp_c,
                after->temp_c,
                before->kcal,
                consumed_kcal);
    }

    CLOUD_STATE_JSON_APPEND("],\"total_consumed_kcal\":%d,", total_consumed_kcal);
    CLOUD_STATE_JSON_APPEND("\"wifi_state\":\"%s\",", cloud_upload_wifi_state_str(state->wifi_state));
    CLOUD_STATE_JSON_APPEND("\"cloud_state\":\"%s\"}", cloud_upload_cloud_state_str(state->cloud_state));

#undef CLOUD_STATE_JSON_APPEND

    return offset;
}

int cloud_upload_send_meal_state(const smart_plate_state_t *state)
{
    int ret;
    int json_len;
    int old_verbose;
    smart_plate_state_t snapshot;

    if (state == RT_NULL)
    {
        return -1;
    }

    snapshot = *state;
    snapshot.cloud_state = PLATE_CLOUD_UPLOADING;

    if (g_cloud_upload_mutex != RT_NULL)
    {
        rt_mutex_take(g_cloud_upload_mutex, RT_WAITING_FOREVER);
    }

    json_len = cloud_upload_build_json_from_state(&snapshot,
            g_cloud_state_json_buf,
            CLOUD_STATE_JSON_BUFSZ);
    if (json_len < 0)
    {
        if (g_cloud_upload_mutex != RT_NULL)
        {
            rt_mutex_release(g_cloud_upload_mutex);
        }
        return json_len;
    }

    old_verbose = g_cloud_upload_verbose;
    g_cloud_upload_verbose = 0;
    ret = cloud_upload_http_post_json_ex(g_cloud_state_json_buf,
            g_cloud_http_response_buf,
            CLOUD_HTTP_RESPONSE_BUFSZ);
    g_cloud_upload_verbose = old_verbose;

    if (ret == 0 && cloud_upload_response_has_food_warning(g_cloud_http_response_buf))
    {
        rt_kprintf("food warning received\n");
        smart_plate_show_allergy_warning();
    }

    if (g_cloud_upload_mutex != RT_NULL)
    {
        rt_mutex_release(g_cloud_upload_mutex);
    }

    return ret;
}

int cloud_upload_build_allergy_check_json_from_state(const smart_plate_state_t *state,
                                                     char *buf,
                                                     int bufsz)
{
    int offset = 0;
    int written = 0;

    if (state == RT_NULL || buf == RT_NULL || bufsz <= 0)
    {
        return -1;
    }

    if (!state->before_valid)
    {
        return -2;
    }

#define CLOUD_ALLERGY_JSON_APPEND(fmt, ...)                                           \
    do                                                                                \
    {                                                                                 \
        written = rt_snprintf(buf + offset, bufsz - offset, fmt, __VA_ARGS__);        \
        if (written < 0 || written >= (bufsz - offset))                               \
        {                                                                             \
            return -3;                                                                \
        }                                                                             \
        offset += written;                                                            \
    } while (0)

    CLOUD_ALLERGY_JSON_APPEND("{\"packet_type\":\"%s\",", "allergy_check");
    CLOUD_ALLERGY_JSON_APPEND("\"device_id\":\"%s\",", "titan_ra8p1");
    CLOUD_ALLERGY_JSON_APPEND("\"user_type\":\"%s\",", smart_plate_get_user_type());
    CLOUD_ALLERGY_JSON_APPEND("\"meal_phase\":\"%s\",", "before");
    CLOUD_ALLERGY_JSON_APPEND("\"slots\":[%s", "");

    for (int i = 0; i < SMART_PLATE_SLOT_NUM; ++i)
    {
        const smart_plate_slot_sample_t *before = &state->slots[i].sample[SMART_PLATE_SAMPLE_BEFORE];
        const char *food_name = before->food_name_utf8;

        if (state->slots[i].slot_id != i)
        {
            return -4;
        }

        if (food_name == RT_NULL || food_name[0] == '\0')
        {
            food_name = "unknown";
        }

        CLOUD_ALLERGY_JSON_APPEND("%s{\"slot\":%d,"
                "\"food_name\":\"%s\","
                "\"confidence\":%d}",
                (i == 0) ? "" : ",",
                i,
                cloud_upload_safe_str(food_name),
                before->valid ? before->confidence : 0);
    }

    CLOUD_ALLERGY_JSON_APPEND("]}%s", "");

#undef CLOUD_ALLERGY_JSON_APPEND

    return offset;
}

int cloud_upload_send_allergy_check_state(const smart_plate_state_t *state)
{
    int ret;
    int json_len;
    int old_verbose;
    smart_plate_state_t snapshot;

    if (state == RT_NULL)
    {
        return -1;
    }

    snapshot = *state;

    if (g_cloud_upload_mutex != RT_NULL)
    {
        rt_mutex_take(g_cloud_upload_mutex, RT_WAITING_FOREVER);
    }

    json_len = cloud_upload_build_allergy_check_json_from_state(&snapshot,
            g_cloud_allergy_json_buf,
            CLOUD_ALLERGY_JSON_BUFSZ);
    if (json_len < 0)
    {
        if (g_cloud_upload_mutex != RT_NULL)
        {
            rt_mutex_release(g_cloud_upload_mutex);
        }
        return json_len;
    }

    old_verbose = g_cloud_upload_verbose;
    g_cloud_upload_verbose = 0;
    ret = cloud_upload_http_post_json_ex(g_cloud_allergy_json_buf,
            g_cloud_http_response_buf,
            CLOUD_HTTP_RESPONSE_BUFSZ);
    g_cloud_upload_verbose = old_verbose;

    if (ret == 0 && cloud_upload_response_has_food_warning(g_cloud_http_response_buf))
    {
        rt_kprintf("food warning received\n");
        smart_plate_show_allergy_warning();
    }

    if (g_cloud_upload_mutex != RT_NULL)
    {
        rt_mutex_release(g_cloud_upload_mutex);
    }

    return ret;
}

int cloud_upload_request_state_async(void)
{
    smart_plate_state_t snapshot;

    if (smart_plate_state_snapshot(&snapshot) != RT_EOK)
    {
        return -2;
    }

    if (!snapshot.before_valid || !snapshot.after_valid)
    {
        return -3;
    }

    return cloud_upload_enqueue_request(CLOUD_UPLOAD_REQ_STATE, &snapshot);
}

int cloud_upload_request_allergy_check_async(void)
{
    smart_plate_state_t snapshot;

    if (smart_plate_state_snapshot(&snapshot) != RT_EOK)
    {
        return -2;
    }

    if (!snapshot.before_valid)
    {
        return -3;
    }

    return cloud_upload_enqueue_request(CLOUD_UPLOAD_REQ_ALLERGY_CHECK, &snapshot);
}

static void cloud_upload_thread_entry(void *parameter)
{
    RT_UNUSED(parameter);

    while (1)
    {
        int upload_ret;
        cloud_upload_request_t request;

        if (rt_sem_take(g_cloud_upload_sem, RT_WAITING_FOREVER) != RT_EOK)
        {
            continue;
        }

        if (cloud_upload_dequeue_request(&request) != RT_EOK)
        {
            continue;
        }

        rt_kprintf("cloud upload start\n");
        if (request.type == CLOUD_UPLOAD_REQ_STATE)
        {
            upload_ret = cloud_upload_send_meal_state(&request.state);
        }
        else
        {
            upload_ret = cloud_upload_send_allergy_check_state(&request.state);
        }

        if (upload_ret == 0)
        {
            rt_kprintf("cloud upload success\n");
            if (request.type != CLOUD_UPLOAD_REQ_ALLERGY_CHECK &&
                g_cloud_upload_result_callback != RT_NULL)
            {
                g_cloud_upload_result_callback(1);
            }
        }
        else
        {
            rt_kprintf("cloud upload failed\n");
            if (request.type != CLOUD_UPLOAD_REQ_ALLERGY_CHECK &&
                g_cloud_upload_result_callback != RT_NULL)
            {
                g_cloud_upload_result_callback(0);
            }
        }
    }
}

static int cloud_upload_thread_start(void)
{
    rt_thread_t tid;

    g_cloud_upload_mutex = rt_mutex_create("cloud_m", RT_IPC_FLAG_FIFO);
    if (g_cloud_upload_mutex == RT_NULL)
    {
        rt_kprintf("[cloud] create mutex failed\n");
        return -1;
    }

    g_cloud_upload_req_mutex = rt_mutex_create("cloud_r", RT_IPC_FLAG_FIFO);
    if (g_cloud_upload_req_mutex == RT_NULL)
    {
        rt_kprintf("[cloud] create request mutex failed\n");
        return -2;
    }

    g_cloud_upload_sem = rt_sem_create("cloud_up", 0, RT_IPC_FLAG_FIFO);
    if (g_cloud_upload_sem == RT_NULL)
    {
        rt_kprintf("[cloud] create semaphore failed\n");
        return -3;
    }

    tid = rt_thread_create("cloud_up",
                           cloud_upload_thread_entry,
                           RT_NULL,
                           CLOUD_UPLOAD_THREAD_STACK_SIZE,
                           CLOUD_UPLOAD_THREAD_PRIORITY,
                           CLOUD_UPLOAD_THREAD_TICK);
    if (tid == RT_NULL)
    {
        rt_kprintf("[cloud] create thread failed\n");
        return -4;
    }

    rt_thread_startup(tid);
    return 0;
}
INIT_APP_EXPORT(cloud_upload_thread_start);

#if SMART_PLATE_DEV_TEST_ENABLE
int cloud_upload_state_test(void)
{
    smart_plate_state_t snapshot;
    int ret;

    if (smart_plate_state_snapshot(&snapshot) != RT_EOK)
    {
        rt_kprintf("state upload skipped: snapshot failed\n");
        return -1;
    }

    if (!snapshot.before_valid || !snapshot.after_valid)
    {
        rt_kprintf("state upload skipped: before/after not ready\n");
        return 0;
    }

    rt_kprintf("state upload start\n");
    ret = cloud_upload_send_meal_state(&snapshot);
    if (ret == 0)
    {
        rt_kprintf("state upload success\n");
    }
    else
    {
        rt_kprintf("state upload failed\n");
    }

    return ret;
}

MSH_CMD_EXPORT(cloud_upload_state_test, upload before-after smart plate state json);

int cloud_upload_allergy_test(void)
{
    smart_plate_state_t snapshot;
    int ret;

    if (smart_plate_state_snapshot(&snapshot) != RT_EOK)
    {
        rt_kprintf("allergy upload skipped: snapshot failed\n");
        return -1;
    }

    if (!snapshot.before_valid)
    {
        rt_kprintf("allergy upload skipped: before not ready\n");
        return 0;
    }

    rt_kprintf("allergy upload start\n");
    ret = cloud_upload_send_allergy_check_state(&snapshot);
    if (ret == 0)
    {
        rt_kprintf("allergy upload success\n");
    }
    else
    {
        rt_kprintf("allergy upload failed\n");
    }

    return ret;
}

MSH_CMD_EXPORT(cloud_upload_allergy_test, upload before food names for allergy check);
#endif
