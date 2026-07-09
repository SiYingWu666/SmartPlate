#include "yolo_rtthread.h"
#include <string.h>

#define YOLO_VERBOSE_DEBUG 0

static uint8_t g_head_probe_done[2][3] = {{0, 0, 0}, {0, 0, 0}};

#if YOLO_CLASS_MAX_DEBUG_ENABLE
static float g_class_max_conf[CLASS_NUM];

void yolo_class_max_debug_reset(void)
{
    for (int i = 0; i < CLASS_NUM; ++i)
    {
        g_class_max_conf[i] = 0.0f;
    }
}

float yolo_class_max_debug_get(int cls)
{
    if (cls < 0 || cls >= CLASS_NUM)
    {
        return 0.0f;
    }

    return g_class_max_conf[cls];
}
#endif

static inline float read_nchw(const float *tensor, int16_t grid, int16_t ch, int16_t y, int16_t x)
{
    return tensor[((int32_t)ch * grid + y) * grid + x];
}

int16_t decode_output_layer(const float *out_f,
                            int16_t grid,
                            int16_t anchor_group,
                            int16_t img_w, int16_t img_h,
                            float conf_thresh,
                            det_box_t *out_boxes,
                            int16_t max_out)
{
    const int *anchor = anchors[anchor_group];
    const int16_t channels_per_anchor = DET_VALUES_PER_ANCHOR;
    int16_t count = 0;
#if YOLO_VERBOSE_DEBUG
    float max_obj = -1.0f;
    float max_cls = -1.0f;
    float max_conf = -1.0f;
    int max_i = -1, max_j = -1, max_k = -1;
#endif

    for (int16_t i = 0; i < grid; ++i)
    {
        for (int16_t j = 0; j < grid; ++j)
        {
            for (int16_t k = 0; k < ANCHORS; ++k)
            {
                const int16_t channel_base = (int16_t)(k * channels_per_anchor);
                const float tx = read_nchw(out_f, grid, channel_base + 0, i, j);
                const float ty = read_nchw(out_f, grid, channel_base + 1, i, j);
                const float tw = read_nchw(out_f, grid, channel_base + 2, i, j);
                const float th = read_nchw(out_f, grid, channel_base + 3, i, j);
                const float obj = sigmoidf_fast(read_nchw(out_f, grid, channel_base + 4, i, j));

                float best_cls = 0.0f;
                int best_id = -1;
#if YOLO_TOP2_DEBUG_ENABLE
                float top2_cls = 0.0f;
                int top2_id = -1;
#endif

                for (int c = 0; c < CLASS_NUM; ++c)
                {
                    const float cls_score = sigmoidf_fast(read_nchw(out_f, grid, channel_base + 5 + c, i, j));
#if YOLO_CLASS_MAX_DEBUG_ENABLE
                    const float class_conf = obj * cls_score;
                    if (class_conf > g_class_max_conf[c])
                    {
                        g_class_max_conf[c] = class_conf;
                    }
#endif
                    if (cls_score > best_cls)
                    {
#if YOLO_TOP2_DEBUG_ENABLE
                        top2_cls = best_cls;
                        top2_id = best_id;
#endif
                        best_cls = cls_score;
                        best_id = c;
                    }
#if YOLO_TOP2_DEBUG_ENABLE
                    else if (cls_score > top2_cls)
                    {
                        top2_cls = cls_score;
                        top2_id = c;
                    }
#endif
                }

                const float conf = obj * best_cls;

#if YOLO_VERBOSE_DEBUG
                if (obj > max_obj)
                {
                    max_obj = obj;
                }
                if (best_cls > max_cls)
                {
                    max_cls = best_cls;
                }
                if (conf > max_conf)
                {
                    max_conf = conf;
                    max_i = i;
                    max_j = j;
                    max_k = k;
                }
#endif

                /* debug only: probe first / middle / last cell once per head to verify tensor layout. */
                int probe_slot = -1;
                if ((i == 0) && (j == 0))
                {
                    probe_slot = 0;
                }
                else if ((i == (grid / 2)) && (j == (grid / 2)))
                {
                    probe_slot = 1;
                }
                else if ((i == (grid - 1)) && (j == (grid - 1)))
                {
                    probe_slot = 2;
                }

                if ((probe_slot >= 0) && (g_head_probe_done[anchor_group][probe_slot] == 0U) && (k == 0))
                {
#if YOLO_VERBOSE_DEBUG
                    int32_t dbg_tx = (int32_t)(tx * 1000.0f);
                    int32_t dbg_ty = (int32_t)(ty * 1000.0f);
                    int32_t dbg_tw = (int32_t)(tw * 1000.0f);
                    int32_t dbg_th = (int32_t)(th * 1000.0f);
                    int32_t dbg_obj = (int32_t)(obj * 1000.0f);
                    int32_t dbg_cls = (int32_t)(best_cls * 1000.0f);
                    int32_t dbg_conf = (int32_t)(conf * 1000.0f);

                    g_head_probe_done[anchor_group][probe_slot] = 1U;
                    rt_kprintf("[yolo dbg] head=%d slot=%d grid=%d anchor=(%d,%d) c0..c15=",
                               anchor_group, probe_slot, grid, anchor[0], anchor[1]);
                    for (int c = 0; c < channels_per_anchor; ++c)
                    {
                        int32_t dbg_val = (int32_t)(read_nchw(out_f, grid, channel_base + c, i, j) * 1000.0f);
                        rt_kprintf("%s%d", (c == 0) ? "" : ",", dbg_val);
                    }
                    rt_kprintf(" tx=%d ty=%d tw=%d th=%d obj=%d cls=%d conf=%d\n",
                               dbg_tx, dbg_ty, dbg_tw, dbg_th, dbg_obj, dbg_cls, dbg_conf);
#endif
                    g_head_probe_done[anchor_group][probe_slot] = 1U;
                }

                float thresh = conf_thresh;
                if (best_id >= 0 && best_id < CLASS_NUM)
                {
                    thresh = class_conf_thresh[best_id];
                }

                if (conf <= thresh)
                {
                    continue;
                }

                const float bx = ((sigmoidf_fast(tx) * 2.0f) - 0.5f + (float)j) / (float)grid;
                const float by = ((sigmoidf_fast(ty) * 2.0f) - 0.5f + (float)i) / (float)grid;
                const float bw = powf(sigmoidf_fast(tw) * 2.0f, 2.0f) * (float)anchor[k * 2] / (float)INPUT_W;
                const float bh = powf(sigmoidf_fast(th) * 2.0f, 2.0f) * (float)anchor[k * 2 + 1] / (float)INPUT_H;

                int x1 = (int)((bx - bw / 2.0f) * img_w);
                int y1 = (int)((by - bh / 2.0f) * img_h);
                int x2 = (int)((bx + bw / 2.0f) * img_w);
                int y2 = (int)((by + bh / 2.0f) * img_h);

                x1 = CLAMP(x1, 0, img_w - 1);
                y1 = CLAMP(y1, 0, img_h - 1);
                x2 = CLAMP(x2, 0, img_w - 1);
                y2 = CLAMP(y2, 0, img_h - 1);

                if (x2 <= x1 || y2 <= y1)
                {
                    continue;
                }

                if (best_id == CLASS_ID_RICE)
                {
                    const int box_w = x2 - x1;
                    const int box_h = y2 - y1;
                    const int box_area = box_w * box_h;
                    const int img_area = img_w * img_h;

                    if ((box_h < 60) || (box_area > (img_area * 3 / 5)))
                    {
                        continue;
                    }
                }

                if (count < max_out)
                {
                    out_boxes[count].x1 = (int16_t)x1;
                    out_boxes[count].y1 = (int16_t)y1;
                    out_boxes[count].x2 = (int16_t)x2;
                    out_boxes[count].y2 = (int16_t)y2;
                    out_boxes[count].score = conf;
                    out_boxes[count].cls = (uint8_t)best_id;
                    YOLO_TOP2_DEBUG_SET(&out_boxes[count], top2_id, obj * top2_cls);
                    count++;
                }
            }
        }
    }

    /* debug only: report the strongest response in the whole head. */
#if YOLO_VERBOSE_DEBUG
    rt_kprintf("[yolo max] head=%d grid=%d max_obj=%d max_cls=%d max_conf=%d cell=(%d,%d) anchor=%d\n",
               anchor_group,
               grid,
               (int)(max_obj * 1000.0f),
               (int)(max_cls * 1000.0f),
               (int)(max_conf * 1000.0f),
               max_i, max_j, max_k);
#endif

    return count;
}

