#include "asmer/asmer.h"

#include <stddef.h>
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

static void set_le16(uint8_t *p, uint16_t value) {
  p[0] = (uint8_t)(value & 255u);
  p[1] = (uint8_t)((value >> 8) & 255u);
}

static void set_le32(uint8_t *p, uint32_t value) {
  p[0] = (uint8_t)(value & 255u);
  p[1] = (uint8_t)((value >> 8) & 255u);
  p[2] = (uint8_t)((value >> 16) & 255u);
  p[3] = (uint8_t)((value >> 24) & 255u);
}

static uint32_t fourcc(const char text[4]) {
  return (uint32_t)(uint8_t)text[0] |
         ((uint32_t)(uint8_t)text[1] << 8) |
         ((uint32_t)(uint8_t)text[2] << 16) |
         ((uint32_t)(uint8_t)text[3] << 24);
}

static uint32_t cart_crc_zeroed(const uint8_t *bytes, uint64_t size) {
  uint8_t *copy = (uint8_t *)malloc((size_t)size);
  uint32_t crc;
  CHECK(copy != 0);
  if (copy == 0) {
    return 0u;
  }
  memcpy(copy, bytes, (size_t)size);
  memset(copy + 52u, 0, 4u);
  crc = asmer_crc32(copy, size);
  free(copy);
  return crc;
}

static uint8_t *build_minimal_cart(uint64_t *out_size) {
  static const char manifest[] =
    "[cart]\n"
    "id = \"test.minimal\"\n"
    "title = \"Minimal\"\n"
    "version = \"0.1.0\"\n"
    "profile = \"base\"\n"
    "\n"
    "[runtime]\n"
    "display = \"wide\"\n"
    "entry = \"main\"\n"
    "\n"
    "[save]\n"
    "size = 0\n"
    "schema = 0\n";
  const uint32_t chunk_count = 2u;
  const uint32_t table_offset = ASMER_CART_HEADER_SIZE;
  const uint32_t manifest_offset = ASMER_CART_HEADER_SIZE + chunk_count * ASMER_CART_CHUNK_ENTRY_SIZE;
  const uint32_t manifest_size = (uint32_t)(sizeof(manifest) - 1u);
  const uint32_t code_offset = manifest_offset + manifest_size;
  const uint32_t code_size = ASMER_BOOT_BLOCK_SIZE + 4u;
  const uint64_t total_size = (uint64_t)code_offset + code_size;
  uint8_t *cart = (uint8_t *)calloc(1u, (size_t)total_size);
  uint8_t *entry;

  CHECK(cart != 0);
  if (cart == 0) {
    *out_size = 0u;
    return 0;
  }

  memcpy(cart, ASMER_CART_MAGIC, ASMER_CART_MAGIC_SIZE);
  set_le16(cart + 8u, ASMER_CART_FORMAT_MAJOR);
  set_le16(cart + 10u, ASMER_CART_FORMAT_MINOR);
  set_le16(cart + 12u, ASMER_VERSION_MAJOR);
  set_le16(cart + 14u, ASMER_VERSION_MINOR);
  set_le32(cart + 16u, ASMER_PROFILE_BASE);
  set_le32(cart + 20u, ASMER_CART_HEADER_SIZE);
  set_le32(cart + 24u, table_offset);
  set_le32(cart + 28u, chunk_count);
  set_le32(cart + 32u, code_size);
  set_le32(cart + 36u, ASMER_CART_BANK_SIZE);
  set_le32(cart + 40u, 0u);
  set_le32(cart + 44u, ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE);
  set_le32(cart + 48u, 0u);

  memcpy(cart + manifest_offset, manifest, manifest_size);
  memcpy(cart + code_offset, ASMER_BOOT_MAGIC, ASMER_BOOT_MAGIC_SIZE);
  set_le32(cart + code_offset + 8u, ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE);
  set_le32(cart + code_offset + 12u, ASMER_DEFAULT_STACK_TOP);
  set_le32(cart + code_offset + 20u, 1u);
  set_le32(cart + code_offset + ASMER_BOOT_BLOCK_SIZE, ASMER_OPCODE_HALT << 24);

  entry = cart + table_offset;
  set_le32(entry + 0u, fourcc("MANF"));
  set_le32(entry + 8u, manifest_offset);
  set_le32(entry + 12u, manifest_size);
  set_le32(entry + 16u, manifest_size);
  set_le32(entry + 20u, asmer_crc32(cart + manifest_offset, manifest_size));

  entry += ASMER_CART_CHUNK_ENTRY_SIZE;
  set_le32(entry + 0u, fourcc("CODE"));
  set_le32(entry + 8u, code_offset);
  set_le32(entry + 12u, code_size);
  set_le32(entry + 16u, code_size);
  set_le32(entry + 20u, asmer_crc32(cart + code_offset, code_size));

  set_le32(cart + 52u, cart_crc_zeroed(cart, total_size));
  *out_size = total_size;
  return cart;
}

