/*
 * This file is developed by EdgeCortix Inc. to be used with certain Renesas Electronics Hardware only.
 *
 * Copyright © 2025 EdgeCortix Inc. Licensed to Renesas Electronics Corporation with the
 * right to sublicense under the Apache License, Version 2.0.
 *
 * This file also includes source code originally developed by the Renesas Electronics Corporation.
 * The Renesas disclaimer below applies to any Renesas-originated portions for usage of the code.
 *
 * The Renesas Electronics Corporation
 * DISCLAIMER
 * This software is supplied by Renesas Electronics Corporation and is only intended for use with Renesas products. No
 * other uses are authorized. This software is owned by Renesas Electronics Corporation and is protected under all
 * applicable laws, including copyright laws.
 * THIS SOFTWARE IS PROVIDED 'AS IS' AND RENESAS MAKES NO WARRANTIES REGARDING
 * THIS SOFTWARE, WHETHER EXPRESS, IMPLIED OR STATUTORY, INCLUDING BUT NOT LIMITED TO WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. ALL SUCH WARRANTIES ARE EXPRESSLY DISCLAIMED. TO THE MAXIMUM
 * EXTENT PERMITTED NOT PROHIBITED BY LAW, NEITHER RENESAS ELECTRONICS CORPORATION NOR ANY OF ITS AFFILIATED COMPANIES
 * SHALL BE LIABLE FOR ANY DIRECT, INDIRECT, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES FOR ANY REASON RELATED TO THIS
 * SOFTWARE, EVEN IF RENESAS OR ITS AFFILIATES HAVE BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
 * Renesas reserves the right, without notice, to make changes to this software and to discontinue the availability of
 * this software. By using this software, you agree to the additional terms and conditions found by accessing the
 * following link:
 * http://www.renesas.com/disclaimer
 *
 * Changed from original python code to C source code.
 * Copyright (C) 2017 Renesas Electronics Corporation. All rights reserved.
 *
 * This file also includes source codes originally developed by the TensorFlow Authors which were distributed under the following conditions.
 *
 * The TensorFlow Authors
 * Copyright 2023 The Apache Software Foundation
 *
 * This product includes software developed at
 * The Apache Software Foundation (http://www.apache.org/).
 *
 * Licensed under the Apache License, Version 2.0 (the License); you may
 * not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an AS IS BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include <rtthread.h>
#include <rthw.h>

#include "model.h"

// CPU compute declarations
#include "compute_sub_0000.h"
#include "sub_0001_invoke.h"
#include "compute_sub_0002.h"

#define MODEL_VERBOSE_DEBUG 0
#define MODEL_RAW_OUTPUT_STATS_DEBUG_ENABLE 0

static int g_last_model_invoke_ret = 0;

/* Keep the large CPU-side staging buffers outside the limited RAM window. */
#define MODEL_OSPI1_NOINIT __attribute__((section(".ospi1_cs0_noinit")))

// Buffers for CPU units
MODEL_OSPI1_NOINIT float buf_images[196608];
int8_t buf_images_70592_11134[196608];
int8_t buf__837_70448_70593_11130[3072];
int8_t buf_output0_70440_70594_11138[12288];
MODEL_OSPI1_NOINIT float buf_output0_70440_70594[12288];
MODEL_OSPI1_NOINIT float buf__837_70448_70593[3072];

// Arenas for CPU units
uint8_t compute_arena_sub_0000[kBufferSize_sub_0000];
uint8_t compute_arena_sub_0002[kBufferSize_sub_0002];

#if MODEL_VERBOSE_DEBUG
static void dump_int8_first16(const char *tag, const int8_t *buf, size_t len) {
  size_t count = (len < 16U) ? len : 16U;
  int min_v = buf[0];
  int max_v = buf[0];
  for (size_t i = 1; i < len; ++i) {
    min_v = (buf[i] < min_v) ? buf[i] : min_v;
    max_v = (buf[i] > max_v) ? buf[i] : max_v;
  }

  rt_kprintf("[input int8] %s first16=", tag);
  for (size_t i = 0; i < count; ++i) {
    rt_kprintf("%d", (int) buf[i]);
    if (i + 1U < count) {
      rt_kprintf(",");
    }
  }
  rt_kprintf(" min=%d max=%d\n", min_v, max_v);
}
#endif

#if MODEL_RAW_OUTPUT_STATS_DEBUG_ENABLE
static void dump_int8_stats(const char *prefix, const char *tag, const int8_t *buf, size_t len) {
  int min_v = buf[0];
  int max_v = buf[0];
  int64_t sum_v = 0;
  uint32_t zero_count = 0;
  uint32_t checksum = 2166136261u;

  for (size_t i = 0; i < len; ++i) {
    const int v = (int) buf[i];
    min_v = (v < min_v) ? v : min_v;
    max_v = (v > max_v) ? v : max_v;
    sum_v += v;
    zero_count += (v == 0) ? 1u : 0u;
    checksum = (checksum ^ (uint8_t)buf[i]) * 16777619u;
  }

  rt_kprintf("[%s stats] %s min=%d max=%d mean=%d zero=%u hash=%08x\n",
             prefix,
             tag,
             min_v,
             max_v,
             (int)(sum_v / (int64_t)len),
             zero_count,
             checksum);
}

