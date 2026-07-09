/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2025-08-19     RTT          the first version
 */
#ifndef SRC_YOLO_RTTHREAD_H_
#define SRC_YOLO_RTTHREAD_H_

#include <rtthread.h>
#include <math.h>

#define EPSILON                1e-7f
#define MAX_BOXES              32
#define CLASS_NUM              11
#define CONF_THRESH 0.35f
#define NMS_THRESH  0.45f
#define IOU_MODE_DIou          1
#define INPUT_W                256
#define INPUT_H                256
#define GRID_SIZE_1            8
#define GRID_SIZE_2            16
#define ANCHORS                3
#define DET_VALUES_PER_ANCHOR  16  /* tx, ty, tw, th, obj, cls0..cls10 */
#define INPUT_FLOAT_SIZE       (INPUT_W * INPUT_H * 3)
#define CLASS_ID_RICE          8

/* Top2 debug wrapper: set to 0 after class-confusion tuning. */
#define YOLO_TOP2_DEBUG_ENABLE 0
#define YOLO_TOP2_DEBUG_INVALID_CLASS 0xFFU
#define YOLO_CLASS_MAX_DEBUG_ENABLE 0

//static const int anchors[2][6] = {
//    {37, 94, 83, 83, 60, 137},
//    {15, 22, 24, 51, 60, 44}
//};
static const int anchors[2][6] = {
    {12, 18, 37, 49, 52, 132},
    {115, 73, 119, 199, 242, 238}
};

static const float class_conf_thresh[CLASS_NUM] = {
    0.32f, /* broccoli */
    0.28f, /* eggplant */
    0.30f, /* shredded_pork_garlic */
    0.32f, /* shredded_cabbage */
    0.32f, /* mapo_tofu */
    0.28f, /* shredded_potato */
    0.45f, /* bean_sprouts */
    0.32f, /* tomato_scrambled_eggs */
    0.28f, /* rice */
    0.28f, /* shredded_pork_onion */
    0.30f, /* braised_egg */
};
#ifndef MIN
#define MIN(a,b) ((a)<(b)?(a):(b))
#endif
#ifndef MAX
#define MAX(a,b) ((a)>(b)?(a):(b))
#endif
#ifndef CLAMP
#define CLAMP(v,lo,hi) (((v)<(lo))?(lo):(((v)>(hi))?(hi):(v)))
#endif

typedef struct
{
    int16_t x1, y1, x2, y2;
    float score;
    uint8_t cls;
#if YOLO_TOP2_DEBUG_ENABLE
    uint8_t top2_cls;
    float top2_score;
#endif
} det_box_t;

#if YOLO_TOP2_DEBUG_ENABLE
#define YOLO_TOP2_DEBUG_SET(box_, cls_, score_)               \
    do                                                        \
    {                                                         \
        (box_)->top2_cls = ((cls_) < 0) ?                     \
                            YOLO_TOP2_DEBUG_INVALID_CLASS :   \
                            (uint8_t)(cls_);                  \
        (box_)->top2_score = (score_);                        \
    } while (0)
#else
#define YOLO_TOP2_DEBUG_SET(box_, cls_, score_)               \
    do                                                        \
    {                                                         \
    } while (0)
#endif

static inline float sigmoidf_fast(float x)
{
    return 1.0f / (1.0f + expf(-x));
}

int16_t decode_output_layer(const float *out_f,
                            int16_t grid,
                            int16_t anchor_group,
                            int16_t img_w, int16_t img_h,
                            float conf_thresh,
                            det_box_t *out_boxes,
                            int16_t max_out);

void rgb565_to_rgb888_resize_float(const uint16_t *src, int16_t src_w, int16_t src_h, float *dst);

int16_t nms_filter(det_box_t *boxes, int16_t n, float iou_thresh);
void sort_boxes_by_score(det_box_t *boxes, int16_t n);
float iou_rect(const det_box_t *a, const det_box_t *b);
float diou_rect(const det_box_t *a, const det_box_t *b);
#if YOLO_CLASS_MAX_DEBUG_ENABLE
void yolo_class_max_debug_reset(void);
float yolo_class_max_debug_get(int cls);
#else
#define yolo_class_max_debug_reset() \
    do                               \
    {                                \
    } while (0)
#define yolo_class_max_debug_get(cls_) (0.0f)
#endif

#endif /* SRC_YOLO_RTTHREAD_H_ */
