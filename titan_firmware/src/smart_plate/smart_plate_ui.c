#include "smart_plate_ui.h"
#include "src/tjc/tjc.h"
#include "smart_plate_log_config.h"
#include "smart_plate_state.h"
#include "applications/cloud_upload/cloud_upload.h"
#include <wlan_mgnt.h>
#include <netdev_ipaddr.h>
#include <netdev.h>
#include <string.h>

extern int smart_plate_zero_cal_start(void);

#define SMART_PLATE_ROOM_TEMP_C 26
#define SMART_PLATE_START_AI_WAIT_MS 5000U

#ifndef SMART_PLATE_WIFI_SSID
#define SMART_PLATE_WIFI_SSID   "SmartPlate_AP"
#endif

#ifndef SMART_PLATE_WIFI_PASS
#define SMART_PLATE_WIFI_PASS   "12345678"
#endif

#define GBK_RICE                "\xC3\xD7\xB7\xB9"
#define GBK_POTATO              "\xCD\xC1\xB6\xB9\xCB\xBF"
#define GBK_ONION_PORK          "\xD1\xF3\xB4\xD0\xB3\xB4\xC8\xE2"
#define GBK_BEAN_SPROUTS        "\xB6\xB9\xD1\xBF"
#define GBK_START_CAPTURE       "\xC9\xE3\xCF\xF1\xCD\xB7\xB2\xC9\xBC\xAF\xD6\xD0\x2E\x2E\x2E"
#define GBK_START_INFER         "\x41\x49\xC4\xA3\xD0\xCD\xCD\xC6\xC0\xED\xD6\xD0\x2E\x2E\x2E"
#define GBK_START_FUSION        "\xD6\xD8\xC1\xBF\xCE\xC2\xB6\xC8\xC8\xDA\xBA\xCF\xD6\xD0\x2E\x2E\x2E"
#define GBK_START_DONE          "\xCA\xB6\xB1\xF0\xCD\xEA\xB3\xC9"
#define GBK_WIFI_CONNECTED      "\x57\x69\x46\x69\x3A\xD2\xD1\xC1\xAC\xBD\xD3"
#define GBK_WIFI_DISCONNECTED   "\x57\x69\x46\x69\x3A\xCE\xB4\xC1\xAC\xBD\xD3"
#define GBK_SAVE_TITLE          "\xB1\xA3\xB4\xE6\xD3\xC3\xB2\xCD\xBC\xC7\xC2\xBC"
#define GBK_SAVE_SAVING         "\xD5\xFD\xD4\xDA\xB1\xA3\xB4\xE6"
#define GBK_SAVE_LOCAL          "\xD5\xFD\xD4\xDA\xB1\xA3\xB4\xE6\xB1\xBE\xB5\xD8\xBC\xC7\xC2\xBC\x2E\x2E\x2E"
#define GBK_SAVE_NET_CHECK      "\xD5\xFD\xD4\xDA\xC5\xD0\xB6\xCF\xCD\xF8\xC2\xE7\xD7\xB4\xCC\xAC\x2E\x2E\x2E"
#define GBK_SAVE_UPLOAD         "\xD5\xFD\xD4\xDA\xC9\xCF\xB4\xAB\xD4\xC6\xB6\xCB\x2E\x2E\x2E"
#define GBK_SAVE_SUCCESS        "\xB1\xA3\xB4\xE6\xB3\xC9\xB9\xA6"
#define GBK_SAVE_SYNCED         "\xB1\xBE\xB5\xD8\xB1\xA3\xB4\xE6\xB3\xC9\xB9\xA6\xA3\xAC\xD4\xC6\xB6\xCB\xCD\xAC\xB2\xBD\xB3\xC9\xB9\xA6"
#define GBK_SAVE_UPLOAD_FAILED  "\xC9\xCF\xB4\xAB\xCA\xA7\xB0\xDC"
#define GBK_SAVE_RETRY          "\xBC\xC7\xC2\xBC\xD2\xD1\xB1\xA3\xB4\xE6\xB5\xBD\xB1\xBE\xB5\xD8\xA3\xAC\xCF\xC2\xB4\xCE\xD7\xD4\xB6\xAF\xD6\xD8\xCA\xD4"
#define GBK_SAVE_LOCAL_ONLY     "\xD2\xD1\xB1\xA3\xB4\xE6\xB5\xBD\xB1\xBE\xB5\xD8"
#define GBK_SAVE_PENDING        "\x57\x69\x46\x69\xCE\xB4\xC1\xAC\xBD\xD3\xA3\xAC\xD4\xC6\xB6\xCB\xB4\xFD\xC9\xCF\xB4\xAB"
#define GBK_SAVE_NEED_SCAN      "\xCA\xFD\xBE\xDD\xCE\xB4\xCD\xEA\xD5\xFB"
#define GBK_SAVE_NEED_SCAN_STEP "\xC7\xEB\xCF\xC8\xCD\xEA\xB3\xC9\xC1\xBD\xB4\xCE\xCA\xB6\xB1\xF0"
#define GBK_TIME_SAMPLE         "\xBD\xF1\xC8\xD5\x31\x32\x3A\x33\x30"
#define GBK_SYNCED              "\xD2\xD1\xCD\xAC\xB2\xBD"
#define GBK_PENDING             "\xB4\xFD\xC9\xCF\xB4\xAB"
#define GBK_NO_RECORD           "\xD4\xDD\xCE\xDE\xBC\xC7\xC2\xBC"
#define GBK_WIFI_STAT_ON        "\x57\x69\x46\x69\x3A\x20\xD2\xD1\xC1\xAC\xBD\xD3"
#define GBK_WIFI_STAT_OFF       "\x57\x69\x46\x69\x3A\x20\xCE\xB4\xC1\xAC\xBD\xD3"
#define GBK_CLOUD_OK            "\xD4\xC6\xB6\xCB\x3A\x20\xD5\xFD\xB3\xA3"
#define GBK_CLOUD_PENDING       "\xD4\xC6\xB6\xCB\x3A\x20\xCE\xB4\xCD\xAC\xB2\xBD"
#define GBK_PENDING_PREFIX      "\xB4\xFD\xC9\xCF\xB4\xAB\x3A\x20"
#define GBK_ITEM_SUFFIX         "\xCC\xF5"
#define GBK_WIFI_CONNECTING     "\xD5\xFD\xD4\xDA\xC1\xAC\xBD\xD3\x2E\x2E\x2E"
#define GBK_CONNECTED_ONLY      "\xD2\xD1\xC1\xAC\xBD\xD3"
#define GBK_CONNECT_FAILED      "\xC1\xAC\xBD\xD3\xCA\xA7\xB0\xDC"
#define GBK_WARN_HIGH_TITLE     "\xCE\xC2\xB6\xC8\xBE\xAF\xB8\xE6"
#define GBK_WARN_LOW_TITLE      "\xCE\xC2\xB6\xC8\xCC\xE1\xD0\xD1"
#define GBK_WARN_HIGH_SUFFIX    "\xBA\xC5\xB8\xF1\xCE\xC2\xB6\xC8\xB9\xFD\xB8\xDF"
#define GBK_WARN_LOW_SUFFIX     "\xBA\xC5\xB8\xF1\xCE\xC2\xB6\xC8\xB9\xFD\xB5\xCD"
#define GBK_WARN_TEMP_PREFIX    "\xB5\xB1\xC7\xB0\xCE\xC2\xB6\xC8\xA3\xBA"
#define GBK_CELSIUS             "\xA1\xE6"
#define GBK_WARN_HIGH_TIP       "\xC7\xEB\xC9\xD4\xBA\xF3\xCA\xB3\xD3\xC3\xA3\xAC\xB1\xDC\xC3\xE2\xCC\xCC\xC9\xCB"
#define GBK_WARN_LOW_TIP        "\xBD\xA8\xD2\xE9\xBC\xB0\xCA\xB1\xBC\xD3\xC8\xC8\xBA\xF3\xCA\xB3\xD3\xC3"
#define GBK_ALLERGY_TITLE       "\xB9\xFD\xC3\xF4\xCC\xE1\xD0\xD1"
#define GBK_ALLERGY_MSG         "\xBC\xEC\xB2\xE2\xB5\xBD\xBF\xC9\xC4\xDC\xBA\xAC\xD3\xD0\xB9\xFD\xC3\xF4\xD4\xAD"
#define GBK_ALLERGY_TIP         "\xC7\xEB\xBD\xF7\xC9\xF7\xCA\xB3\xD3\xC3\xBB\xF2\xD7\xC9\xD1\xAF\xB9\xA4\xD7\xF7\xC8\xCB\xD4\xB1"
#define GBK_ACCOUNT_TITLE       "\xD1\xA1\xD4\xF1\xD5\xCB\xBA\xC5"
#define GBK_ACCOUNT_TIP         "\xC7\xEB\xD1\xA1\xD4\xF1\xC0\xFA\xCA\xB7\xD5\xCB\xBA\xC5"
#define GBK_ELDER_ACCOUNT       "\xB3\xA4\xD5\xDF\xD5\xCB\xBA\xC5"
#define GBK_WORKER_ACCOUNT      "\xB9\xA4\xD7\xF7\xD5\xCB\xBA\xC5"
#define GBK_GUEST_LOGIN         "\xD3\xCE\xBF\xCD\xB5\xC7\xC2\xBC"
#define GBK_BACK                "\xB7\xB5\xBB\xD8"
#define GBK_CANCEL              "\xC8\xA1\xCF\xFB"
#define GBK_WIFI_TO_TITLE       "\x57\x69\x46\x69\xCE\xB4\xC1\xAC\xBD\xD3"
#define GBK_WIFI_TO_MSG         "\xCA\xC7\xB7\xF1\xC7\xB0\xCD\xF9\x57\x69\x46\x69\xC9\xE8\xD6\xC3\xA3\xBF"
#define GBK_WIFI_TO_CONN        "\xC8\xA5\xC1\xAC\xBD\xD3"
#define GBK_LOGIN_WIFI_TITLE    "\xB5\xC7\xC2\xBC\xD0\xE8\xD2\xAA\xC1\xAC\xBD\xD3\x57\x69\x46\x69"
#define GBK_LOGIN_WIFI_MSG      "\xC7\xEB\xCF\xC8\xC1\xAC\xBD\xD3\x57\x69\x46\x69\xBA\xF3\xB5\xC7\xC2\xBC\xD5\xCB\xBA\xC5"
#define GBK_P7_NAME_DEFAULT     "\xB2\xCD\xC5\xCC\x57\x69\x46\x69"
#define GBK_P7_MSG_CONNECTING   "\xD5\xFD\xD4\xDA\xC1\xAC\xBD\xD3\x57\x69\x46\x69\x2E\x2E\x2E"
#define GBK_P7_MSG_CONNECTED    "\x57\x69\x46\x69\xD2\xD1\xC1\xAC\xBD\xD3\xA3\xAC\xD5\xFD\xD4\xDA\xB5\xC7\xC2\xBC"
#define GBK_P7_MSG_FAILED       "\xC1\xAC\xBD\xD3\xCA\xA7\xB0\xDC"
#define GBK_P7_MSG_DISCONNECTED "\x57\x69\x46\x69\xCE\xB4\xC1\xAC\xBD\xD3"
#define GBK_LATER               "\xC9\xD4\xBA\xF3"
#define GBK_AFTER_TITLE         "\xC7\xEB\xBD\xF8\xD0\xD0\xB2\xCD\xBA\xF3\xBC\xEC\xB2\xE2"
#define GBK_AFTER_MSG           "\xC7\xEB\xD4\xD9\xB4\xCE\xB0\xB4\xCF\xC2\xBF\xAA\xCA\xBC\xCA\xB6\xB1\xF0"
#define GBK_AFTER_AGAIN         "\xBF\xAA\xCA\xBC\xCA\xB6\xB1\xF0"
#define GBK_WEIGHT_TITLE        "\xD6\xD8\xC1\xBF\xD2\xEC\xB3\xA3"
#define GBK_WEIGHT_MSG          "\xBC\xEC\xB2\xE2\xB5\xBD\xD6\xD8\xC1\xBF\xCA\xFD\xBE\xDD\xD2\xEC\xB3\xA3"
#define GBK_WEIGHT_TIP          "\xC7\xEB\xBC\xEC\xB2\xE9\xB2\xCD\xC5\xCC\xB7\xC5\xD6\xC3\xD7\xB4\xCC\xAC"
#define GBK_WEIGHT_ZERO         "\xC1\xE3\xB5\xE3\xD0\xA3\xD7\xBC"
#define GBK_WEIGHT_RETRY        "\xD6\xD8\xD0\xC2\xBC\xEC\xB2\xE2"
#define GBK_WEIGHT_NEG_MSG      "\xBC\xEC\xB2\xE2\xB5\xBD\xB8\xBA\xD6\xD8\xC1\xBF"
#define GBK_WEIGHT_NEG_TIP      "\xC7\xEB\xB5\xE3\xBB\xF7\xC1\xE3\xB5\xE3\xD0\xA3\xD7\xBC\xBA\xF3\xD6\xD8\xD0\xC2\xBC\xEC\xB2\xE2"
#define GBK_WEIGHT_OVER_TITLE   "\xD6\xD8\xC1\xBF\xB3\xAC\xC1\xBF\xB3\xCC"
#define GBK_WEIGHT_OVER_MSG     "\xB5\xB1\xC7\xB0\xD6\xD8\xC1\xBF\xB3\xAC\xB9\xFD\xBC\xEC\xB2\xE2\xB7\xB6\xCE\xA7"
#define GBK_WEIGHT_OVER_TIP     "\xC7\xEB\xBC\xF5\xC9\xD9\xB2\xCD\xC5\xCC\xB8\xBA\xD4\xD8"
#define GBK_WEIGHT_UNST_TITLE   "\xD6\xD8\xC1\xBF\xCE\xB4\xCE\xC8\xB6\xA8"
#define GBK_WEIGHT_UNST_MSG     "\xD5\xFD\xD4\xDA\xB5\xC8\xB4\xFD\xD6\xD8\xC1\xBF\xCE\xC8\xB6\xA8"
#define GBK_WEIGHT_UNST_TIP     "\xC7\xEB\xCE\xF0\xD2\xC6\xB6\xAF\xB2\xCD\xC5\xCC"
#define GBK_WEIGHT_MOVED_TITLE  "\xB2\xCD\xC5\xCC\xD2\xC6\xB6\xAF"
#define GBK_WEIGHT_MOVED_MSG    "\xBC\xEC\xB2\xE2\xB5\xBD\xB2\xCD\xC5\xCC\xB1\xBB\xD2\xC6\xB6\xAF"
#define GBK_WEIGHT_MOVED_TIP    "\xC7\xEB\xD6\xD8\xD0\xC2\xB7\xC5\xD6\xC3\xBA\xF3\xD4\xD9\xBC\xEC\xB2\xE2"
#define GBK_VISION_TITLE        "\xCA\xB6\xB1\xF0\xD2\xEC\xB3\xA3"
#define GBK_VISION_MSG          "\xCE\xB4\xC4\xDC\xCE\xC8\xB6\xA8\xCA\xB6\xB1\xF0\xB2\xCB\xC6\xB7"
#define GBK_VISION_TIP          "\xC7\xEB\xB5\xF7\xD5\xFB\xB2\xCD\xC5\xCC\xCE\xBB\xD6\xC3\xBA\xF3\xD6\xD8\xD0\xC2\xCA\xB6\xB1\xF0"
#define GBK_HARDWARE_TITLE      "\xD3\xB2\xBC\xFE\xD2\xEC\xB3\xA3"
#define GBK_HARDWARE_MSG        "\xB4\xAB\xB8\xD0\xC6\xF7\xBB\xF2\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xD2\xEC\xB3\xA3"
#define GBK_HARDWARE_TIP        "\xC7\xEB\xBC\xEC\xB2\xE9\xC1\xAC\xBD\xD3\xBA\xF3\xD6\xD8\xCA\xD4"
#define GBK_HEALTH_TITLE        "\xBD\xA1\xBF\xB5\xCC\xE1\xD0\xD1"
#define GBK_HEALTH_MSG          "\xB5\xB1\xC7\xB0\xB2\xCD\xCA\xB3\xD0\xE8\xD2\xAA\xD7\xA2\xD2\xE2"
#define GBK_HEALTH_TIP          "\xC7\xEB\xC8\xB7\xC8\xCF\xBA\xF3\xD4\xD9\xCA\xB3\xD3\xC3"
#define GBK_OK                  "\xC8\xB7\xB6\xA8"
#define GBK_PLACEHOLDER         "---"

