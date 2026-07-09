/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-17     SrAg       the first version
 */
#include "tjc.h"
#include <rtdevice.h>
#include <string.h>
#include <stdio.h>
#include "smart_plate_log_config.h"

#define TJC_UART_NAME       "uart0"
#define TJC_BAUD_RATE       BAUD_RATE_115200
#define TJC_CMD_LOG_ENABLE  SMART_PLATE_TJC_VERBOSE_LOG
#define TJC_UART_PROBE_ENABLE 1
static int temp_alarm_state[TJC_MAX_FOOD_NUM] = {-1, -1, -1, -1};
static rt_device_t tjc_uart = RT_NULL;

static const char *tjc_food_name_obj(int index)
{
    static const char *const objs[TJC_MAX_FOOD_NUM] = {
        "s0_food", "s1_food", "s2_food", "s3_food",
    };

    return (index >= 0 && index < TJC_MAX_FOOD_NUM) ? objs[index] : RT_NULL;
}

static const char *tjc_food_weight_obj(int index)
{
    static const char *const objs[TJC_MAX_FOOD_NUM] = {
        "s0_w", "s1_w", "s2_w", "s3_w",
    };

    return (index >= 0 && index < TJC_MAX_FOOD_NUM) ? objs[index] : RT_NULL;
}

static const char *tjc_food_temp_obj(int index)
{
    static const char *const objs[TJC_MAX_FOOD_NUM] = {
        "s0_temp", "s1_temp", "s2_temp", "s3_temp",
    };

    return (index >= 0 && index < TJC_MAX_FOOD_NUM) ? objs[index] : RT_NULL;
}

static void tjc_uart_write_raw(const char *data, rt_size_t len)
{
    struct rt_serial_device *serial = (struct rt_serial_device *)tjc_uart;

    if (serial == RT_NULL || serial->ops == RT_NULL || serial->ops->putc == RT_NULL)
    {
        return;
    }

    for (rt_size_t i = 0; i < len; ++i)
    {
        serial->ops->putc(serial, data[i]);
    }
}

int tjc_read_byte(uint8_t *byte)
{
    char ch;

    if (tjc_uart == RT_NULL || byte == RT_NULL)
    {
        return 0;
    }

    if (rt_device_read(tjc_uart, 0, &ch, 1) != 1U)
    {
        return 0;
    }

    *byte = (uint8_t)ch;
    return 1;
}

/* 淘晶驰/Nextion 类串口屏指令结束符：0xFF 0xFF 0xFF */
static void tjc_send_end(void)
{
    const char end[3] = {(char)0xFF, (char)0xFF, (char)0xFF};

    if (tjc_uart != RT_NULL)
    {
        tjc_uart_write_raw(end, sizeof(end));
    }
}

/* 发送一条完整指令 */
static void tjc_send_cmd(const char *cmd)
{
    if (tjc_uart == RT_NULL || cmd == RT_NULL)
    {
        return;
    }

    tjc_uart_write_raw(cmd, rt_strlen(cmd));
    tjc_send_end();

#if TJC_CMD_LOG_ENABLE
    rt_kprintf("[TJC] send: %s\n", cmd);
#endif
}

void tjc_send_page(const char *page_name)
{
    char cmd[48];

    if (page_name == RT_NULL)
    {
        return;
    }

    rt_snprintf(cmd, sizeof(cmd), "page %s", page_name);
    tjc_send_cmd(cmd);
}

/* 设置文本控件，例如：t0.txt="米饭" */
void tjc_set_text(const char *obj, const char *text)
{
    char cmd[128];

    if (obj == RT_NULL)
    {
        return;
    }

    if (text == RT_NULL)
    {
        text = "---";
    }

    rt_snprintf(cmd, sizeof(cmd), "%s.txt=\"%s\"", obj, text);
    tjc_send_cmd(cmd);
}