static void test_constants(void) {
  CHECK(ASMER_ADDRESS_SPACE_SIZE == 16u * 1024u * 1024u);
  CHECK(ASMER_WORK_RAM_START == 0x000000u);
  CHECK(ASMER_WORK_RAM_END == 0x07FFFFu);
  CHECK(ASMER_VRAM_START == 0x080000u);
  CHECK(ASMER_AUDIO_RAM_START == 0x0C0000u);
  CHECK(ASMER_MMIO_START == 0x0D0000u);
  CHECK(ASMER_SYSTEM_ROM_START == 0x0E0000u);
  CHECK(ASMER_CART_RAM_START == 0x100000u);
  CHECK(ASMER_FIXED_ROM_START == 0x200000u);
  CHECK(ASMER_BANKED_ROM_END == 0xFFFFFFu);
  CHECK(ASMER_CPU_CYCLES_PER_FRAME == 300000u);
  CHECK(ASMER_AUDIO_RATE_HZ == 48000u);
}

static void test_public_abi_shapes(void) {
  CHECK(sizeof(uint8_t) == 1u);
  CHECK(sizeof(uint16_t) == 2u);
  CHECK(sizeof(uint32_t) == 4u);
  CHECK(sizeof(uint64_t) == 8u);
  CHECK(sizeof(int32_t) == 4u);
  CHECK(offsetof(asmer_config, profile_id) == 0u);
  CHECK(offsetof(asmer_cpu_state, r) == 0u);
  CHECK(offsetof(asmer_video_frame_view, indexed_pixels) % 8u == 0u);
  CHECK(sizeof(((asmer_input_frame *)0)->axes) == ASMER_INPUT_AXIS_COUNT * sizeof(int32_t));
  CHECK(sizeof(((asmer_input_frame *)0)->text) == ASMER_INPUT_TEXT_BYTES * sizeof(uint8_t));
}

static void test_crc32(void) {
  const uint8_t vector[] = "123456789";
  CHECK(asmer_crc32(vector, 9u) == 0xCBF43926u);
  CHECK(asmer_crc32(0, 0u) == 0u);
}

static void test_runtime_reset(void) {
  asmer_runtime *runtime = asmer_runtime_create(0, 0);
  asmer_video_frame_view view;
  asmer_cpu_state cpu;
  CHECK(runtime != 0);
  if (runtime == 0) {
    return;
  }

  CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
  CHECK(cpu.pc == ASMER_SYSTEM_ROM_START);
  CHECK(cpu.r[15] == ASMER_DEFAULT_STACK_TOP);
  CHECK((cpu.flags & ASMER_FLAG_K) != 0u);
  CHECK(cpu.fault == ASMER_FAULT_NONE);

  view = asmer_runtime_get_video(runtime);
  CHECK(view.mode == ASMER_DISPLAY_WIDE);
  CHECK(view.width == ASMER_DISPLAY_WIDE_WIDTH);
  CHECK(view.height == ASMER_DISPLAY_WIDE_HEIGHT);
  CHECK(view.indexed_pixels != 0u);
  CHECK(view.rgb_pixels != 0u);

  CHECK(asmer_runtime_reset(runtime) == ASMER_STATUS_OK);
  CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
  CHECK(cpu.pc == ASMER_SYSTEM_ROM_START);
  asmer_runtime_destroy(runtime);
}