#define SMART_LOGIN_WIFI_TIMEOUT_MS 15000U

typedef enum
{
    SMART_LOGIN_NONE = 0,
    SMART_LOGIN_ACC1,
    SMART_LOGIN_ACC2,
} smart_pending_login_t;

smart_plate_slot_t g_current_slots[SMART_PLATE_SLOT_COUNT];
meal_record_t g_records[SMART_PLATE_RECORD_COUNT];
int g_record_count = 0;
int g_next_record_id = 1;
int g_wifi_connected = 0;
int g_wifi_ready = 0;
char g_ip_addr[32] = "--";
char g_wifi_ip[32] = "--";
int g_last_upload_ok = 1;
int g_pending_count = 0;
static smart_user_t g_current_user = SMART_USER_GUEST;
static smart_pending_login_t g_pending_login = SMART_LOGIN_NONE;
static int g_login_wifi_connecting = 0;
static rt_tick_t g_login_wifi_start_tick = 0;

static void smart_plate_on_cloud_upload_result(int success);
static void smart_plate_show_login_wifi_status(void);

static void smart_plate_set_slot(smart_plate_slot_t *slot,
                                 int slot_id,
                                 const char *name,
                                 int weight_g,
                                 int temp_c,
                                 int kcal)
{
    memset(slot, 0, sizeof(*slot));
    slot->slot_id = slot_id;
    rt_strncpy(slot->food_name, name, sizeof(slot->food_name) - 1U);
    slot->weight_g = weight_g;
    slot->temp_c = temp_c;
    slot->kcal = kcal;
}