void rgb565_to_rgb888_resize_float(const uint16_t *src, int16_t src_w, int16_t src_h, float *dst)
{
    const int16_t dst_w = INPUT_W;
    const int16_t dst_h = INPUT_H;
    float *dst_r = dst;
    float *dst_g = dst + (dst_w * dst_h);
    float *dst_b = dst + (2 * dst_w * dst_h);

    for (int16_t y = 0; y < dst_h; ++y)
    {
        int16_t sy = (y * src_h) / dst_h;
        const uint16_t *row = src + sy * src_w;

        for (int16_t x = 0; x < dst_w; ++x)
        {
            int16_t sx = (x * src_w) / dst_w;
            uint16_t pix = row[sx];
            uint8_t r = (uint8_t)((pix >> 11) & 0x1F);
            uint8_t g = (uint8_t)((pix >> 5) & 0x3F);
            uint8_t b = (uint8_t)(pix & 0x1F);

            r = (uint8_t)((r << 3) | (r >> 2));
            g = (uint8_t)((g << 2) | (g >> 4));
            b = (uint8_t)((b << 3) | (b >> 2));

            dst_r[y * dst_w + x] = (float)r / 255.0f;
            dst_g[y * dst_w + x] = (float)g / 255.0f;
            dst_b[y * dst_w + x] = (float)b / 255.0f;
        }
    }
}

