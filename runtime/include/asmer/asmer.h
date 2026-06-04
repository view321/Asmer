#ifndef ASMER_H
#define ASMER_H

#include <stdint.h>

#include "asmer/asmer_constants.h"

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) && defined(ASMER_SHARED)
#  if defined(ASMER_BUILDING)
#    define ASMER_API __declspec(dllexport)
#  else
#    define ASMER_API __declspec(dllimport)
#  endif
#else
#  define ASMER_API
#endif

typedef int32_t asmer_status;

#define ASMER_STATUS_OK ((asmer_status)0)
#define ASMER_STATUS_INVALID_ARGUMENT ((asmer_status)-1)
#define ASMER_STATUS_OUT_OF_MEMORY ((asmer_status)-2)
#define ASMER_STATUS_UNSUPPORTED ((asmer_status)-3)
#define ASMER_STATUS_BAD_STATE ((asmer_status)-4)
#define ASMER_STATUS_BUFFER_TOO_SMALL ((asmer_status)-5)
#define ASMER_STATUS_HOST_CALLBACK_FAILED ((asmer_status)-6)
#define ASMER_STATUS_RUNTIME_FAULT ((asmer_status)-7)
#define ASMER_STATUS_LIMIT ((asmer_status)-8)
#define ASMER_STATUS_CART_BAD_MAGIC ((asmer_status)-100)
#define ASMER_STATUS_CART_TOO_SMALL ((asmer_status)-101)
#define ASMER_STATUS_CART_UNSUPPORTED_VERSION ((asmer_status)-102)
#define ASMER_STATUS_CART_UNSUPPORTED_MACHINE ((asmer_status)-103)
#define ASMER_STATUS_CART_UNSUPPORTED_PROFILE ((asmer_status)-104)
#define ASMER_STATUS_CART_BAD_HEADER ((asmer_status)-105)
#define ASMER_STATUS_CART_BAD_CHUNK_TABLE ((asmer_status)-106)
#define ASMER_STATUS_CART_BAD_CRC ((asmer_status)-107)
#define ASMER_STATUS_CART_MISSING_CHUNK ((asmer_status)-108)
#define ASMER_STATUS_CART_BAD_CHUNK ((asmer_status)-109)
#define ASMER_STATUS_CART_BAD_ENTRY ((asmer_status)-110)
#define ASMER_STATUS_CART_BAD_BANK_SIZE ((asmer_status)-111)
#define ASMER_STATUS_CART_BAD_MANIFEST ((asmer_status)-112)
#define ASMER_STATUS_CART_SAVE_TOO_LARGE ((asmer_status)-113)
#define ASMER_STATUS_CART_UNSUPPORTED_COMPRESSION ((asmer_status)-114)

#define ASMER_SYSCALL_ERR_INVALID ((int32_t)-1)
#define ASMER_SYSCALL_ERR_UNSUPPORTED ((int32_t)-2)
#define ASMER_SYSCALL_ERR_DENIED ((int32_t)-3)
#define ASMER_SYSCALL_ERR_NOT_FOUND ((int32_t)-4)
#define ASMER_SYSCALL_ERR_LIMIT ((int32_t)-5)
#define ASMER_SYSCALL_ERR_BUSY ((int32_t)-6)
#define ASMER_SYSCALL_ERR_IO ((int32_t)-7)
#define ASMER_SYSCALL_ERR_FAULT ((int32_t)-8)

#define ASMER_FAULT_NONE 0u
#define ASMER_FAULT_INVALID_OPCODE 1u
#define ASMER_FAULT_MISALIGNED_MEMORY 2u
#define ASMER_FAULT_ROM_WRITE 3u
#define ASMER_FAULT_EXECUTE_PERMISSION 4u
#define ASMER_FAULT_DIVIDE_BY_ZERO 5u
#define ASMER_FAULT_ARITHMETIC_OVERFLOW 6u
#define ASMER_FAULT_PRIVILEGE 7u
#define ASMER_FAULT_DEBUG_TRAP 8u
#define ASMER_FAULT_HIGH_ADDRESS 9u
#define ASMER_FAULT_BAD_MEMORY_ACCESS 10u

typedef struct asmer_runtime asmer_runtime;

typedef struct asmer_config {
  uint32_t profile_id;
  uint32_t development_mode;
  uint32_t reserved0;
  uint32_t reserved1;
} asmer_config;

typedef struct asmer_host_callbacks {
  uint64_t user_data;
  uint32_t reserved0;
  uint32_t reserved1;
  uint32_t reserved2;
  uint32_t reserved3;
} asmer_host_callbacks;

typedef struct asmer_pointer_state {
  uint32_t active;
  int32_t x;
  int32_t y;
  uint32_t buttons;
} asmer_pointer_state;

typedef struct asmer_input_frame {
  uint64_t frame_index;
  uint32_t actions_down;
  uint32_t actions_pressed;
  uint32_t actions_released;
  int32_t axes[ASMER_INPUT_AXIS_COUNT];
  asmer_pointer_state pointers[ASMER_INPUT_POINTER_COUNT];
  uint8_t text[ASMER_INPUT_TEXT_BYTES];
  uint32_t text_len;
} asmer_input_frame;

typedef struct asmer_video_frame_view {
  uint32_t mode;
  uint32_t width;
  uint32_t height;
  uint32_t indexed_stride;
  uint32_t rgb_stride;
  uint32_t palette_count;
  uint64_t indexed_pixels;
  uint64_t rgb_pixels;
  uint64_t palette_rgb555;
  uint64_t frame_index;
} asmer_video_frame_view;

typedef struct asmer_cpu_state {
  uint32_t r[16];
  uint32_t pc;
  uint32_t flags;
  uint64_t cycles;
  uint32_t fault;
  uint32_t halted;
} asmer_cpu_state;

ASMER_API asmer_runtime *asmer_runtime_create(const asmer_config *config, const asmer_host_callbacks *callbacks);
ASMER_API void asmer_runtime_destroy(asmer_runtime *runtime);
ASMER_API asmer_status asmer_runtime_load_cart(asmer_runtime *runtime, const uint8_t *bytes, uint64_t size);
ASMER_API asmer_status asmer_runtime_reset(asmer_runtime *runtime);
ASMER_API asmer_status asmer_runtime_set_input(asmer_runtime *runtime, const asmer_input_frame *input);
ASMER_API asmer_status asmer_runtime_step_frame(asmer_runtime *runtime);
ASMER_API asmer_video_frame_view asmer_runtime_get_video(const asmer_runtime *runtime);
ASMER_API uint32_t asmer_runtime_read_audio(asmer_runtime *runtime, int16_t *buffer, uint32_t frames);
ASMER_API asmer_status asmer_runtime_save_state(asmer_runtime *runtime, uint8_t *buffer, uint64_t capacity, uint64_t *bytes_written);
ASMER_API asmer_status asmer_runtime_load_state(asmer_runtime *runtime, const uint8_t *bytes, uint64_t size);
ASMER_API asmer_status asmer_runtime_get_cpu_state(const asmer_runtime *runtime, asmer_cpu_state *state);

ASMER_API asmer_status asmer_validate_cart(const uint8_t *bytes, uint64_t size);
ASMER_API uint32_t asmer_crc32(const uint8_t *bytes, uint64_t size);
ASMER_API const char *asmer_status_name(asmer_status status);

#ifdef __cplusplus
}
#endif

#endif