static int smart_plate_pending_record_count(void)
{
    return g_pending_count;
}

static void smart_plate_set_ip(const char *ip)
{
    if (ip == RT_NULL || ip[0] == '\0')
    {
        ip = "--";
    }

    rt_strncpy(g_ip_addr, ip, sizeof(g_ip_addr) - 1U);
    g_ip_addr[sizeof(g_ip_addr) - 1U] = '\0';
    rt_strncpy(g_wifi_ip, ip, sizeof(g_wifi_ip) - 1U);
    g_wifi_ip[sizeof(g_wifi_ip) - 1U] = '\0';
}

static int smart_plate_read_w0_ip(char *ip_buf, rt_size_t ip_buf_len)
{
    struct netdev *netdev = netdev_get_by_name("w0");
    const char *ip = RT_NULL;

    if (ip_buf == RT_NULL || ip_buf_len == 0U)
    {
        return -1;
    }

    ip_buf[0] = '\0';
    if (netdev == RT_NULL)
    {
        return -2;
    }

    ip = inet_ntoa(netdev->ip_addr);
    if (ip == RT_NULL || rt_strcmp(ip, "0.0.0.0") == 0)
    {
        return -3;
    }

    rt_strncpy(ip_buf, ip, ip_buf_len - 1U);
    ip_buf[ip_buf_len - 1U] = '\0';
    return 0;
}

static int smart_plate_refresh_wifi_state(void)
{
    char ip_buf[32];

    if (rt_wlan_is_connected() == RT_TRUE &&
        smart_plate_read_w0_ip(ip_buf, sizeof(ip_buf)) == 0)
    {
        g_wifi_ready = 1;
        g_wifi_connected = 1;
        smart_plate_set_ip(ip_buf);
        smart_plate_state_set_wifi_connected(ip_buf);
        return 1;
    }

    g_wifi_ready = 0;
    g_wifi_connected = 0;
    smart_plate_set_ip("--");
    smart_plate_state_set_wifi_disconnected();
    return 0;
}

static void tjc_set_save_step(const char *text)
{
    tjc_set_text("p2_step", text);
    tjc_set_text("p2_msg", text);
}

static void tjc_set_bar_timed(const char *bar_name, int start, int end, int duration_ms)
{
    const int steps = 5;
    int delay_ms = duration_ms / steps;

    if (bar_name == RT_NULL)
    {
        return;
    }

    if (delay_ms <= 0)
    {
        delay_ms = 1;
    }

    for (int i = 1; i <= steps; ++i)
    {
        const int value = start + ((end - start) * i) / steps;
        tjc_set_num(bar_name, value);
        rt_thread_mdelay(delay_ms);
    }
}

static void tjc_show_save_page2_start(void)
{
    tjc_send_page("page2");
    rt_thread_mdelay(80);
    tjc_set_text("p2_title", GBK_SAVE_SAVING);
    tjc_set_save_step(GBK_SAVE_LOCAL);
    tjc_set_num("p2_bar", 0);
}

void tjc_update_page0_wifi_status(void)
{
    smart_plate_refresh_wifi_state();
    tjc_set_text("wifi_status", g_wifi_ready ? GBK_WIFI_CONNECTED : GBK_WIFI_DISCONNECTED);
}

