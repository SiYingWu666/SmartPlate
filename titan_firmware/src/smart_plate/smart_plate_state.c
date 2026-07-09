#include "smart_plate_state.h"
#include <string.h>

static smart_plate_state_t g_plate_state;
static rt_mutex_t g_plate_state_mutex = RT_NULL;

static void smart_plate_state_lock(void)
{
    if (g_plate_state_mutex != RT_NULL)
    {
        rt_mutex_take(g_plate_state_mutex, RT_WAITING_FOREVER);
    }
}

static void smart_plate_state_unlock(void)
{
    if (g_plate_state_mutex != RT_NULL)
    {
        rt_mutex_release(g_plate_state_mutex);
    }
}

static void smart_plate_state_copy_text(char *dst, rt_size_t dst_size, const char *src)
{
    if (dst == RT_NULL || dst_size == 0U)
    {
        return;
    }

    if (src == RT_NULL)
    {
        src = "";
    }

    rt_strncpy(dst, src, dst_size - 1U);
    dst[dst_size - 1U] = '\0';
}

static void smart_plate_state_reset_unlocked(void)
{
    memset(&g_plate_state, 0, sizeof(g_plate_state));
    for (int i = 0; i < SMART_PLATE_SLOT_NUM; ++i)
    {
        g_plate_state.slots[i].slot_id = i;
    }

    g_plate_state.current_display_sample = SMART_PLATE_SAMPLE_BEFORE;
    g_plate_state.wifi_state = PLATE_WIFI_DISCONNECTED;
    g_plate_state.cloud_state = PLATE_CLOUD_IDLE;
    g_plate_state.last_upload_ok = 1;
    smart_plate_state_copy_text(g_plate_state.ip_addr, sizeof(g_plate_state.ip_addr), "--");
}

void smart_plate_state_init(void)
{
    if (g_plate_state_mutex == RT_NULL)
    {
        g_plate_state_mutex = rt_mutex_create("plate_st", RT_IPC_FLAG_FIFO);
    }

    smart_plate_state_lock();
    smart_plate_state_reset_unlocked();
    smart_plate_state_unlock();
}

static int smart_plate_state_sample_valid_unlocked(int sample_id)
{
    if (sample_id == SMART_PLATE_SAMPLE_BEFORE)
    {
        return g_plate_state.before_valid;
    }
    if (sample_id == SMART_PLATE_SAMPLE_AFTER)
    {
        return g_plate_state.after_valid;
    }

    return 0;
}

int smart_plate_state_has_display_data(void)
{
    int has_data;

    smart_plate_state_lock();
    has_data = smart_plate_state_sample_valid_unlocked(g_plate_state.current_display_sample);
    smart_plate_state_unlock();

    return has_data;
}

int smart_plate_state_get_display_sample(void)
{
    int sample_id;

    smart_plate_state_lock();
    sample_id = g_plate_state.current_display_sample;
    smart_plate_state_unlock();

    return sample_id;
}

int smart_plate_state_get_recognition_count(void)
{
    int count;

    smart_plate_state_lock();
    count = g_plate_state.recognition_count;
    smart_plate_state_unlock();

    return count;
}

void smart_plate_state_set_wifi_connecting(void)
{
    smart_plate_state_lock();
    g_plate_state.wifi_state = PLATE_WIFI_CONNECTING;
    smart_plate_state_copy_text(g_plate_state.ip_addr, sizeof(g_plate_state.ip_addr), "--");
    smart_plate_state_unlock();
}

void smart_plate_state_set_wifi_connected(const char *ip)
{
    smart_plate_state_lock();
    g_plate_state.wifi_state = PLATE_WIFI_GOT_IP;
    smart_plate_state_copy_text(g_plate_state.ip_addr, sizeof(g_plate_state.ip_addr), ip);
    smart_plate_state_unlock();
}

void smart_plate_state_set_wifi_disconnected(void)
{
    smart_plate_state_lock();
    g_plate_state.wifi_state = PLATE_WIFI_DISCONNECTED;
    smart_plate_state_copy_text(g_plate_state.ip_addr, sizeof(g_plate_state.ip_addr), "--");
    smart_plate_state_unlock();
}