/* 设置数字控件，例如：x0.val=125 */
void tjc_set_num(const char *obj, int value)
{
    char cmd[64];

    if (obj == RT_NULL)
    {
        return;
    }

    rt_snprintf(cmd, sizeof(cmd), "%s.val=%d", obj, value);
    tjc_send_cmd(cmd);
}

/* 清空整个界面 */
void tjc_clear_screen(void)
{
    int i;

    /* t0~t3 菜名 */
    for (i = 0; i < TJC_MAX_FOOD_NUM; i++)
    {
        tjc_set_text(tjc_food_name_obj(i), "---");
    }

    /* x0~x3 重量 */
    for (i = 0; i < TJC_MAX_FOOD_NUM; i++)
    {
        tjc_set_num(tjc_food_weight_obj(i), 0);
    }

    /* x4~x7 温度 */
    for (i = 0; i < TJC_MAX_FOOD_NUM; i++)
    {
        tjc_set_num(tjc_food_temp_obj(i), 0);
        tjc_set_temp_alarm(i, 0);
    }


    /* total_kcal is the new page numeric total calories control. */
    tjc_set_num("total_kcal", 0);
}

void tjc_show_food_name(int index, const char *name)
{
    if (index < 0 || index >= TJC_MAX_FOOD_NUM)
    {
        return;
    }

    tjc_set_text(tjc_food_name_obj(index), name);
}

void tjc_show_food_weight(int index, int weight_g)
{
    if (index < 0 || index >= TJC_MAX_FOOD_NUM)
    {
        return;
    }

    tjc_set_num(tjc_food_weight_obj(index), weight_g);
}

void tjc_show_food_temp(int index, int temp_c)
{
    if (index < 0 || index >= TJC_MAX_FOOD_NUM)
    {
        return;
    }

    tjc_set_num(tjc_food_temp_obj(index), temp_c);
    if (temp_c <= 0)
    {
        tjc_set_temp_alarm(index, 0);
    }
    else
    {
        tjc_update_temp_alarm_by_value(index, temp_c);
    }
}

void tjc_show_food_kcal_total(int kcal)
{
    tjc_set_num("total_kcal", kcal);
}

void tjc_show_food_fields(int index, const tjc_food_info_t *food, uint8_t fields)
{
    if (index < 0 || index >= TJC_MAX_FOOD_NUM || food == RT_NULL)
    {
        return;
    }

    if ((fields & TJC_FIELD_NAME) != 0U)
    {
        tjc_show_food_name(index, food->name);
    }
    if ((fields & TJC_FIELD_WEIGHT) != 0U)
    {
        tjc_show_food_weight(index, food->weight_g);
    }
    if ((fields & TJC_FIELD_TEMP) != 0U)
    {
        tjc_show_food_temp(index, food->temp_c);
    }
    if ((fields & TJC_FIELD_KCAL) != 0U)
    {
        /* Current TJC page has only total calories, not per-row calories. */
    }
}

/* 显示某一格菜品
 *
 * index = 0 -> t0, x0, x4
 * index = 1 -> t1, x1, x5
 * index = 2 -> t2, x2, x6
 * index = 3 -> t3, x3, x7
 */
void tjc_show_food_slot(int index, const tjc_food_info_t *food)
{
    char obj[8];

    if (index < 0 || index >= TJC_MAX_FOOD_NUM || food == RT_NULL)
    {
        return;
    }

    tjc_show_food_fields(index, food, TJC_FIELD_ALL);
    return;

    /* 菜名：t0~t3 */
    rt_snprintf(obj, sizeof(obj), "t%d", index);
    tjc_set_text(obj, food->name);

    /* 重量：x0~x3 */
    rt_snprintf(obj, sizeof(obj), "x%d", index);
    tjc_set_num(obj, food->weight_g);

    /* 温度：x4~x7 */
    rt_snprintf(obj, sizeof(obj), "x%d", index + 4);
    tjc_set_num(obj, food->temp_c);
    /* 温度报警：超过阈值就让 T1 自己闪红 */
    tjc_update_temp_alarm_by_value(index, food->temp_c);
}