static void tjc_show_page4_wifi_status(void)
{
    char ip_text[48];

    smart_plate_refresh_wifi_state();
    rt_snprintf(ip_text, sizeof(ip_text), "IP:%s", g_wifi_ready ? g_wifi_ip : "--");
    tjc_set_text("wifi_name", GBK_P7_NAME_DEFAULT);
    tjc_set_text("wifi_msg", g_wifi_ready ? GBK_CONNECTED_ONLY : GBK_P7_MSG_DISCONNECTED);
    tjc_set_text("ip_txt", ip_text);
    tjc_set_text("wifi_status", g_wifi_ready ? GBK_WIFI_CONNECTED : GBK_WIFI_DISCONNECTED);
    tjc_set_text("p4_connect", g_wifi_ready ? GBK_CONNECTED_ONLY : GBK_WIFI_TO_CONN);
}

static void tjc_show_page7_wifi_status(const char *msg, const char *ip)
{
    char ip_text[48];

    rt_snprintf(ip_text, sizeof(ip_text), "IP:%s", (ip != RT_NULL && ip[0] != '\0') ? ip : "--");
    tjc_set_text("p7_name", GBK_P7_NAME_DEFAULT);
    tjc_set_text("p7_msg", (msg != RT_NULL) ? msg : (g_wifi_ready ? GBK_CONNECTED_ONLY : GBK_P7_MSG_DISCONNECTED));
    tjc_set_text("p7_ip", ip_text);
}

void tjc_show_wifi_connecting(void)
{
    smart_plate_state_set_wifi_connecting();
    tjc_set_text("wifi_msg", GBK_WIFI_CONNECTING);
    tjc_set_text("ip_txt", "IP:--");
}

void tjc_show_wifi_connected(const char *ip)
{
    char ip_text[48];

    rt_snprintf(ip_text, sizeof(ip_text), "IP:%s", (ip != RT_NULL) ? ip : "--");
    tjc_set_text("wifi_msg", GBK_CONNECTED_ONLY);
    tjc_set_text("ip_txt", ip_text);
    tjc_set_text("wifi_name", GBK_P7_NAME_DEFAULT);
    tjc_set_text("wifi_status", GBK_WIFI_CONNECTED);
    tjc_set_text("p4_connect", GBK_CONNECTED_ONLY);
}

void tjc_show_wifi_failed(void)
{
    tjc_set_text("wifi_msg", GBK_CONNECT_FAILED);
    tjc_set_text("ip_txt", "IP:--");
    tjc_set_text("wifi_name", GBK_P7_NAME_DEFAULT);
    tjc_set_text("wifi_status", GBK_WIFI_DISCONNECTED);
}

void tjc_show_page6_status(void)
{
    char cache_text[32];
    char ip_text[48];
    int pending;

    smart_plate_refresh_wifi_state();
    pending = smart_plate_pending_record_count();

    tjc_set_text("stat_wifi", g_wifi_ready ? GBK_WIFI_STAT_ON : GBK_WIFI_STAT_OFF);
    tjc_set_text("stat_cloud", (g_wifi_ready && g_last_upload_ok && pending == 0) ?
            GBK_CLOUD_OK : GBK_CLOUD_PENDING);

    rt_snprintf(cache_text, sizeof(cache_text), "%s%d%s", GBK_PENDING_PREFIX, pending, GBK_ITEM_SUFFIX);
    tjc_set_text("stat_cache", cache_text);

    rt_snprintf(ip_text, sizeof(ip_text), "IP: %s", g_wifi_ready ? g_wifi_ip : "--");
    tjc_set_text("stat_ip", ip_text);
}

void tjc_show_save_local_progress(void)
{
    tjc_set_text("p2_title", GBK_SAVE_SAVING);
    tjc_set_save_step(GBK_SAVE_LOCAL);
    tjc_set_bar_timed("p2_bar", 0, 30, 300);
}

void tjc_show_save_check_network(void)
{
    tjc_set_save_step(GBK_SAVE_NET_CHECK);
    tjc_set_bar_timed("p2_bar", 30, 50, 300);
}

void tjc_show_save_uploading(void)
{
    tjc_set_save_step(GBK_SAVE_UPLOAD);
    tjc_set_num("p2_bar", 80);
}

void tjc_show_save_upload_success(void)
{
    tjc_set_text("p2_title", GBK_SAVE_SUCCESS);
    tjc_set_save_step(GBK_SAVE_SYNCED);
    tjc_set_num("p2_bar", 100);
    tjc_set_text("wifi_status", GBK_WIFI_CONNECTED);
}

void tjc_show_save_upload_failed(void)
{
    tjc_set_text("p2_title", GBK_SAVE_UPLOAD_FAILED);
    tjc_set_save_step(GBK_SAVE_RETRY);
    tjc_set_num("p2_bar", 100);
}

void tjc_show_save_pending_no_wifi(void)
{
    tjc_set_text("p2_title", GBK_SAVE_LOCAL_ONLY);
    tjc_set_save_step(GBK_SAVE_PENDING);
    tjc_set_num("p2_bar", 100);
    tjc_set_text("wifi_status", GBK_WIFI_DISCONNECTED);
}

static void smart_plate_show_box_after(void)
{
    tjc_send_page("box_after");
    rt_thread_mdelay(80);
    tjc_set_text("baf_title", GBK_AFTER_TITLE);
    tjc_set_text("baf_msg", GBK_AFTER_MSG);
    tjc_set_text("baf_again", GBK_AFTER_AGAIN);
    tjc_set_text("baf_later", GBK_LATER);
}

static void tjc_show_save_need_before_after(void)
{
    smart_plate_show_box_after();
}

static void smart_plate_show_box_towifi(void)
{
    tjc_send_page("box_towifi");
    rt_thread_mdelay(80);
    tjc_set_text("btw_title", GBK_WIFI_TO_TITLE);
    tjc_set_text("btw_msg", GBK_WIFI_TO_MSG);
    tjc_set_text("btw_conn", GBK_WIFI_TO_CONN);
    tjc_set_text("btw_later", GBK_LATER);
}

static void smart_plate_show_box_towifi2(void)
{
    tjc_send_page("box_towifi_2");
    rt_thread_mdelay(80);
    tjc_set_text("btw2_title", GBK_LOGIN_WIFI_TITLE);
    tjc_set_text("btw2_msg", GBK_LOGIN_WIFI_MSG);
    tjc_set_text("btw2_conn", GBK_WIFI_TO_CONN);
    tjc_set_text("btw2_cancel", GBK_CANCEL);
}

static void smart_plate_show_box_standard(void)
{
    tjc_send_page("box_standard");
    rt_thread_mdelay(80);
    tjc_set_num("bs_bar", 0);
}

void smart_plate_show_box_account(void)
{
    tjc_send_page("box_account");
    rt_thread_mdelay(80);
    tjc_set_text("bac_title", GBK_ACCOUNT_TITLE);
    tjc_set_text("bac_tip", GBK_ACCOUNT_TIP);
    tjc_set_text("bac_acc1", GBK_ELDER_ACCOUNT);
    tjc_set_text("bac_acc2", GBK_WORKER_ACCOUNT);
    tjc_set_text("bac_guest", GBK_GUEST_LOGIN);
    tjc_set_text("bac_back", GBK_BACK);
}

