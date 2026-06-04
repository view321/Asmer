#include "tool_common.h"

#include <stdio.h>

static uint64_t str_len_or_default(const char *text, const char *fallback) {
  return strlen(text != 0 ? text : fallback);
}

asmer_status asmer_pack_minimal_cart(const uint8_t *code,
                                     uint64_t code_size,
                                     const asmer_pack_options *options,
                                     asmer_byte_buffer *out,
                                     char *diagnostic,
                                     uint64_t diagnostic_capacity) {
  const char *cart_id;
  const char *title;
  const char *version;
  const char *display;
  uint32_t entry_point;
  uint32_t initial_stack;
  uint32_t save_size;
  uint32_t save_schema;
  char manifest[1024];
  int manifest_len;
  uint32_t chunk_count = 2u;
  uint32_t table_offset = ASMER_CART_HEADER_SIZE;
  uint32_t manifest_offset = ASMER_CART_HEADER_SIZE + chunk_count * ASMER_CART_CHUNK_ENTRY_SIZE;
  uint32_t code_offset;
  uint32_t fixed_rom_size;
  uint64_t total_size;
  uint8_t *cart;
  uint8_t *fixed_rom;
  uint8_t *entry;

  if (code == 0 || out == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  memset(out, 0, sizeof(*out));

  cart_id = options != 0 && options->cart_id != 0 ? options->cart_id : "local.cart";
  title = options != 0 && options->title != 0 ? options->title : "Local Cart";
  version = options != 0 && options->version != 0 ? options->version : "0.1.0";
  display = options != 0 && options->display != 0 ? options->display : "wide";
  entry_point = options != 0 && options->entry_point != 0u ? options->entry_point : (ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE);
  initial_stack = options != 0 && options->initial_stack != 0u ? options->initial_stack : ASMER_DEFAULT_STACK_TOP;
  save_size = options != 0 ? options->save_size : 0u;
  save_schema = options != 0 ? options->save_schema : 0u;

  if (str_len_or_default(cart_id, "") > 127u || str_len_or_default(title, "") > 127u ||
      str_len_or_default(version, "") > 31u || str_len_or_default(display, "") > 31u) {
    tool_diag(diagnostic, diagnostic_capacity, "manifest field too long");
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (code_size + ASMER_BOOT_BLOCK_SIZE > ASMER_FIXED_ROM_SIZE) {
    tool_diag(diagnostic, diagnostic_capacity, "fixed ROM code exceeds Base window");
    return ASMER_STATUS_CART_BAD_CHUNK;
  }
  if (entry_point < ASMER_FIXED_ROM_START || entry_point >= ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE + code_size) {
    tool_diag(diagnostic, diagnostic_capacity, "entry point outside generated fixed ROM");
    return ASMER_STATUS_CART_BAD_ENTRY;
  }

  manifest_len = snprintf(manifest, sizeof(manifest),
    "[cart]\n"
    "id = \"%s\"\n"
    "title = \"%s\"\n"
    "version = \"%s\"\n"
    "profile = \"base\"\n"
    "\n"
    "[runtime]\n"
    "display = \"%s\"\n"
    "entry = \"main\"\n"
    "\n"
    "[save]\n"
    "size = %u\n"
    "schema = %u\n",
    cart_id, title, version, display, save_size, save_schema);
  if (manifest_len <= 0 || (uint64_t)manifest_len >= sizeof(manifest)) {
    tool_diag(diagnostic, diagnostic_capacity, "manifest generation failed");
    return ASMER_STATUS_INVALID_ARGUMENT;
  }

  code_offset = manifest_offset + (uint32_t)manifest_len;
  fixed_rom_size = ASMER_BOOT_BLOCK_SIZE + (uint32_t)code_size;
  total_size = (uint64_t)code_offset + fixed_rom_size;
  cart = (uint8_t *)calloc(1u, (size_t)total_size);
  if (cart == 0) {
    return ASMER_STATUS_OUT_OF_MEMORY;
  }

  memcpy(cart, ASMER_CART_MAGIC, ASMER_CART_MAGIC_SIZE);
  tool_set_le16(cart + 8u, ASMER_CART_FORMAT_MAJOR);
  tool_set_le16(cart + 10u, ASMER_CART_FORMAT_MINOR);
  tool_set_le16(cart + 12u, ASMER_VERSION_MAJOR);
  tool_set_le16(cart + 14u, ASMER_VERSION_MINOR);
  tool_set_le32(cart + 16u, ASMER_PROFILE_BASE);
  tool_set_le32(cart + 20u, ASMER_CART_HEADER_SIZE);
  tool_set_le32(cart + 24u, table_offset);
  tool_set_le32(cart + 28u, chunk_count);
  tool_set_le32(cart + 32u, fixed_rom_size);
  tool_set_le32(cart + 36u, ASMER_CART_BANK_SIZE);
  tool_set_le32(cart + 40u, 0u);
  tool_set_le32(cart + 44u, entry_point);
  tool_set_le32(cart + 48u, 0u);
  tool_set_le64(cart + 56u, 0u);

  memcpy(cart + manifest_offset, manifest, (size_t)manifest_len);
  fixed_rom = cart + code_offset;
  memcpy(fixed_rom, ASMER_BOOT_MAGIC, ASMER_BOOT_MAGIC_SIZE);
  tool_set_le32(fixed_rom + 8u, entry_point);
  tool_set_le32(fixed_rom + 12u, initial_stack);
  tool_set_le32(fixed_rom + 16u, 0u);
  tool_set_le32(fixed_rom + 20u, 1u);
  memcpy(fixed_rom + ASMER_BOOT_BLOCK_SIZE, code, (size_t)code_size);

  entry = cart + table_offset;
  tool_set_le32(entry + 0u, tool_fourcc("MANF"));
  tool_set_le32(entry + 8u, manifest_offset);
  tool_set_le32(entry + 12u, (uint32_t)manifest_len);
  tool_set_le32(entry + 16u, (uint32_t)manifest_len);
  tool_set_le32(entry + 20u, asmer_crc32(cart + manifest_offset, (uint32_t)manifest_len));

  entry += ASMER_CART_CHUNK_ENTRY_SIZE;
  tool_set_le32(entry + 0u, tool_fourcc("CODE"));
  tool_set_le32(entry + 8u, code_offset);
  tool_set_le32(entry + 12u, fixed_rom_size);
  tool_set_le32(entry + 16u, fixed_rom_size);
  tool_set_le32(entry + 20u, asmer_crc32(fixed_rom, fixed_rom_size));

  tool_set_le32(cart + 52u, tool_cart_crc_zeroed(cart, total_size));

  {
    asmer_status validate = asmer_validate_cart(cart, total_size);
    if (validate != ASMER_STATUS_OK) {
      tool_diag(diagnostic, diagnostic_capacity, "internal pack validation failed: %s", asmer_status_name(validate));
      free(cart);
      return validate;
    }
  }

  out->bytes = cart;
  out->size = total_size;
  return ASMER_STATUS_OK;
}

asmer_status asmer_pack_palette_asset(const uint16_t *colors,
                                      uint32_t color_count,
                                      uint32_t first_index,
                                      uint32_t logical_id,
                                      asmer_byte_buffer *out,
                                      char *diagnostic,
                                      uint64_t diagnostic_capacity) {
  uint32_t payload_size;
  uint64_t total_size;
  uint8_t *bytes;
  uint8_t *payload;
  uint32_t i;

  if (colors == 0 || out == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  memset(out, 0, sizeof(*out));
  if (color_count == 0u || color_count > ASMER_PALETTE_ENTRIES || first_index >= ASMER_PALETTE_ENTRIES ||
      color_count > ASMER_PALETTE_ENTRIES - first_index) {
    tool_diag(diagnostic, diagnostic_capacity, "palette upload exceeds Base palette range");
    return ASMER_STATUS_LIMIT;
  }

  payload_size = 4u + color_count * 2u;
  total_size = 32u + payload_size;
  bytes = (uint8_t *)calloc(1u, (size_t)total_size);
  if (bytes == 0) {
    return ASMER_STATUS_OUT_OF_MEMORY;
  }
  payload = bytes + 32u;
  tool_set_le16(payload + 0u, (uint16_t)color_count);
  tool_set_le16(payload + 2u, (uint16_t)first_index);
  for (i = 0u; i < color_count; ++i) {
    tool_set_le16(payload + 4u + i * 2u, colors[i] & 0x7FFFu);
  }

  memcpy(bytes, "APAL", 4u);
  tool_set_le16(bytes + 4u, ASMER_VERSION_MAJOR);
  tool_set_le16(bytes + 6u, ASMER_VERSION_MINOR);
  tool_set_le32(bytes + 8u, 32u);
  tool_set_le32(bytes + 12u, payload_size);
  tool_set_le32(bytes + 16u, 0u);
  tool_set_le32(bytes + 20u, logical_id);
  tool_set_le32(bytes + 24u, asmer_crc32(payload, payload_size));
  tool_set_le32(bytes + 28u, 0u);

  out->bytes = bytes;
  out->size = total_size;
  return ASMER_STATUS_OK;
}
