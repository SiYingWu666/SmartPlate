#include "sub_0001_tensors.h"

const TensorInfo sub_0001_tensors[] = {
  { "_split_1_command_stream", 1, 11044, "COMMAND_STREAM", 0xffffffff },
  { "_split_1_flash", 2, 440096, "MODEL", 0xffffffff },
  { "_split_1_scratch", 3, 786432, "ARENA", 0x0 },
  { "_split_1_scratch_fast", 4, 786432, "FAST_SCRATCH", 0x0 },
  { "images_70592_11134", 5, 196608, "INPUT_TENSOR", 0x40000 },
  { "output0_70440_70594_11138", 6, 12288, "OUTPUT_TENSOR", 0x4800 },
  { "_837_70448_70593_11130", 0, 3072, "OUTPUT_TENSOR", 0x0 },
};

const size_t sub_0001_tensors_count = sizeof(sub_0001_tensors) / sizeof(sub_0001_tensors[0]);

// Addresses for each input and output buffer inside of the arena
const uint32_t sub_0001_address_images_70592_11134 = 0x40000;
const uint32_t sub_0001_address_output0_70440_70594_11138 = 0x4800;
const uint32_t sub_0001_address__837_70448_70593_11130 = 0x0;