static void smart_plate_clear_login_state(void)
{
    g_pending_login = SMART_LOGIN_NONE;
    g_login_wifi_connecting = 0;
    g_login_wifi_start_tick = 0;
}

static void smart_plate_set_user(smart_user_t user)
{
    g_current_user = user;
    smart_plate_clear_login_state();
    rt_kprintf("[SMART] user=%d\n", (int)g_current_user);
    smart_plate_show_box_standard();
}

static smart_user_t smart_plate_user_from_login(smart_pending_login_t login)
{
    return (login == SMART_LOGIN_ACC2) ? SMART_USER_WORKER : SMART_USER_ELDER;
}

const char *smart_plate_get_user_type(void)
{
    switch (g_current_user)
    {
    case SMART_USER_ELDER:
        return "elder";
    case SMART_USER_WORKER:
        return "worker";
    case SMART_USER_GUEST:
    default:
        return "guest";
    }
}

static void smart_plate_complete_pending_login(void)
{
    smart_pending_login_t login = g_pending_login;

    if (login == SMART_LOGIN_NONE)
    {
        return;
    }

    rt_kprintf("[SMART] login wifi ready, account=%d\n", (int)login);
    smart_plate_set_user(smart_plate_user_from_login(login));
}

static void smart_plate_show_login_wifi_status(void)
{
    if (smart_plate_refresh_wifi_state())
    {
        tjc_show_page7_wifi_status(g_login_wifi_connecting ? GBK_P7_MSG_CONNECTED : GBK_CONNECTED_ONLY, g_wifi_ip);
        if (g_pending_login != SMART_LOGIN_NONE)
        {
            smart_plate_complete_pending_login();
        }
        return;
    }

    if (g_login_wifi_connecting)
    {
        rt_tick_t now_tick = rt_tick_get();
        uint32_t elapsed_ms = (uint32_t)((now_tick - g_login_wifi_start_tick) * 1000U / RT_TICK_PER_SECOND);

        if (elapsed_ms >= SMART_LOGIN_WIFI_TIMEOUT_MS)
        {
            g_login_wifi_connecting = 0;
            tjc_show_page7_wifi_status(GBK_P7_MSG_FAILED, "--");
            rt_kprintf("[SMART] login wifi connect timeout\n");
        }
        else
        {
            tjc_show_page7_wifi_status(GBK_P7_MSG_CONNECTING, "--");
        }
    }
    else
    {
        tjc_show_page7_wifi_status(GBK_P7_MSG_DISCONNECTED, "--");
    }
}

static void smart_plate_handle_login_request(smart_pending_login_t login)
{
    if (smart_plate_refresh_wifi_state())
    {
        g_pending_login = login;
        smart_plate_complete_pending_login();
        return;
    }

    g_pending_login = login;
    g_login_wifi_connecting = 0;
    g_login_wifi_start_tick = 0;
    rt_kprintf("[SMART] login needs wifi, account=%d\n", (int)login);
    smart_plate_show_box_towifi2();
}

static void smart_plate_show_page7(void)
{
    tjc_send_page("page7");
    rt_thread_mdelay(80);
    smart_plate_show_login_wifi_status();
}

void smart_plate_show_weight_error(smart_weight_event_t event)
{
    const char *title = GBK_WEIGHT_TITLE;
    const char *msg = GBK_WEIGHT_MSG;
    const char *tip = GBK_WEIGHT_TIP;

    switch (event)
    {
    case SMART_WEIGHT_NEGATIVE:
        msg = GBK_WEIGHT_NEG_MSG;
        tip = GBK_WEIGHT_NEG_TIP;
        break;
    case SMART_WEIGHT_OVERLOAD:
        title = GBK_WEIGHT_OVER_TITLE;
        msg = GBK_WEIGHT_OVER_MSG;
        tip = GBK_WEIGHT_OVER_TIP;
        break;
    case SMART_WEIGHT_UNSTABLE:
        title = GBK_WEIGHT_UNST_TITLE;
        msg = GBK_WEIGHT_UNST_MSG;
        tip = GBK_WEIGHT_UNST_TIP;
        break;
    case SMART_WEIGHT_PLATE_MOVED:
        title = GBK_WEIGHT_MOVED_TITLE;
        msg = GBK_WEIGHT_MOVED_MSG;
        tip = GBK_WEIGHT_MOVED_TIP;
        break;
    default:
        break;
    }

    tjc_send_page("box_weight");
    rt_thread_mdelay(80);
    tjc_set_text("bw_title", title);
    tjc_set_text("bw_msg", msg);
    tjc_set_text("bw_tip", tip);
    tjc_set_text("bw_zero", GBK_WEIGHT_ZERO);
    tjc_set_text("bw_retry", GBK_WEIGHT_RETRY);
    tjc_set_text("bw_back", GBK_BACK);
}

static void smart_plate_show_box_weight(void)
{
    tjc_send_page("box_weight");
    rt_thread_mdelay(80);
    tjc_set_text("bw_title", GBK_WEIGHT_TITLE);
    tjc_set_text("bw_msg", GBK_WEIGHT_MSG);
    tjc_set_text("bw_tip", GBK_WEIGHT_TIP);
    tjc_set_text("bw_zero", GBK_WEIGHT_ZERO);
    tjc_set_text("bw_retry", GBK_WEIGHT_RETRY);
    tjc_set_text("bw_back", GBK_BACK);
}

static void smart_plate_show_box_vision(void)
{
    tjc_send_page("box_vision");
    rt_thread_mdelay(80);
    tjc_set_text("bv_title", GBK_VISION_TITLE);
    tjc_set_text("bv_msg", GBK_VISION_MSG);
    tjc_set_text("bv_tip", GBK_VISION_TIP);
    tjc_set_text("bv_retry", GBK_WEIGHT_RETRY);
    tjc_set_text("bv_back", GBK_BACK);
}

static void smart_plate_show_box_hardware(void)
{
    tjc_send_page("box_hardware");
    rt_thread_mdelay(80);
    tjc_set_text("bhw_title", GBK_HARDWARE_TITLE);
    tjc_set_text("bhw_msg", GBK_HARDWARE_MSG);
    tjc_set_text("bhw_tip", GBK_HARDWARE_TIP);
    tjc_set_text("bhw_retry", GBK_WEIGHT_RETRY);
    tjc_set_text("bhw_back", GBK_BACK);
}

static void smart_plate_handle_zero_cal(void)
{
    int ret = smart_plate_zero_cal_start();

    if (ret != 0)
    {
        rt_kprintf("[SMART] ZERO_CAL send failed ret=%d\n", ret);
        smart_plate_show_box_hardware();
        return;
    }

    rt_kprintf("[SMART] ZERO_CAL sent, run bs_bar\n");
    for (int value = 0; value <= 100; value += 4)
    {
        tjc_set_num("bs_bar", value);
        rt_thread_mdelay(120);
    }

    tjc_set_num("bs_bar", 100);
    tjc_return_page0_and_refresh();
}

static void smart_plate_show_box_health(const char *title, const char *msg, const char *tip)
{
    tjc_send_page("box_health");
    rt_thread_mdelay(80);
    tjc_set_text("bh_title", (title != RT_NULL) ? title : GBK_HEALTH_TITLE);
    tjc_set_text("bh_msg", (msg != RT_NULL) ? msg : GBK_HEALTH_MSG);
    tjc_set_text("bh_tip", (tip != RT_NULL) ? tip : GBK_HEALTH_TIP);
    tjc_set_text("bh_ok", GBK_OK);
    tjc_set_text("bh_back", GBK_BACK);
}