/* 显示菜品列表，并自动计算总热量 */
void tjc_show_food_list(const tjc_food_info_t *foods, int count)
{
    int i;
    int total_kcal = 0;

    if (foods == RT_NULL)
    {
        return;
    }

    if (count > TJC_MAX_FOOD_NUM)
    {
        count = TJC_MAX_FOOD_NUM;
    }

    for (i = 0; i < count; i++)
    {
        tjc_show_food_slot(i, &foods[i]);
        total_kcal += foods[i].kcal;
    }

    /* 没用到的行清空 */
    for (i = count; i < TJC_MAX_FOOD_NUM; i++)
    {
        tjc_set_text(tjc_food_name_obj(i), "---");

        tjc_set_num(tjc_food_weight_obj(i), 0);

        tjc_set_num(tjc_food_temp_obj(i), 0);
        tjc_set_temp_alarm(i, 0);
    }

    /* Total calories on the new page. */
    tjc_show_food_kcal_total(total_kcal);
}

/* 初始化 UART0 */
int tjc_init(void)
{
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
    rt_err_t ret;

    config.baud_rate = TJC_BAUD_RATE;
    config.data_bits = DATA_BITS_8;
    config.stop_bits = STOP_BITS_1;
    config.parity    = PARITY_NONE;

    tjc_uart = rt_device_find(TJC_UART_NAME);
    if (tjc_uart == RT_NULL)
    {
        rt_kprintf("[TJC] cannot find %s\n", TJC_UART_NAME);
        return -1;
    }

    ret = rt_device_control(tjc_uart, RT_DEVICE_CTRL_CONFIG, &config);
    if (ret != RT_EOK)
    {
        rt_kprintf("[TJC] config %s failed, ret=%d\n", TJC_UART_NAME, ret);
        return -2;
    }

    ret = rt_device_open(tjc_uart, RT_DEVICE_FLAG_RDWR | RT_DEVICE_FLAG_INT_RX);
    if (ret != RT_EOK)
    {
        rt_kprintf("[TJC] open %s failed, ret=%d\n", TJC_UART_NAME, ret);
        return -3;
    }

#if SMART_PLATE_TJC_VERBOSE_LOG
    rt_kprintf("[TJC] init success: %s, baud=115200\n", TJC_UART_NAME);
#endif

#if TJC_UART_PROBE_ENABLE
    static const char probe[] = "\r\n[TJC_UART0_PROBE]\r\n";
    tjc_uart_write_raw(probe, sizeof(probe) - 1U);
    rt_thread_mdelay(20);
#endif

    rt_thread_mdelay(300);

    tjc_clear_screen();

    return 0;
}



/*
 * index = 0 -> va0 -> x4
 * index = 1 -> va1 -> x5
 * index = 2 -> va2 -> x6
 * index = 3 -> va3 -> x7
 */
void tjc_set_temp_alarm(int index, int alarm)
{
    char obj[8];

    if (index < 0 || index >= TJC_MAX_FOOD_NUM)
    {
        return;
    }

    if (alarm < 0 || alarm > 2)
    {
        alarm = 0;
    }

    /* 避免重复发送同样的 va 指令 */
    if (temp_alarm_state[index] == alarm)
    {
        return;
    }

    temp_alarm_state[index] = alarm;

    rt_snprintf(obj, sizeof(obj), "va%d", index);
    tjc_set_num(obj, alarm);
}

void tjc_update_temp_alarm_by_value(int index, int temp_c)
{
    if (temp_c >= TEMP_HIGH_LIMIT)
    {
        tjc_set_temp_alarm(index, 1);
    }
    else if (temp_c < TEMP_LOW_LIMIT)
    {
        tjc_set_temp_alarm(index, 2);
    }
    else
    {
        tjc_set_temp_alarm(index, 0);
    }
}
//0   初始化成功
//-1  找不到 uart0
//-2  配置串口失败
//-3  打开串口失败