float iou_rect(const det_box_t *a, const det_box_t *b)
{
    int16_t xx1 = MAX(a->x1, b->x1);
    int16_t yy1 = MAX(a->y1, b->y1);
    int16_t xx2 = MIN(a->x2, b->x2);
    int16_t yy2 = MIN(a->y2, b->y2);

    int16_t w = xx2 - xx1;
    int16_t h = yy2 - yy1;
    if (w <= 0 || h <= 0) return 0.0f;

    float inter = (float)(w * h);
    float areaA = (float)((a->x2 - a->x1) * (a->y2 - a->y1));
    float areaB = (float)((b->x2 - b->x1) * (b->y2 - b->y1));
    float uni = areaA + areaB - inter + EPSILON;

    return inter / uni;
}

float diou_rect(const det_box_t *a, const det_box_t *b)
{
    float iou = iou_rect(a, b);
    float ax = 0.5f * (a->x1 + a->x2);
    float ay = 0.5f * (a->y1 + a->y2);
    float bx = 0.5f * (b->x1 + b->x2);
    float by = 0.5f * (b->y1 + b->y2);
    float center_dist2 = (ax - bx) * (ax - bx) + (ay - by) * (ay - by);
    int16_t x1 = MIN(a->x1, b->x1);
    int16_t y1 = MIN(a->y1, b->y1);
    int16_t x2 = MAX(a->x2, b->x2);
    int16_t y2 = MAX(a->y2, b->y2);
    float c2 = (float)((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1)) + EPSILON;

    return iou - center_dist2 / c2;
}

void sort_boxes_by_score(det_box_t *boxes, int16_t n)
{
    for (int16_t i = 0; i < n - 1; ++i)
    {
        int16_t best = i;
        for (int16_t j = i + 1; j < n; ++j)
        {
            if (boxes[j].score > boxes[best].score)
            {
                best = j;
            }
        }
        if (best != i)
        {
            det_box_t tmp = boxes[i];
            boxes[i] = boxes[best];
            boxes[best] = tmp;
        }
    }
}

int16_t nms_filter(det_box_t *boxes, int16_t n, float iou_thresh)
{
    if (n <= 0) return 0;

    sort_boxes_by_score(boxes, n);

    uint8_t removed_flags[GRID_SIZE_2 * GRID_SIZE_2 * ANCHORS + GRID_SIZE_1 * GRID_SIZE_1 * ANCHORS];
    int16_t flags_n = MIN((int16_t)sizeof(removed_flags), n);
    memset(removed_flags, 0, flags_n);

    int16_t keep = 0;
    for (int16_t i = 0; i < n && keep < MAX_BOXES; ++i)
    {
        if (removed_flags[i]) continue;

        for (int16_t j = i + 1; j < n; ++j)
        {
            float over;

            if (removed_flags[j]) continue;

            if (boxes[i].cls != boxes[j].cls)
            {
                continue;
            }

#if IOU_MODE_DIou == 2
            over = diou_rect(&boxes[i], &boxes[j]);
#else
            over = iou_rect(&boxes[i], &boxes[j]);
#endif
            if (over > iou_thresh)
            {
                removed_flags[j] = 1;
            }
        }

        if (keep != i)
        {
            boxes[keep] = boxes[i];
        }
        keep++;
    }

    return keep;
}