static int smart_plate_calc_consumed_slot(const smart_plate_slot_sample_t *before,
                                          const smart_plate_slot_sample_t *after,
                                          int *consumed_g)
{
    int weight_delta = 0;

    if (consumed_g != RT_NULL)
    {
        *consumed_g = 0;
    }

    if (before == RT_NULL || after == RT_NULL || !before->valid || !after->valid)
    {
        return 0;
    }

    weight_delta = before->weight_g - after->weight_g;
    if (weight_delta < 0)
    {
        weight_delta = 0;
    }

    if (consumed_g != RT_NULL)
    {
        *consumed_g = weight_delta;
    }

    if (before->weight_g <= 0)
    {
        return 0;
    }

    return (before->kcal * weight_delta) / before->weight_g;
}

static void smart_plate_save_state_record(const smart_plate_state_t *state, int synced)
{
    if (g_record_count < SMART_PLATE_RECORD_COUNT)
    {
        ++g_record_count;
    }

    for (int i = g_record_count - 1; i > 0; --i)
    {
        g_records[i] = g_records[i - 1];
    }

    memset(&g_records[0], 0, sizeof(g_records[0]));
    g_records[0].record_id = g_next_record_id++;
    rt_strncpy(g_records[0].time_str, GBK_TIME_SAMPLE, sizeof(g_records[0].time_str) - 1U);
    g_records[0].synced = synced ? 1 : 0;

    if (state != RT_NULL && state->before_valid && state->after_valid)
    {
        g_records[0].total_kcal = state->total_consumed_kcal;
        for (int i = 0; i < SMART_PLATE_SLOT_COUNT; ++i)
        {
            const smart_plate_slot_sample_t *before = &state->slots[i].sample[SMART_PLATE_SAMPLE_BEFORE];
            const smart_plate_slot_sample_t *after = &state->slots[i].sample[SMART_PLATE_SAMPLE_AFTER];
            int consumed_g = 0;
            int consumed_kcal = smart_plate_calc_consumed_slot(before, after, &consumed_g);

            g_records[0].slots[i].slot_id = i;
            rt_strncpy(g_records[0].slots[i].food_name,
                       before->food_name_gbk,
                       sizeof(g_records[0].slots[i].food_name) - 1U);
            g_records[0].slots[i].weight_g = consumed_g;
            g_records[0].slots[i].temp_c = after->temp_c;
            g_records[0].slots[i].kcal = consumed_kcal;
        }
    }
    else
    {
        memcpy(g_records[0].slots, g_current_slots, sizeof(g_records[0].slots));
        for (int i = 0; i < SMART_PLATE_SLOT_COUNT; ++i)
        {
            g_records[0].total_kcal += g_current_slots[i].kcal;
        }
    }
}

static void smart_plate_mark_latest_record_synced(int synced)
{
    if (g_record_count > 0)
    {
        g_records[0].synced = synced ? 1 : 0;
    }
}

void smart_plate_ui_init(void)
{
    smart_plate_state_init();
    smart_plate_set_slot(&g_current_slots[0], 0, GBK_RICE, 239, 45, 311);
    smart_plate_set_slot(&g_current_slots[1], 1, GBK_POTATO, 67, 39, 80);
    smart_plate_set_slot(&g_current_slots[2], 2, GBK_ONION_PORK, 75, 42, 75);
    smart_plate_set_slot(&g_current_slots[3], 3, GBK_BEAN_SPROUTS, 61, 38, 21);
    rt_strncpy(g_ip_addr, "--", sizeof(g_ip_addr) - 1U);
    rt_strncpy(g_wifi_ip, "--", sizeof(g_wifi_ip) - 1U);
    g_wifi_connected = 0;
    g_wifi_ready = 0;
    smart_plate_clear_login_state();
    g_last_upload_ok = 1;
    g_pending_count = 0;
    smart_plate_state_set_wifi_disconnected();
    smart_plate_state_set_cloud_state(PLATE_CLOUD_IDLE);
    smart_plate_state_set_pending_count(0);
    cloud_upload_set_result_callback(smart_plate_on_cloud_upload_result);
}

void tjc_refresh_page0_from_state(void)
{
    smart_plate_state_t state;
    int sample_id;
    int sample_valid;
    int total_kcal = 0;

    smart_plate_state_get_copy(&state);
    sample_id = state.current_display_sample;
    sample_valid = (sample_id == SMART_PLATE_SAMPLE_AFTER) ? state.after_valid : state.before_valid;

    for (int i = 0; i < SMART_PLATE_SLOT_COUNT; ++i)
    {
        const smart_plate_slot_sample_t *sample = RT_NULL;
        tjc_food_info_t food = {
            .name = GBK_PLACEHOLDER,
            .weight_g = 0,
            .temp_c = 0,
            .kcal = 0,
        };

        if (sample_valid && sample_id >= 0 && sample_id < SMART_PLATE_SAMPLE_NUM)
        {
            sample = &state.slots[i].sample[sample_id];
            if (sample->valid)
            {
                food.name = sample->food_name_gbk;
                food.weight_g = sample->weight_g;
                food.temp_c = sample->temp_c;
                food.kcal = sample->kcal;
            }
        }

        smart_plate_set_slot(&g_current_slots[i], i, food.name, food.weight_g, food.temp_c, food.kcal);
        tjc_show_food_slot(i, &food);
        total_kcal += food.kcal;
    }

    tjc_show_food_kcal_total(total_kcal);
    tjc_update_page0_wifi_status();
}

void tjc_return_page0_and_refresh(void)
{
    tjc_send_page("page0");
    rt_thread_mdelay(100);
    tjc_refresh_page0_from_state();
}

void smart_plate_ui_show_current_meal(void)
{
    tjc_refresh_page0_from_state();
}

void smart_plate_handle_start(void)
{
    int sample_id = smart_plate_state_next_start_sample_id();
    int request_ret = smart_plate_request_ai_sample(sample_id);

    if (request_ret == -RT_EBUSY)
    {
        rt_kprintf("[SMART] AI recognition already running\n");
        return;
    }

    if (request_ret != RT_EOK)
    {
        rt_kprintf("[SMART] AI recognition request failed ret=%d\n", request_ret);
        return;
    }

    tjc_set_num("p1_bar", 0);
#if SMART_PLATE_TJC_VERBOSE_LOG
    rt_kprintf("[TJC SCR] p1 progress 25\n");
#endif
    tjc_set_text("p1_step", GBK_START_CAPTURE);
    tjc_set_bar_timed("p1_bar", 0, 25, 350);
#if SMART_PLATE_TJC_VERBOSE_LOG
    rt_kprintf("[TJC SCR] p1 progress 55\n");
#endif
    tjc_set_text("p1_step", GBK_START_INFER);
    tjc_set_bar_timed("p1_bar", 25, 55, 350);
#if SMART_PLATE_TJC_VERBOSE_LOG
    rt_kprintf("[TJC SCR] p1 progress 80\n");
#endif
    tjc_set_text("p1_step", GBK_START_FUSION);
    tjc_set_bar_timed("p1_bar", 55, 80, 350);
#if SMART_PLATE_TJC_VERBOSE_LOG
    rt_kprintf("[TJC SCR] p1 progress 100\n");
#endif
    tjc_set_text("p1_step", GBK_START_DONE);
    tjc_set_bar_timed("p1_bar", 80, 100, 250);
}

