#include "asmer_tools/toolchain.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(expr) do { \
  if (!(expr)) { \
    fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #expr); \
    g_failures += 1; \
  } \
} while (0)

static uint32_t le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void test_assemble_encodes_labels_and_opcodes(void) {
  const char *source =
    ".const TARGET, 0x12345678\n"
    "main:\n"
    "  li r1, 41\n"
    "  addi r0, r1, 1\n"
    "  beq done\n"
    "  ldi r2, TARGET\n"
    "done:\n"
    "  halt\n";
  asmer_assemble_options options;
  asmer_byte_buffer output;
  char diagnostic[512];
  asmer_status status;

  options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  options.entry_address = options.base_address;
  diagnostic[0] = '\0';
  status = asmer_aasm_assemble_source(source, &options, &output, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "assembler diagnostic: %s\n", diagnostic);
    return;
  }
  CHECK(output.size == 24u);
  CHECK(le32(output.bytes + 0u) == ((ASMER_OPCODE_LDK << 24) | (1u << 20) | 41u));
  CHECK(le32(output.bytes + 4u) == ((ASMER_OPCODE_ADDI << 24) | (0u << 20) | (1u << 16) | 1u));
  CHECK((le32(output.bytes + 8u) >> 24) == ASMER_OPCODE_BEQ);
  CHECK(le32(output.bytes + 12u) == ((ASMER_OPCODE_LDI << 24) | (2u << 20)));
  CHECK(le32(output.bytes + 16u) == 0x12345678u);
  CHECK(le32(output.bytes + 20u) == (ASMER_OPCODE_HALT << 24));
  asmer_byte_buffer_free(&output);
}

