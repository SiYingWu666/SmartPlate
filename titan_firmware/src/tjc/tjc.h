/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-17     SrAg       the first version
 */
#ifndef __TJC_H__
#define __TJC_H__

#include <rtthread.h>

#define TJC_MAX_FOOD_NUM    4

#define TEMP_HIGH_LIMIT 60
#define TEMP_LOW_LIMIT  35

#define TJC_FIELD_NAME   (1U << 0)
#define TJC_FIELD_WEIGHT (1U << 1)
#define TJC_FIELD_TEMP   (1U << 2)
#define TJC_FIELD_KCAL   (1U << 3)
#define TJC_FIELD_ALL    (TJC_FIELD_NAME | TJC_FIELD_WEIGHT | TJC_FIELD_TEMP | TJC_FIELD_KCAL)

void tjc_set_temp_alarm(int index, int alarm);
void tjc_update_temp_alarm_by_value(int index, int temp_c);
typedef struct
{
    const char *name;      /* 菜名 */
    int weight_g;          /* 重量 g */
    int temp_c;            /* 温度 ℃ */
    int kcal;              /* 热量 kcal */
} tjc_food_info_t;

int tjc_init(void);
int tjc_read_byte(uint8_t *byte);

void tjc_send_page(const char *page_name);
void tjc_set_text(const char *obj, const char *text);
void tjc_set_num(const char *obj, int value);

void tjc_clear_screen(void);
void tjc_show_food_name(int index, const char *name);
void tjc_show_food_weight(int index, int weight_g);
void tjc_show_food_temp(int index, int temp_c);
void tjc_show_food_kcal_total(int kcal);
void tjc_show_food_fields(int index, const tjc_food_info_t *food, uint8_t fields);
void tjc_show_food_slot(int index, const tjc_food_info_t *food);
void tjc_show_food_list(const tjc_food_info_t *foods, int count);

#endif