static void smart_plate_handle_ai_sample_done(void)
{
    smart_plate_state_t snapshot;

    tjc_return_page0_and_refresh();

    if (smart_plate_state_snapshot(&snapshot) == RT_EOK &&
        snapshot.before_valid &&
        !snapshot.after_valid &&
        !snapshot.allergy_check_sent)
    {
        int allergy_ret = cloud_upload_request_allergy_check_async();
        if (allergy_ret == RT_EOK)
        {
            smart_plate_state_set_allergy_check_sent(1);
        }
        else
        {
            rt_kprintf("allergy check request failed ret=%d\n", allergy_ret);
        }
    }
}

void smart_plate_handle_save(void)
{
    int upload_req_ret = 0;
    smart_plate_state_t snapshot;

    if (smart_plate_state_snapshot(&snapshot) != RT_EOK ||
        !snapshot.before_valid ||
        !snapshot.after_valid)
    {
        tjc_show_save_need_before_after();
        rt_kprintf("[SMART] save skipped: before/after not ready\n");
        return;
    }

    tjc_show_save_page2_start();
    tjc_show_save_local_progress();

    tjc_show_save_check_network();

    if (!smart_plate_refresh_wifi_state())
    {
        smart_plate_save_state_record(&snapshot, 0);
        g_last_upload_ok = 0;
        g_pending_count = 1;
        smart_plate_state_set_cloud_state(PLATE_CLOUD_PENDING);
        smart_plate_state_set_pending_count(g_pending_count);
        tjc_show_save_pending_no_wifi();
        rt_thread_mdelay(600);
        smart_plate_show_box_towifi();
        return;
    }

    tjc_show_save_uploading();
    smart_plate_save_state_record(&snapshot, 0);
    g_pending_count = 1;
    smart_plate_state_set_cloud_state(PLATE_CLOUD_UPLOADING);
    smart_plate_state_set_pending_count(g_pending_count);
    upload_req_ret = cloud_upload_request_state_async();
    if (upload_req_ret != RT_EOK)
    {
        rt_kprintf("cloud upload failed\n");
        g_last_upload_ok = 0;
        g_pending_count = 1;
        smart_plate_state_set_upload_result(0);
        tjc_show_save_upload_failed();
    }
}

void smart_plate_handle_hist(void)
{
    char obj[16];
    char kcal_text[24];

    if (g_record_count <= 0)
    {
        tjc_set_text("h0_time", GBK_NO_RECORD);
        tjc_set_text("h0_kcal", "-- kcal");
        tjc_set_text("h0_sync", "--");
        for (int i = 1; i < SMART_PLATE_RECORD_COUNT; ++i)
        {
            rt_snprintf(obj, sizeof(obj), "h%d_time", i);
            tjc_set_text(obj, "");
            rt_snprintf(obj, sizeof(obj), "h%d_kcal", i);
            tjc_set_text(obj, "");
            rt_snprintf(obj, sizeof(obj), "h%d_sync", i);
            tjc_set_text(obj, "");
        }
        return;
    }

    for (int i = 0; i < SMART_PLATE_RECORD_COUNT; ++i)
    {
        rt_snprintf(obj, sizeof(obj), "h%d_time", i);
        tjc_set_text(obj, (i < g_record_count) ? g_records[i].time_str : "");

        rt_snprintf(obj, sizeof(obj), "h%d_kcal", i);
        if (i < g_record_count)
        {
            rt_snprintf(kcal_text, sizeof(kcal_text), "%d kcal", g_records[i].total_kcal);
            tjc_set_text(obj, kcal_text);
        }
        else
        {
            tjc_set_text(obj, "");
        }

        rt_snprintf(obj, sizeof(obj), "h%d_sync", i);
        tjc_set_text(obj, (i < g_record_count) ? (g_records[i].synced ? GBK_SYNCED : GBK_PENDING) : "");
    }
}

void smart_plate_handle_stat(void)
{
    tjc_show_page6_status();
}

int smart_plate_wifi_connect(const char *ssid, const char *password)
{
    rt_err_t ret;
    uint32_t waited_ms = 0U;

    if (ssid == RT_NULL)
    {
        ssid = SMART_PLATE_WIFI_SSID;
    }
    if (password == RT_NULL)
    {
        password = SMART_PLATE_WIFI_PASS;
    }

    ret = rt_wlan_connect(ssid, password);
    if (ret != RT_EOK && ret != -RT_EBUSY)
    {
        smart_plate_refresh_wifi_state();
        return -1;
    }

    while (waited_ms < 15000U)
    {
        if (smart_plate_refresh_wifi_state())
        {
            return 0;
        }
        rt_thread_mdelay(200);
        waited_ms += 200U;
    }

    return smart_plate_refresh_wifi_state() ? 0 : -2;
}

void smart_plate_handle_wifi_connect(void)
{
    if (g_pending_login != SMART_LOGIN_NONE)
    {
        rt_err_t ret;

        tjc_send_page("page7");
        rt_thread_mdelay(80);
        g_login_wifi_connecting = 1;
        g_login_wifi_start_tick = rt_tick_get();
        smart_plate_state_set_wifi_connecting();
        tjc_show_page7_wifi_status(GBK_P7_MSG_CONNECTING, "--");

        ret = rt_wlan_connect(SMART_PLATE_WIFI_SSID, SMART_PLATE_WIFI_PASS);
        if (ret != RT_EOK && ret != -RT_EBUSY)
        {
            g_login_wifi_connecting = 0;
            smart_plate_refresh_wifi_state();
            tjc_show_page7_wifi_status(GBK_P7_MSG_FAILED, "--");
            rt_kprintf("[SMART] login wifi connect start failed ret=%d\n", ret);
            return;
        }

        smart_plate_show_login_wifi_status();
        return;
    }

    tjc_show_wifi_connecting();

    if (smart_plate_wifi_connect(RT_NULL, RT_NULL) == 0)
    {
        if (g_pending_count == 0)
        {
            g_last_upload_ok = 1;
        }
        tjc_show_wifi_connected(g_wifi_ip);
    }
    else
    {
        g_last_upload_ok = 0;
        tjc_show_wifi_failed();
    }
}

static void smart_plate_on_cloud_upload_result(int success)
{
    if (success)
    {
        smart_plate_refresh_wifi_state();
        g_last_upload_ok = 1;
        g_pending_count = 0;
        smart_plate_state_set_upload_result(1);
        smart_plate_mark_latest_record_synced(1);
        tjc_show_save_upload_success();
    }
    else
    {
        g_last_upload_ok = 0;
        g_pending_count = 1;
        smart_plate_state_set_upload_result(0);
        smart_plate_mark_latest_record_synced(0);
        tjc_show_save_upload_failed();
    }
}