static void test_cart_validation(void) {
  uint64_t size = 0u;
  uint8_t *cart = build_minimal_cart(&size);
  asmer_runtime *runtime;
  asmer_cpu_state cpu;
  CHECK(cart != 0);
  if (cart == 0) {
    return;
  }

  CHECK(asmer_validate_cart(cart, size) == ASMER_STATUS_OK);

  cart[0] = 'X';
  CHECK(asmer_validate_cart(cart, size) == ASMER_STATUS_CART_BAD_MAGIC);
  cart[0] = 'A';

  cart[52] ^= 0x55u;
  CHECK(asmer_validate_cart(cart, size) == ASMER_STATUS_CART_BAD_CRC);
  cart[52] ^= 0x55u;

  set_le32(cart + 36u, 1234u);
  set_le32(cart + 52u, cart_crc_zeroed(cart, size));
  CHECK(asmer_validate_cart(cart, size) == ASMER_STATUS_CART_BAD_BANK_SIZE);
  set_le32(cart + 36u, ASMER_CART_BANK_SIZE);
  set_le32(cart + 52u, cart_crc_zeroed(cart, size));

  set_le32(cart + 44u, ASMER_CART_RAM_START);
  set_le32(cart + 52u, cart_crc_zeroed(cart, size));
  CHECK(asmer_validate_cart(cart, size) == ASMER_STATUS_CART_BAD_ENTRY);
  set_le32(cart + 44u, ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE);
  set_le32(cart + 52u, cart_crc_zeroed(cart, size));

  runtime = asmer_runtime_create(0, 0);
  CHECK(runtime != 0);
  if (runtime != 0) {
    CHECK(asmer_runtime_load_cart(runtime, cart, size) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
    CHECK(cpu.pc == ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE);
    CHECK(cpu.r[15] == ASMER_DEFAULT_STACK_TOP);
    CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
    CHECK(cpu.halted == 1u);
    CHECK(cpu.cycles == 1u);
    asmer_runtime_destroy(runtime);
  }

  free(cart);
}

static void test_input_and_audio(void) {
  asmer_runtime *runtime = asmer_runtime_create(0, 0);
  asmer_input_frame input;
  int16_t audio[64];
  uint32_t i;
  CHECK(runtime != 0);
  if (runtime == 0) {
    return;
  }

  memset(&input, 0, sizeof(input));
  input.actions_down = 1u << 4;
  CHECK(asmer_runtime_set_input(runtime, &input) == ASMER_STATUS_OK);
  CHECK(asmer_runtime_read_audio(runtime, audio, 32u) == 32u);
  for (i = 0u; i < 64u; ++i) {
    CHECK(audio[i] == 0);
  }

  asmer_runtime_destroy(runtime);
}

static void test_save_state_round_trip(void) {
  uint64_t cart_size = 0u;
  uint8_t *cart = build_minimal_cart(&cart_size);
  asmer_runtime *runtime = asmer_runtime_create(0, 0);
  uint64_t needed = 0u;
  uint8_t *state;
  asmer_cpu_state cpu;

  CHECK(cart != 0);
  CHECK(runtime != 0);
  if (cart == 0 || runtime == 0) {
    free(cart);
    asmer_runtime_destroy(runtime);
    return;
  }

  CHECK(asmer_runtime_load_cart(runtime, cart, cart_size) == ASMER_STATUS_OK);
  CHECK(asmer_runtime_step_frame(runtime) == ASMER_STATUS_OK);
  CHECK(asmer_runtime_save_state(runtime, 0, 0u, &needed) == ASMER_STATUS_BUFFER_TOO_SMALL);
  CHECK(needed > ASMER_STATE_HEADER_SIZE);
  state = (uint8_t *)malloc((size_t)needed);
  CHECK(state != 0);
  if (state != 0) {
    CHECK(asmer_runtime_save_state(runtime, state, needed, &needed) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_reset(runtime) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_load_state(runtime, state, needed) == ASMER_STATUS_OK);
    CHECK(asmer_runtime_get_cpu_state(runtime, &cpu) == ASMER_STATUS_OK);
    CHECK(cpu.halted == 1u);
    CHECK(cpu.cycles == 1u);
    free(state);
  }

  asmer_runtime_destroy(runtime);
  free(cart);
}

int main(void) {
  test_constants();
  test_public_abi_shapes();
  test_crc32();
  test_runtime_reset();
  test_cart_validation();
  test_input_and_audio();
  test_save_state_round_trip();

  if (g_failures != 0) {
    fprintf(stderr, "%d test failure(s)\n", g_failures);
    return 1;
  }
  printf("asmer_runtime_tests: ok\n");
  return 0;
}