static void dump_raw_output_stats(const char *tag, const int8_t *buf, size_t len) {
  dump_int8_stats("raw out", tag, buf, len);

  if (len == 3072U) {
    rt_kprintf("[raw out probe] %s idx0=%d idx1=%d idx8=%d idx64=%d idx256=%d idx3071=%d\n",
               tag,
               (int)buf[0],
               (int)buf[1],
               (int)buf[8],
               (int)buf[64],
               (int)buf[256],
               (int)buf[3071]);
  } else if (len == 12288U) {
    rt_kprintf("[raw out probe] %s idx0=%d idx1=%d idx16=%d idx256=%d idx1024=%d idx12287=%d\n",
               tag,
               (int)buf[0],
               (int)buf[1],
               (int)buf[16],
               (int)buf[256],
               (int)buf[1024],
               (int)buf[12287]);
  }
}

static void dump_npu_input_stats(const int8_t *buf, size_t len) {
  dump_int8_stats("npu input", "images", buf, len);
  rt_kprintf("[npu input probe] images idx0=%d idx1=%d idx2=%d idx3=%d idx768=%d idx196607=%d\n",
             (int)buf[0],
             (int)buf[1],
             (int)buf[2],
             (int)buf[3],
             (int)buf[768],
             (int)buf[196607]);
}
#else
#define dump_raw_output_stats(tag_, buf_, len_) \
  do {                                          \
    RT_UNUSED(tag_);                            \
    RT_UNUSED(buf_);                            \
    RT_UNUSED(len_);                            \
  } while (0)
#define dump_npu_input_stats(buf_, len_) \
  do {                                   \
    RT_UNUSED(buf_);                     \
    RT_UNUSED(len_);                     \
  } while (0)
#endif

static void model_dcache_invalidate(void *addr, size_t len) {
#if defined(RT_USING_CACHE)
  uintptr_t start = (uintptr_t)addr & ~(uintptr_t)31;
  uintptr_t end = ((uintptr_t)addr + len + 31u) & ~(uintptr_t)31;
  rt_hw_cpu_dcache_ops(RT_HW_CACHE_INVALIDATE, (void *)start, (int)(end - start));
#else
  RT_UNUSED(addr);
  RT_UNUSED(len);
#endif
}

static void model_dcache_flush(void *addr, size_t len) {
#if defined(RT_USING_CACHE)
  uintptr_t start = (uintptr_t)addr & ~(uintptr_t)31;
  uintptr_t end = ((uintptr_t)addr + len + 31u) & ~(uintptr_t)31;
  rt_hw_cpu_dcache_ops(RT_HW_CACHE_FLUSH, (void *)start, (int)(end - start));
#else
  RT_UNUSED(addr);
  RT_UNUSED(len);
#endif
}

  // Model input pointers
float* GetModelInputPtr_images() {
  return buf_images;
}


  // Model output pointers
float* GetModelOutputPtr_output0_70440_70594() {
  return buf_output0_70440_70594;
}

float* GetModelOutputPtr__837_70448_70593() {
  return buf__837_70448_70593;
}

int GetLastModelInvokeRet(void) {
  return g_last_model_invoke_ret;
}

void RunModel(bool clean_outputs) {
  int8_t* buf_images_70592_11134_npu = (int8_t*) (sub_0001_arena + sub_0001_address_images_70592_11134);
  // Buffers for NPU units
  int8_t* buf__837_70448_70593_11130 = (int8_t*) (sub_0001_arena + sub_0001_address__837_70448_70593_11130);
  int8_t* buf_output0_70440_70594_11138 = (int8_t*) (sub_0001_arena + sub_0001_address_output0_70440_70594_11138);

// CPU Unit
  compute_sub_0000(compute_arena_sub_0000, buf_images, buf_images_70592_11134  );
#if MODEL_VERBOSE_DEBUG
  dump_int8_first16("cpu_quant_input", buf_images_70592_11134, sizeof(buf_images_70592_11134));
#endif
  dump_npu_input_stats(buf_images_70592_11134, sizeof(buf_images_70592_11134));
  memcpy(buf_images_70592_11134_npu, buf_images_70592_11134, sizeof(buf_images_70592_11134));
  model_dcache_flush(buf_images_70592_11134_npu, sizeof(buf_images_70592_11134));
#if MODEL_RAW_OUTPUT_STATS_DEBUG_ENABLE
  dump_int8_stats("arena input", "images", buf_images_70592_11134_npu, sizeof(buf_images_70592_11134));
#endif

// NPU Unit
  g_last_model_invoke_ret = sub_0001_invoke(clean_outputs);
  model_dcache_invalidate(sub_0001_arena, kArenaSize_sub_0001);
  dump_raw_output_stats("small", buf__837_70448_70593_11130, 3072);
  dump_raw_output_stats("large", buf_output0_70440_70594_11138, 12288);

// CPU Unit
  compute_sub_0002(compute_arena_sub_0002, buf__837_70448_70593_11130, buf_output0_70440_70594_11138, buf__837_70448_70593, buf_output0_70440_70594  );

}