void smart_plate_check_temperature_warning(void)
{
    char warn_text[64];
    char temp_text[32];

    for (int i = 0; i < SMART_PLATE_SLOT_COUNT; ++i)
    {
        if (g_current_slots[i].temp_c >= 60)
        {
            tjc_send_page("page5");
            rt_snprintf(warn_text, sizeof(warn_text), "%d%s", i + 1, GBK_WARN_HIGH_SUFFIX);
            rt_snprintf(temp_text, sizeof(temp_text), "%s%d%s", GBK_WARN_TEMP_PREFIX, g_current_slots[i].temp_c, GBK_CELSIUS);
            tjc_set_text("warn_title", GBK_WARN_HIGH_TITLE);
            tjc_set_text("warn_msg", warn_text);
            tjc_set_text("warn_temp", temp_text);
            tjc_set_text("warn_tip", GBK_WARN_HIGH_TIP);
            return;
        }
        if (g_current_slots[i].temp_c > 0 && g_current_slots[i].temp_c < SMART_PLATE_ROOM_TEMP_C)
        {
            tjc_send_page("page5");
            rt_snprintf(warn_text, sizeof(warn_text), "%d%s", i + 1, GBK_WARN_LOW_SUFFIX);
            rt_snprintf(temp_text, sizeof(temp_text), "%s%d%s", GBK_WARN_TEMP_PREFIX, g_current_slots[i].temp_c, GBK_CELSIUS);
            tjc_set_text("warn_title", GBK_WARN_LOW_TITLE);
            tjc_set_text("warn_msg", warn_text);
            tjc_set_text("warn_temp", temp_text);
            tjc_set_text("warn_tip", GBK_WARN_LOW_TIP);
            return;
        }
    }
}

void smart_plate_show_allergy_warning(void)
{
    smart_plate_show_box_health(GBK_ALLERGY_TITLE, GBK_ALLERGY_MSG, GBK_ALLERGY_TIP);
}

void smart_plate_handle_action(smart_plate_action_t action)
{
    switch (action)
    {
    case SMART_PLATE_ACTION_START:
        smart_plate_handle_start();
        break;
    case SMART_PLATE_ACTION_SAVE:
        smart_plate_handle_save();
        break;
    case SMART_PLATE_ACTION_HIST:
        smart_plate_handle_hist();
        break;
    case SMART_PLATE_ACTION_STAT:
        smart_plate_handle_stat();
        break;
    case SMART_PLATE_ACTION_WIFI_CONNECT:
        smart_plate_handle_wifi_connect();
        break;
    case SMART_PLATE_ACTION_WIFI_STATUS:
        if (g_pending_login != SMART_LOGIN_NONE)
        {
            smart_plate_show_login_wifi_status();
        }
        else
        {
            tjc_send_page("page4");
            rt_thread_mdelay(80);
            tjc_show_page4_wifi_status();
        }
        break;
    case SMART_PLATE_ACTION_HOME:
        tjc_refresh_page0_from_state();
        break;
    case SMART_PLATE_ACTION_GUEST:
        smart_plate_set_user(SMART_USER_GUEST);
        break;
    case SMART_PLATE_ACTION_ACCOUNT:
        rt_kprintf("[SMART] ACCOUNT requested\n");
        break;
    case SMART_PLATE_ACTION_LOGIN_1:
        smart_plate_handle_login_request(SMART_LOGIN_ACC1);
        break;
    case SMART_PLATE_ACTION_LOGIN_2:
        smart_plate_handle_login_request(SMART_LOGIN_ACC2);
        break;
    case SMART_PLATE_ACTION_LOG_BACK:
        rt_kprintf("[SMART] LOG_BACK requested\n");
        break;
    case SMART_PLATE_ACTION_LOGIN_CANCEL:
        smart_plate_clear_login_state();
        rt_kprintf("[SMART] LCANCEL requested\n");
        break;
    case SMART_PLATE_ACTION_ZERO_CAL:
        smart_plate_handle_zero_cal();
        break;
    case SMART_PLATE_ACTION_BOX_AFTER:
        smart_plate_show_box_after();
        break;
    case SMART_PLATE_ACTION_BOX_TOWIFI:
        smart_plate_show_box_towifi();
        break;
    case SMART_PLATE_ACTION_BOX_TOWIFI2:
        smart_plate_show_box_towifi2();
        break;
    case SMART_PLATE_ACTION_BOX_ACCOUNT:
        smart_plate_show_box_account();
        break;
    case SMART_PLATE_ACTION_BOX_WEIGHT:
        smart_plate_show_box_weight();
        break;
    case SMART_PLATE_ACTION_BOX_VISION:
        smart_plate_show_box_vision();
        break;
    case SMART_PLATE_ACTION_BOX_HARDWARE:
        smart_plate_show_box_hardware();
        break;
    case SMART_PLATE_ACTION_BOX_HEALTH:
        smart_plate_show_box_health(RT_NULL, RT_NULL, RT_NULL);
        break;
    case SMART_PLATE_ACTION_PAGE7:
        smart_plate_show_page7();
        break;
    case SMART_PLATE_ACTION_LOGIN_1_WIFI_OFF:
        g_wifi_ready = 0;
        g_wifi_connected = 0;
        smart_plate_set_ip("--");
        smart_plate_state_set_wifi_disconnected();
        smart_plate_handle_login_request(SMART_LOGIN_ACC1);
        break;
    case SMART_PLATE_ACTION_LOGIN_2_WIFI_OFF:
        g_wifi_ready = 0;
        g_wifi_connected = 0;
        smart_plate_set_ip("--");
        smart_plate_state_set_wifi_disconnected();
        smart_plate_handle_login_request(SMART_LOGIN_ACC2);
        break;
    case SMART_PLATE_ACTION_LOGIN_1_WIFI_ON:
        smart_plate_set_ip("192.168.1.88");
        g_wifi_ready = 1;
        g_wifi_connected = 1;
        smart_plate_state_set_wifi_connected(g_wifi_ip);
        g_pending_login = SMART_LOGIN_ACC1;
        smart_plate_complete_pending_login();
        break;
    case SMART_PLATE_ACTION_LOGIN_2_WIFI_ON:
        smart_plate_set_ip("192.168.1.88");
        g_wifi_ready = 1;
        g_wifi_connected = 1;
        smart_plate_state_set_wifi_connected(g_wifi_ip);
        g_pending_login = SMART_LOGIN_ACC2;
        smart_plate_complete_pending_login();
        break;
    case SMART_PLATE_ACTION_WEIGHT_NEGATIVE:
        smart_plate_show_weight_error(SMART_WEIGHT_NEGATIVE);
        break;
    case SMART_PLATE_ACTION_WEIGHT_OVERLOAD:
        smart_plate_show_weight_error(SMART_WEIGHT_OVERLOAD);
        break;
    case SMART_PLATE_ACTION_WEIGHT_UNSTABLE:
        smart_plate_show_weight_error(SMART_WEIGHT_UNSTABLE);
        break;
    case SMART_PLATE_ACTION_WEIGHT_MOVED:
        smart_plate_show_weight_error(SMART_WEIGHT_PLATE_MOVED);
        break;
    case SMART_PLATE_ACTION_WARN_CHECK:
        smart_plate_check_temperature_warning();
        break;
    case SMART_PLATE_ACTION_AI_SAMPLE_DONE:
        smart_plate_handle_ai_sample_done();
        break;
    default:
        break;
    }
}