void smart_plate_state_set_cloud_state(plate_cloud_state_t state)
{
    smart_plate_state_lock();
    g_plate_state.cloud_state = state;
    smart_plate_state_unlock();
}

void smart_plate_state_set_upload_result(int ok)
{
    smart_plate_state_lock();
    g_plate_state.last_upload_ok = ok ? 1 : 0;
    g_plate_state.cloud_state = ok ? PLATE_CLOUD_SYNCED : PLATE_CLOUD_FAILED;
    g_plate_state.pending_count = ok ? 0 : 1;
    smart_plate_state_unlock();
}

void smart_plate_state_set_pending_count(int pending_count)
{
    if (pending_count < 0)
    {
        pending_count = 0;
    }

    smart_plate_state_lock();
    g_plate_state.pending_count = pending_count;
    smart_plate_state_unlock();
}

void smart_plate_state_set_allergy_check_sent(int sent)
{
    smart_plate_state_lock();
    g_plate_state.allergy_check_sent = sent ? 1 : 0;
    smart_plate_state_unlock();
}

const smart_plate_state_t *smart_plate_state_get(void)
{
    return &g_plate_state;
}

void smart_plate_state_get_copy(smart_plate_state_t *out_state)
{
    if (out_state == RT_NULL)
    {
        return;
    }

    smart_plate_state_lock();
    *out_state = g_plate_state;
    smart_plate_state_unlock();
}

int smart_plate_state_snapshot(smart_plate_state_t *out_state)
{
    if (out_state == RT_NULL)
    {
        return -RT_EINVAL;
    }

    smart_plate_state_get_copy(out_state);
    return RT_EOK;
}

static void smart_plate_state_set_sample_unlocked(int sample_id,
                                                  int slot_id,
                                                  const char *food_name_gbk,
                                                  const char *food_name_utf8,
                                                  int weight_g,
                                                  int temp_c,
                                                  int kcal,
                                                  int confidence)
{
    smart_plate_slot_sample_t *sample;

    if (sample_id < 0 || sample_id >= SMART_PLATE_SAMPLE_NUM ||
        slot_id < 0 || slot_id >= SMART_PLATE_SLOT_NUM)
    {
        return;
    }

    sample = &g_plate_state.slots[slot_id].sample[sample_id];
    memset(sample, 0, sizeof(*sample));
    sample->valid = 1;
    smart_plate_state_copy_text(sample->food_name_gbk, sizeof(sample->food_name_gbk), food_name_gbk);
    smart_plate_state_copy_text(sample->food_name_utf8, sizeof(sample->food_name_utf8), food_name_utf8);
    sample->weight_g = weight_g;
    sample->temp_c = temp_c;
    sample->kcal = kcal;
    sample->confidence = confidence;
}

static void smart_plate_state_update_total_unlocked(int sample_id)
{
    int total = 0;

    for (int i = 0; i < SMART_PLATE_SLOT_NUM; ++i)
    {
        if (g_plate_state.slots[i].sample[sample_id].valid)
        {
            total += g_plate_state.slots[i].sample[sample_id].kcal;
        }
    }

    if (sample_id == SMART_PLATE_SAMPLE_BEFORE)
    {
        g_plate_state.total_kcal_before = total;
    }
    else if (sample_id == SMART_PLATE_SAMPLE_AFTER)
    {
        g_plate_state.total_kcal_after = total;
    }
}

static void smart_plate_state_update_consumed_unlocked(void)
{
    int total = 0;

    if (!g_plate_state.before_valid || !g_plate_state.after_valid)
    {
        g_plate_state.total_consumed_kcal = 0;
        return;
    }

    for (int i = 0; i < SMART_PLATE_SLOT_NUM; ++i)
    {
        const smart_plate_slot_sample_t *before = &g_plate_state.slots[i].sample[SMART_PLATE_SAMPLE_BEFORE];
        const smart_plate_slot_sample_t *after = &g_plate_state.slots[i].sample[SMART_PLATE_SAMPLE_AFTER];
        int consumed_g;

        if (!before->valid || !after->valid)
        {
            continue;
        }

        consumed_g = before->weight_g - after->weight_g;
        if (consumed_g < 0)
        {
            consumed_g = 0;
        }

        if (before->weight_g > 0)
        {
            total += (before->kcal * consumed_g) / before->weight_g;
        }
    }

    g_plate_state.total_consumed_kcal = total;
}