static void test_pack_and_run_cart(void) {
  const char *source =
    "main:\n"
    "  li r4, 0x55\n"
    "  li r0, 2\n"
    "  li r1, 0x7fff\n"
    "  sys 0x000206\n"
    "  li r0, 2\n"
    "  sys 0x000201\n"
    "  halt\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_cpu_state cpu;
  asmer_video_frame_view view;
  uint8_t *pixels;
  char diagnostic[512];
  asmer_status status;

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  status = asmer_aasm_assemble_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "assembler diagnostic: %s\n", diagnostic);
    return;
  }

  pack_options.cart_id = "test.toolchain";
  pack_options.title = "Toolchain Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  status = asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "packer diagnostic: %s\n", diagnostic);
    asmer_byte_buffer_free(&code);
    return;
  }
  CHECK(asmer_validate_cart(cart.bytes, cart.size) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
    CHECK(cpu.halted == 1u);
    CHECK(cpu.r[4] == 0x55u);
    view = asmer_runtime_get_video(runtime);
    pixels = (uint8_t *)(uintptr_t)view.indexed_pixels;
    CHECK(pixels != 0);
    if (pixels != 0) {
      CHECK(pixels[0] == 2u);
      CHECK(pixels[(uint64_t)view.width * view.height - 1u] == 2u);
    }
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_input_and_save_syscalls(void) {
  const char *source =
    "main:\n"
    "  li r0, 4\n"
    "  sys 0x000101\n"
    "  mov r4, r0\n"
    "  li r0, 0\n"
    "  sys 0x000104\n"
    "  mov r5, r0\n"
    "  li r0, 0\n"
    "  sys 0x000105\n"
    "  mov r6, r1\n"
    "  li r10, 0x4300\n"
    "  mov r0, r10\n"
    "  li r1, 4\n"
    "  sys 0x000106\n"
    "  mov r7, r0\n"
    "  li r11, 0x4400\n"
    "  li r1, 65\n"
    "  st8 [r11 + 0], r1\n"
    "  li r1, 83\n"
    "  st8 [r11 + 1], r1\n"
    "  li r1, 77\n"
    "  st8 [r11 + 2], r1\n"
    "  li r1, 82\n"
    "  st8 [r11 + 3], r1\n"
    "  li r0, 0\n"
    "  mov r1, r11\n"
    "  li r2, 4\n"
    "  sys 0x000402\n"
    "  mov r8, r0\n"
    "  li r12, 0x4500\n"
    "  li r0, 0\n"
    "  mov r1, r12\n"
    "  li r2, 4\n"
    "  sys 0x000401\n"
    "  mov r9, r0\n"
    "  ld8 r12, [r12 + 0]\n"
    "  halt\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_input_frame input;
  asmer_cpu_state cpu;
  char diagnostic[512];
  asmer_status status;

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  status = asmer_aasm_assemble_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "assembler diagnostic: %s\n", diagnostic);
    return;
  }

  pack_options.cart_id = "test.syscalls";
  pack_options.title = "Syscall Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 16u;
  pack_options.save_schema = 7u;
  status = asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "packer diagnostic: %s\n", diagnostic);
    asmer_byte_buffer_free(&code);
    return;
  }

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    memset(&input, 0, sizeof(input));
    input.actions_down = 1u << 4;
    input.axes[0] = 0x00008000;
    input.pointers[0].active = 1u;
    input.pointers[0].x = 123;
    input.pointers[0].y = 45;
    input.pointers[0].buttons = 3u;
    input.text[0] = 't';
    input.text[1] = 'e';
    input.text[2] = 'x';
    input.text[3] = 't';
    input.text_len = 4u;
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_set_input(runtime, &input) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
    CHECK(cpu.halted == 1u);
    CHECK(cpu.r[4] == 1u);
    CHECK(cpu.r[5] == 0x00008000u);
    CHECK(cpu.r[6] == 123u);
    CHECK(cpu.r[7] == 4u);
    CHECK(cpu.r[8] == 4u);
    CHECK(cpu.r[9] == 4u);
    CHECK(cpu.r[12] == 65u);
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_high_address_fault(void) {
  const char *source =
    "main:\n"
    "  li r0, 0x01000000\n"
    "  ld8 r1, [r0 + 0]\n"
    "  halt\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_cpu_state cpu;
  char diagnostic[512];

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  CHECK(asmer_aasm_assemble_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  pack_options.cart_id = "test.highaddr";
  pack_options.title = "High Address Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  CHECK(asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_RUNTIME_FAULT);
    CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
    CHECK(cpu.fault == ASMER_FAULT_HIGH_ADDRESS);
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_gpu_command_buffer(void) {
  const char *source =
    "main:\n"
    "  ldi r0, commands\n"
    "  li r1, 28\n"
    "  sys 0x000207\n"
    "  halt\n"
    "  .align 4\n"
    "commands:\n"
    "  .word 0x00000201, 1\n"
    "  .word 0x00000402, 0x00020003, 0x00040005, 7\n"
    "  .word 0x00000100\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_video_frame_view view;
  uint8_t *pixels;
  char diagnostic[512];

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  CHECK(asmer_aasm_assemble_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  pack_options.cart_id = "test.gpu.cmd";
  pack_options.title = "GPU Command Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  CHECK(asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    uint64_t state_size = 0u;
    uint8_t *state;
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    view = asmer_runtime_get_video(runtime);
    pixels = (uint8_t *)(uintptr_t)view.indexed_pixels;
    CHECK(pixels != 0);
    if (pixels != 0) {
      CHECK(pixels[0] == 1u);
      CHECK(pixels[(uint64_t)2u * view.width + 3u] == 7u);
      CHECK(pixels[(uint64_t)5u * view.width + 7u] == 7u);
      CHECK(pixels[(uint64_t)6u * view.width + 8u] == 1u);
    }
    CHECK(asmer_runtime_save_state(runtime, 0, 0u, &state_size) == ASMER_STATUS_BUFFER_TOO_SMALL);
    state = (uint8_t *)malloc((size_t)state_size);
    CHECK(state != 0);
    if (state != 0) {
      CHECK(asmer_runtime_save_state(runtime, state, state_size, &state_size) == ASMER_STATUS_OK);
      CHECK(asmer_runtime_reset(runtime) == ASMER_STATUS_OK);
      CHECK(asmer_runtime_load_state(runtime, state, state_size) == ASMER_STATUS_OK);
      view = asmer_runtime_get_video(runtime);
      pixels = (uint8_t *)(uintptr_t)view.indexed_pixels;
      CHECK(pixels[(uint64_t)2u * view.width + 3u] == 7u);
      free(state);
    }
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_gpu_tile_layer_render(void) {
  const char *source =
    "main:\n"
    "  ldi r0, commands\n"
    "  li r1, 36\n"
    "  sys 0x000207\n"
    "  li r2, 0x0D1100\n"
    "  li r1, 7\n"
    "  out [r2 + 0], r1\n"
    "  li r1, 0x4000\n"
    "  out [r2 + 4], r1\n"
    "  li r1, 0x00010001\n"
    "  out [r2 + 8], r1\n"
    "  li r1, 0xC000\n"
    "  out [r2 + 12], r1\n"
    "  li r1, -1\n"
    "  out [r2 + 24], r1\n"
    "  halt\n"
    "tiledata:\n"
    "  .byte 9,9,9,9,9,9,9,9\n"
    "  .byte 9,9,9,9,9,9,9,9\n"
    "  .byte 9,9,9,9,9,9,9,9\n"
    "  .byte 9,9,9,9,9,9,9,9\n"
    "  .byte 9,9,9,9,9,9,9,9\n"
    "  .byte 9,9,9,9,9,9,9,9\n"
    "  .byte 9,9,9,9,9,9,9,9\n"
    "  .byte 9,9,9,9,9,9,9,9\n"
    "tilemap:\n"
    "  .word 0\n"
    "  .align 4\n"
    "commands:\n"
    "  .word 0x00000404, tiledata, 0x0000C000, 64\n"
    "  .word 0x00000404, tilemap, 0x00004000, 4\n"
    "  .word 0x00000100\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_video_frame_view view;
  uint8_t *pixels;
  char diagnostic[512];
  asmer_status status;

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  status = asmer_aasm_assemble_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "assembler diagnostic: %s\n", diagnostic);
    return;
  }

  pack_options.cart_id = "test.gpu.tiles";
  pack_options.title = "GPU Tile Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  CHECK(asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    view = asmer_runtime_get_video(runtime);
    pixels = (uint8_t *)(uintptr_t)view.indexed_pixels;
    CHECK(pixels != 0);
    if (pixels != 0) {
      CHECK(pixels[0] == 9u);
      CHECK(pixels[7u] == 9u);
      CHECK(pixels[(uint64_t)7u * view.width + 7u] == 9u);
      CHECK(pixels[8u] == 0u);
    }
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_gpu_sprite_render(void) {
  const char *source =
    "main:\n"
    "  ldi r0, commands\n"
    "  li r1, 36\n"
    "  sys 0x000207\n"
    "  li r2, 0x0D1300\n"
    "  li r1, 0x1000\n"
    "  out [r2 + 0], r1\n"
    "  li r1, 1\n"
    "  out [r2 + 4], r1\n"
    "  li r1, 0xC200\n"
    "  out [r2 + 8], r1\n"
    "  li r1, -1\n"
    "  out [r2 + 12], r1\n"
    "  halt\n"
    "sprdata:\n"
    "  .byte 12,12,12,12,12,12,12,12\n"
    "  .byte 12,12,12,12,12,12,12,12\n"
    "  .byte 12,12,12,12,12,12,12,12\n"
    "  .byte 12,12,12,12,12,12,12,12\n"
    "  .byte 12,12,12,12,12,12,12,12\n"
    "  .byte 12,12,12,12,12,12,12,12\n"
    "  .byte 12,12,12,12,12,12,12,12\n"
    "  .byte 12,12,12,12,12,12,12,12\n"
    "sprrec:\n"
    "  .byte 10,0,5,0,0,0,0,0\n"
    "  .byte 1,0,0,0,0,0,0,0\n"
    "  .align 4\n"
    "commands:\n"
    "  .word 0x00000404, sprdata, 0x0000C200, 64\n"
    "  .word 0x00000404, sprrec, 0x00001000, 16\n"
    "  .word 0x00000100\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_video_frame_view view;
  uint8_t *pixels;
  char diagnostic[512];
  asmer_status status;

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  status = asmer_aasm_assemble_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "assembler diagnostic: %s\n", diagnostic);
    return;
  }

  pack_options.cart_id = "test.gpu.sprites";
  pack_options.title = "GPU Sprite Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  CHECK(asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    view = asmer_runtime_get_video(runtime);
    pixels = (uint8_t *)(uintptr_t)view.indexed_pixels;
    CHECK(pixels != 0);
    if (pixels != 0) {
      CHECK(pixels[(uint64_t)5u * view.width + 10u] == 12u);
      CHECK(pixels[(uint64_t)12u * view.width + 17u] == 12u);
      CHECK(pixels[(uint64_t)12u * view.width + 18u] == 0u);
    }
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_apu_wavetable_audio(void) {
  const char *source =
    "main:\n"
    "  li r2, 0x0C0000\n"
    "  li r1, 64\n"
    "  st8 [r2 + 0], r1\n"
    "  li r2, 0x0D2000\n"
    "  li r1, 1\n"
    "  out [r2 + 0], r1\n"
    "  li r1, 0x10000\n"
    "  out [r2 + 8], r1\n"
    "  li r3, 0x0D2100\n"
    "  li r1, 1\n"
    "  out [r3 + 0], r1\n"
    "  li r1, 0\n"
    "  out [r3 + 4], r1\n"
    "  li r1, 0x10000\n"
    "  out [r3 + 8], r1\n"
    "  li r1, 0\n"
    "  out [r3 + 12], r1\n"
    "  out [r3 + 16], r1\n"
    "  out [r3 + 28], r1\n"
    "  halt\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  int16_t audio[8];
  uint32_t i;
  char diagnostic[512];
  asmer_status status;

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  status = asmer_aasm_assemble_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "assembler diagnostic: %s\n", diagnostic);
    return;
  }

  pack_options.cart_id = "test.apu.wavetable";
  pack_options.title = "APU Wavetable Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  CHECK(asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    int16_t *hash_audio;
    uint8_t *hash_bytes;
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_read_audio(runtime, audio, 4u) == 4u);
    for (i = 0u; i < 8u; ++i) {
      CHECK(audio[i] == 8192);
    }
    hash_audio = (int16_t *)malloc(48000u * 2u * sizeof(int16_t));
    hash_bytes = (uint8_t *)malloc(48000u * 4u);
    CHECK(hash_audio != 0);
    CHECK(hash_bytes != 0);
    if (hash_audio != 0 && hash_bytes != 0) {
      CHECK(asmer_runtime_read_audio(runtime, hash_audio, 48000u) == 48000u);
      for (i = 0u; i < 48000u * 2u; ++i) {
        uint16_t sample = (uint16_t)hash_audio[i];
        hash_bytes[i * 2u] = (uint8_t)(sample & 255u);
        hash_bytes[i * 2u + 1u] = (uint8_t)((sample >> 8) & 255u);
      }
      CHECK(asmer_crc32(hash_bytes, 48000u * 4u) == 0xC15FD5AFu);
    }
    free(hash_audio);
    free(hash_bytes);
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_asc_compile_and_run(void) {
  const char *source =
    "fn main() {\n"
    "  gfx.clear(6);\n"
    "  gfx.present();\n"
    "  return;\n"
    "}\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_video_frame_view view;
  uint8_t *pixels;
  char diagnostic[512];
  asmer_status status;

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  status = asmer_asc_compile_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "AsC diagnostic: %s\n", diagnostic);
    return;
  }

  pack_options.cart_id = "test.asc";
  pack_options.title = "AsC Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  CHECK(asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    view = asmer_runtime_get_video(runtime);
    pixels = (uint8_t *)(uintptr_t)view.indexed_pixels;
    CHECK(pixels != 0);
    if (pixels != 0) {
      CHECK(pixels[0] == 6u);
      CHECK(pixels[(uint64_t)view.width * view.height - 1u] == 6u);
    }
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_mira_compile_and_run(void) {
  const char *source =
    "def main():\n"
    "    screen.clear(4)\n"
    "    screen.present()\n"
    "    return\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_video_frame_view view;
  uint8_t *pixels;
  char diagnostic[512];
  asmer_status status;

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  status = asmer_mira_compile_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "Mira diagnostic: %s\n", diagnostic);
    return;
  }

  pack_options.cart_id = "test.mira";
  pack_options.title = "Mira Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  CHECK(asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    view = asmer_runtime_get_video(runtime);
    pixels = (uint8_t *)(uintptr_t)view.indexed_pixels;
    CHECK(pixels != 0);
    if (pixels != 0) {
      CHECK(pixels[0] == 4u);
      CHECK(pixels[(uint64_t)view.width * view.height - 1u] == 4u);
    }
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_shade_compile_asset(void) {
  const char *source =
    "shader pass {\n"
    "  fragment color main(vec2 uv, color src) {\n"
    "    return src;\n"
    "  }\n"
    "}\n";
  asmer_byte_buffer shader;
  char diagnostic[512];
  asmer_status status = asmer_shade_compile_source(source, &shader, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "Shade diagnostic: %s\n", diagnostic);
    return;
  }
  CHECK(shader.size == 36u);
  CHECK(memcmp(shader.bytes, "ASHD", 4u) == 0);
  CHECK(le32(shader.bytes + 8u) == 32u);
  CHECK(le32(shader.bytes + 12u) == 4u);
  CHECK(le32(shader.bytes + 24u) == asmer_crc32((const uint8_t *)"pass", 4u));
  asmer_byte_buffer_free(&shader);
}

