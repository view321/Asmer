#ifndef ASMER_INTERNAL_H
#define ASMER_INTERNAL_H

#include <stdint.h>

#include "asmer/asmer.h"

typedef struct asmer_cart_info {
  uint32_t entry_point;
  uint32_t fixed_rom_size;
  uint32_t bank_size;
  uint32_t bank_count;
  uint32_t manifest_chunk_index;
  uint32_t cart_crc32;
  uint32_t code_offset;
  uint32_t code_size;
  uint32_t save_size;
  uint32_t save_schema;
} asmer_cart_info;

struct asmer_runtime {
  asmer_config config;
  asmer_host_callbacks callbacks;
  uint8_t *memory;
  asmer_cpu_state cpu;
  asmer_input_frame input;
  asmer_input_frame previous_input;
  uint8_t *video_indexed;
  uint8_t *video_rgb;
  uint32_t video_mode;
  uint32_t video_width;
  uint32_t video_height;
  uint64_t frame_index;
  uint64_t cycles_this_frame;
  uint32_t loaded;
  uint32_t soft_reset_requested;
  uint32_t cart_crc32;
  uint32_t cart_entry_point;
  uint32_t fixed_rom_loaded_size;
  uint32_t save_size;
  uint32_t save_schema;
  uint32_t waiting;
  uint32_t exit_requested;
  int32_t exit_code;
  uint32_t apu_lfsr[ASMER_APU_VOICES];
};

asmer_status asmer_cart_validate_internal(const uint8_t *bytes, uint64_t size, asmer_cart_info *out_info);
asmer_status asmer_cpu_step(asmer_runtime *runtime);

uint32_t asmer_crc32_begin(void);
uint32_t asmer_crc32_update(uint32_t crc, const uint8_t *bytes, uint64_t size);
uint32_t asmer_crc32_finish(uint32_t crc);

asmer_status asmer_runtime_read8(asmer_runtime *runtime, uint32_t address, uint8_t *value);
asmer_status asmer_runtime_read16(asmer_runtime *runtime, uint32_t address, uint16_t *value);
asmer_status asmer_runtime_read32(asmer_runtime *runtime, uint32_t address, uint32_t *value);
asmer_status asmer_runtime_write8(asmer_runtime *runtime, uint32_t address, uint8_t value);
asmer_status asmer_runtime_write16(asmer_runtime *runtime, uint32_t address, uint16_t value);
asmer_status asmer_runtime_write32(asmer_runtime *runtime, uint32_t address, uint32_t value);
uint32_t asmer_runtime_can_execute(uint32_t address);
void asmer_runtime_set_fault(asmer_runtime *runtime, uint32_t fault);
void asmer_runtime_set_video_mode(asmer_runtime *runtime, uint32_t mode);
void asmer_runtime_clear_video(asmer_runtime *runtime, uint8_t palette_index);
void asmer_runtime_expand_video(asmer_runtime *runtime);
void asmer_runtime_copy_to_memory(asmer_runtime *runtime, uint32_t address, const uint8_t *bytes, uint32_t size);
asmer_status asmer_runtime_submit_gpu_commands(asmer_runtime *runtime, uint32_t address, uint32_t byte_count);

#endif