static void smart_plate_state_clear_meal_samples_unlocked(void)
{
    for (int i = 0; i < SMART_PLATE_SLOT_NUM; ++i)
    {
        memset(g_plate_state.slots[i].sample, 0, sizeof(g_plate_state.slots[i].sample));
        g_plate_state.slots[i].slot_id = i;
    }

    g_plate_state.before_valid = 0;
    g_plate_state.after_valid = 0;
    g_plate_state.current_display_sample = SMART_PLATE_SAMPLE_BEFORE;
    g_plate_state.total_kcal_before = 0;
    g_plate_state.total_kcal_after = 0;
    g_plate_state.total_consumed_kcal = 0;
    g_plate_state.allergy_check_sent = 0;
}

static int smart_plate_state_next_start_sample_id_unlocked(void)
{
    return (g_plate_state.recognition_count == 1) ?
            SMART_PLATE_SAMPLE_AFTER :
            SMART_PLATE_SAMPLE_BEFORE;
}

int smart_plate_state_next_start_sample_id(void)
{
    int sample_id;

    smart_plate_state_lock();
    sample_id = smart_plate_state_next_start_sample_id_unlocked();
    smart_plate_state_unlock();

    return sample_id;
}

void smart_plate_state_prepare_ai_sample(int sample_id)
{
    if (sample_id != SMART_PLATE_SAMPLE_BEFORE)
    {
        return;
    }

    smart_plate_state_lock();
    smart_plate_state_clear_meal_samples_unlocked();
    g_plate_state.recognition_count = 0;
    smart_plate_state_unlock();
}

int smart_plate_state_handle_start_samples(const smart_plate_slot_sample_t slots[SMART_PLATE_SLOT_NUM])
{
    if (slots == RT_NULL)
    {
        return -RT_EINVAL;
    }

    return smart_plate_state_handle_start_samples_at(smart_plate_state_next_start_sample_id(), slots);
}

int smart_plate_state_handle_start_samples_at(int sample_id,
                                              const smart_plate_slot_sample_t slots[SMART_PLATE_SLOT_NUM])
{
    int valid_count = 0;

    if (slots == RT_NULL ||
        sample_id < SMART_PLATE_SAMPLE_BEFORE ||
        sample_id > SMART_PLATE_SAMPLE_AFTER)
    {
        return -RT_EINVAL;
    }

    smart_plate_state_lock();

    if (sample_id == SMART_PLATE_SAMPLE_BEFORE)
    {
        smart_plate_state_clear_meal_samples_unlocked();
        g_plate_state.recognition_count = 1;
    }
    else
    {
        g_plate_state.recognition_count = 2;
    }

    for (int slot = 0; slot < SMART_PLATE_SLOT_NUM; ++slot)
    {
        smart_plate_slot_sample_t *sample = &g_plate_state.slots[slot].sample[sample_id];

        if (slots[slot].valid)
        {
            smart_plate_state_set_sample_unlocked(sample_id,
                                                  slot,
                                                  slots[slot].food_name_gbk,
                                                  slots[slot].food_name_utf8,
                                                  slots[slot].weight_g,
                                                  slots[slot].temp_c,
                                                  slots[slot].kcal,
                                                  slots[slot].confidence);
            ++valid_count;
        }
        else
        {
            memset(sample, 0, sizeof(*sample));
        }
    }

    if (sample_id == SMART_PLATE_SAMPLE_BEFORE)
    {
        g_plate_state.before_valid = (valid_count > 0) ? 1 : 0;
    }
    else
    {
        g_plate_state.after_valid = (valid_count > 0) ? 1 : 0;
    }

    g_plate_state.current_display_sample = sample_id;
    smart_plate_state_update_total_unlocked(sample_id);
    smart_plate_state_update_consumed_unlocked();
    smart_plate_state_unlock();

    return sample_id;
}