static void test_cpu_opcode_family_cart(void) {
  const char *source =
    "main:\n"
    "  li r0, 5\n"
    "  li r1, 2\n"
    "  add r2, r0, r1\n"
    "  sub r3, r2, r1\n"
    "  mul r4, r3, r1\n"
    "  div r5, r4, r1\n"
    "  mod r6, r4, r3\n"
    "  neg r7, r1\n"
    "  and r8, r2, r3\n"
    "  or r8, r8, r1\n"
    "  xor r8, r8, r1\n"
    "  not r9, r8\n"
    "  shli r10, r1, 3\n"
    "  shri r10, r10, 1\n"
    "  sari r7, r7, 1\n"
    "  rol r10, r10, r1\n"
    "  ror r10, r10, r1\n"
    "  li r11, 0x5000\n"
    "  st32 [r11 + 0], r10\n"
    "  ld32 r12, [r11 + 0]\n"
    "  push r12\n"
    "  pop r0\n"
    "  cmp r0, r12\n"
    "  beq cmp_ok\n"
    "  trap 1\n"
    "cmp_ok:\n"
    "  cmpi r3, 6\n"
    "  blt branch_ok\n"
    "  trap 2\n"
    "branch_ok:\n"
    "  li r0, 0x00018000\n"
    "  li r1, 0x00020000\n"
    "  fmul r2, r0, r1\n"
    "  fdiv r3, r2, r1\n"
    "  ffloor r4, r2\n"
    "  fceil r5, r2\n"
    "  li r6, 0x0D0000\n"
    "  in r7, [r6 + 0]\n"
    "  call subroutine\n"
    "  ldi r8, tail_target\n"
    "  tail r8\n"
    "subroutine:\n"
    "  li r13, 77\n"
    "  ret\n"
    "tail_target:\n"
    "  li r14, 88\n"
    "  halt\n";
  asmer_assemble_options assemble_options;
  asmer_pack_options pack_options;
  asmer_byte_buffer code;
  asmer_byte_buffer cart;
  asmer_runtime *runtime;
  asmer_cpu_state cpu;
  char diagnostic[512];
  asmer_status status;

  assemble_options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  assemble_options.entry_address = assemble_options.base_address;
  status = asmer_aasm_assemble_source(source, &assemble_options, &code, diagnostic, sizeof(diagnostic));
  CHECK(status == ASMER_STATUS_OK);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "CPU assembler diagnostic: %s\n", diagnostic);
    return;
  }

  pack_options.cart_id = "test.cpu.family";
  pack_options.title = "CPU Family Test";
  pack_options.version = "0.1.0";
  pack_options.display = "wide";
  pack_options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  pack_options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  pack_options.save_size = 0u;
  pack_options.save_schema = 0u;
  CHECK(asmer_pack_minimal_cart(code.bytes, code.size, &pack_options, &cart, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    CHECK(asmer_runtime_load_cart(runtime, cart.bytes, cart.size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
    CHECK(cpu.halted == 1u);
    CHECK(cpu.fault == ASMER_FAULT_NONE);
    CHECK(cpu.r[13] == 77u);
    CHECK(cpu.r[14] == 88u);
    CHECK(cpu.r[7] == ASMER_MACHINE_VERSION_PACKED);
    asmer_runtime_destroy(runtime);
  }

  asmer_byte_buffer_free(&cart);
  asmer_byte_buffer_free(&code);
}

static void test_palette_asset_packer(void) {
  const uint16_t colors[3] = {0x0000u, 0x03E0u, 0x7C00u};
  asmer_byte_buffer asset;
  char diagnostic[256];
  CHECK(asmer_pack_palette_asset(colors, 3u, 5u, 42u, &asset, diagnostic, sizeof(diagnostic)) == ASMER_STATUS_OK);
  CHECK(asset.size == 42u);
  CHECK(memcmp(asset.bytes, "APAL", 4u) == 0);
  CHECK(le32(asset.bytes + 8u) == 32u);
  CHECK(le32(asset.bytes + 12u) == 10u);
  CHECK(le32(asset.bytes + 20u) == 42u);
  CHECK(asset.bytes[32u] == 3u);
  CHECK(asset.bytes[34u] == 5u);
  CHECK(le32(asset.bytes + 24u) == asmer_crc32(asset.bytes + 32u, 10u));
  asmer_byte_buffer_free(&asset);
}

int main(void) {
  test_assemble_encodes_labels_and_opcodes();
  test_pack_and_run_cart();
  test_input_and_save_syscalls();
  test_high_address_fault();
  test_gpu_command_buffer();
  test_gpu_tile_layer_render();
  test_gpu_sprite_render();
  test_apu_wavetable_audio();
  test_asc_compile_and_run();
  test_mira_compile_and_run();
  test_shade_compile_asset();
  test_cpu_opcode_family_cart();
  test_palette_asset_packer();

  if (g_failures != 0) {
    fprintf(stderr, "%d test failure(s)\n", g_failures);
    return 1;
  }
  printf("asmer_toolchain_tests: ok\n");
  return 0;
}
