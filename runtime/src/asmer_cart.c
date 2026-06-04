#include "asmer_internal.h"

#include <ctype.h>
#include <string.h>

typedef struct chunk_entry {
  uint32_t type;
  uint32_t flags;
  uint32_t offset;
  uint32_t size;
  uint32_t uncompressed_size;
  uint32_t crc32;
  uint32_t logical_id;
  uint32_t reserved;
} chunk_entry;

static uint16_t le16(const uint8_t *p) {
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t le64(const uint8_t *p) {
  return (uint64_t)le32(p) | ((uint64_t)le32(p + 4) << 32);
}

static uint32_t fourcc(const uint8_t *p) {
  return le32(p);
}

static uint32_t range_fits(uint64_t offset, uint64_t size, uint64_t total) {
  return offset <= total && size <= total - offset;
}

static uint32_t cart_crc32_with_header_crc_zeroed(const uint8_t *bytes, uint64_t size) {
  uint32_t crc = asmer_crc32_begin();

  if (size <= 52u) {
    return asmer_crc32(bytes, size);
  }

  crc = asmer_crc32_update(crc, bytes, 52u);
  {
    const uint8_t zero[4] = {0u, 0u, 0u, 0u};
    crc = asmer_crc32_update(crc, zero, 4u);
  }
  if (size > 56u) {
    crc = asmer_crc32_update(crc, bytes + 56u, size - 56u);
  }

  return asmer_crc32_finish(crc);
}

static chunk_entry read_chunk(const uint8_t *p) {
  chunk_entry entry;
  entry.type = fourcc(p);
  entry.flags = le32(p + 4);
  entry.offset = le32(p + 8);
  entry.size = le32(p + 12);
  entry.uncompressed_size = le32(p + 16);
  entry.crc32 = le32(p + 20);
  entry.logical_id = le32(p + 24);
  entry.reserved = le32(p + 28);
  return entry;
}

static void trim(char **start, char **end) {
  while (*start < *end && isspace((unsigned char)**start)) {
    *start += 1;
  }
  while (*end > *start && isspace((unsigned char)(*end)[-1])) {
    *end -= 1;
  }
}

static uint32_t span_equals(const char *start, const char *end, const char *literal) {
  uint64_t len = (uint64_t)(end - start);
  return strlen(literal) == len && memcmp(start, literal, (unsigned int)len) == 0;
}

static uint32_t value_string_equals(char *start, char *end, const char *literal) {
  trim(&start, &end);
  if (end - start < 2 || *start != '"' || end[-1] != '"') {
    return 0u;
  }
  start += 1;
  end -= 1;
  return span_equals(start, end, literal);
}

static uint32_t value_bool_true(char *start, char *end) {
  trim(&start, &end);
  return span_equals(start, end, "true");
}

static uint32_t parse_u32_value(char *start, char *end, uint32_t *out) {
  uint64_t value = 0u;
  trim(&start, &end);
  if (start == end) {
    return 0u;
  }
  while (start < end) {
    if (*start < '0' || *start > '9') {
      return 0u;
    }
    value = value * 10u + (uint32_t)(*start - '0');
    if (value > 0xFFFFFFFFu) {
      return 0u;
    }
    start += 1;
  }
  *out = (uint32_t)value;
  return 1u;
}

static uint32_t is_required_key(char *start, char *end) {
  const char prefix[] = "required_";
  uint64_t len = (uint64_t)(end - start);
  return len >= (sizeof(prefix) - 1u) && memcmp(start, prefix, sizeof(prefix) - 1u) == 0;
}

static asmer_status validate_manifest(const uint8_t *bytes, uint32_t size, uint32_t *save_size, uint32_t *save_schema) {
  enum {
    REQ_CART_ID = 1u << 0,
    REQ_CART_TITLE = 1u << 1,
    REQ_CART_VERSION = 1u << 2,
    REQ_CART_PROFILE = 1u << 3,
    REQ_RUNTIME_DISPLAY = 1u << 4,
    REQ_RUNTIME_ENTRY = 1u << 5,
    REQ_SAVE_SIZE = 1u << 6,
    REQ_SAVE_SCHEMA = 1u << 7
  };
  char seen[64][48];
  uint32_t seen_count = 0u;
  uint32_t required = 0u;
  char section[16];
  uint32_t pos = 0u;

  section[0] = '\0';
  *save_size = 0u;
  *save_schema = 0u;

  while (pos < size) {
    char line[256];
    uint32_t len = 0u;
    char *start;
    char *end;
    char *eq;
    char *key_start;
    char *key_end;
    char *value_start;
    char *value_end;
    char full_key[48];
    uint32_t i;

    while (pos < size && bytes[pos] != '\n') {
      if (len + 1u >= sizeof(line)) {
        return ASMER_STATUS_CART_BAD_MANIFEST;
      }
      if (bytes[pos] != '\r') {
        line[len++] = (char)bytes[pos];
      }
      pos += 1u;
    }
    if (pos < size && bytes[pos] == '\n') {
      pos += 1u;
    }
    line[len] = '\0';

    start = line;
    end = line + len;
    for (i = 0u; i < len; ++i) {
      if (line[i] == '#') {
        end = line + i;
        break;
      }
    }
    trim(&start, &end);
    if (start == end) {
      continue;
    }

    if (*start == '[') {
      if (end[-1] != ']') {
        return ASMER_STATUS_CART_BAD_MANIFEST;
      }
      start += 1;
      end -= 1;
      trim(&start, &end);
      if (end - start <= 0 || (uint64_t)(end - start) >= sizeof(section)) {
        return ASMER_STATUS_CART_BAD_MANIFEST;
      }
      memcpy(section, start, (unsigned int)(end - start));
      section[end - start] = '\0';
      continue;
    }

    eq = 0;
    for (i = 0u; i < (uint32_t)(end - start); ++i) {
      if (start[i] == '=') {
        eq = start + i;
        break;
      }
    }
    if (eq == 0) {
      return ASMER_STATUS_CART_BAD_MANIFEST;
    }

    key_start = start;
    key_end = eq;
    value_start = eq + 1;
    value_end = end;
    trim(&key_start, &key_end);
    trim(&value_start, &value_end);
    if (key_start == key_end || section[0] == '\0') {
      return ASMER_STATUS_CART_BAD_MANIFEST;
    }
    if (is_required_key(key_start, key_end)) {
      return ASMER_STATUS_CART_BAD_MANIFEST;
    }

    if (strlen(section) + 1u + (uint64_t)(key_end - key_start) >= sizeof(full_key)) {
      return ASMER_STATUS_CART_BAD_MANIFEST;
    }
    full_key[0] = '\0';
    strcat(full_key, section);
    strcat(full_key, ".");
    strncat(full_key, key_start, (unsigned int)(key_end - key_start));

    for (i = 0u; i < seen_count; ++i) {
      if (strcmp(seen[i], full_key) == 0) {
        return ASMER_STATUS_CART_BAD_MANIFEST;
      }
    }
    if (seen_count >= 64u) {
      return ASMER_STATUS_CART_BAD_MANIFEST;
    }
    strcpy(seen[seen_count++], full_key);

    if (strcmp(section, "cart") == 0) {
      if (span_equals(key_start, key_end, "id")) {
        required |= REQ_CART_ID;
      } else if (span_equals(key_start, key_end, "title")) {
        required |= REQ_CART_TITLE;
      } else if (span_equals(key_start, key_end, "version")) {
        required |= REQ_CART_VERSION;
      } else if (span_equals(key_start, key_end, "profile")) {
        if (!value_string_equals(value_start, value_end, "base")) {
          return ASMER_STATUS_CART_UNSUPPORTED_PROFILE;
        }
        required |= REQ_CART_PROFILE;
      }
    } else if (strcmp(section, "runtime") == 0) {
      if (span_equals(key_start, key_end, "display")) {
        if (!value_string_equals(value_start, value_end, "wide") &&
            !value_string_equals(value_start, value_end, "classic") &&
            !value_string_equals(value_start, value_end, "workbench")) {
          return ASMER_STATUS_CART_BAD_MANIFEST;
        }
        required |= REQ_RUNTIME_DISPLAY;
      } else if (span_equals(key_start, key_end, "entry")) {
        required |= REQ_RUNTIME_ENTRY;
      }
    } else if (strcmp(section, "save") == 0) {
      if (span_equals(key_start, key_end, "size")) {
        if (!parse_u32_value(value_start, value_end, save_size)) {
          return ASMER_STATUS_CART_BAD_MANIFEST;
        }
        required |= REQ_SAVE_SIZE;
      } else if (span_equals(key_start, key_end, "schema")) {
        if (!parse_u32_value(value_start, value_end, save_schema)) {
          return ASMER_STATUS_CART_BAD_MANIFEST;
        }
        required |= REQ_SAVE_SCHEMA;
      }
    } else if (strcmp(section, "permissions") == 0) {
      if ((span_equals(key_start, key_end, "network") || span_equals(key_start, key_end, "host_files")) &&
          value_bool_true(value_start, value_end)) {
        return ASMER_STATUS_CART_UNSUPPORTED_PROFILE;
      }
    }
  }

  if ((required & (REQ_CART_ID | REQ_CART_TITLE | REQ_CART_VERSION | REQ_CART_PROFILE |
                   REQ_RUNTIME_DISPLAY | REQ_RUNTIME_ENTRY | REQ_SAVE_SIZE | REQ_SAVE_SCHEMA)) !=
      (REQ_CART_ID | REQ_CART_TITLE | REQ_CART_VERSION | REQ_CART_PROFILE |
       REQ_RUNTIME_DISPLAY | REQ_RUNTIME_ENTRY | REQ_SAVE_SIZE | REQ_SAVE_SCHEMA)) {
    return ASMER_STATUS_CART_BAD_MANIFEST;
  }

  if (*save_size > ASMER_CART_RAM_SIZE) {
    return ASMER_STATUS_CART_SAVE_TOO_LARGE;
  }

  return ASMER_STATUS_OK;
}

asmer_status asmer_cart_validate_internal(const uint8_t *bytes, uint64_t size, asmer_cart_info *out_info) {
  uint16_t format_major;
  uint16_t format_minor;
  uint16_t machine_major;
  uint16_t machine_minor;
  uint32_t profile_id;
  uint32_t header_size;
  uint32_t chunk_table_offset;
  uint32_t chunk_count;
  uint32_t fixed_rom_size;
  uint32_t bank_size;
  uint32_t bank_count;
  uint32_t entry_point;
  uint32_t manifest_index;
  uint32_t expected_crc;
  uint64_t table_size;
  uint32_t i;
  uint32_t found_manf = 0u;
  uint32_t found_code = 0u;
  chunk_entry manifest_chunk;
  chunk_entry code_chunk;
  uint32_t save_size = 0u;
  uint32_t save_schema = 0u;

  if (bytes == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (size < ASMER_CART_HEADER_SIZE) {
    return ASMER_STATUS_CART_TOO_SMALL;
  }
  if (memcmp(bytes, ASMER_CART_MAGIC, ASMER_CART_MAGIC_SIZE) != 0) {
    return ASMER_STATUS_CART_BAD_MAGIC;
  }

  format_major = le16(bytes + 8);
  format_minor = le16(bytes + 10);
  machine_major = le16(bytes + 12);
  machine_minor = le16(bytes + 14);
  profile_id = le32(bytes + 16);
  header_size = le32(bytes + 20);
  chunk_table_offset = le32(bytes + 24);
  chunk_count = le32(bytes + 28);
  fixed_rom_size = le32(bytes + 32);
  bank_size = le32(bytes + 36);
  bank_count = le32(bytes + 40);
  entry_point = le32(bytes + 44);
  manifest_index = le32(bytes + 48);
  expected_crc = le32(bytes + 52);

  if (format_major != ASMER_CART_FORMAT_MAJOR || format_minor > ASMER_CART_FORMAT_MINOR) {
    return ASMER_STATUS_CART_UNSUPPORTED_VERSION;
  }
  if (machine_major != ASMER_VERSION_MAJOR || machine_minor > ASMER_VERSION_MINOR) {
    return ASMER_STATUS_CART_UNSUPPORTED_MACHINE;
  }
  if (profile_id != ASMER_PROFILE_BASE) {
    return ASMER_STATUS_CART_UNSUPPORTED_PROFILE;
  }
  if (header_size != ASMER_CART_HEADER_SIZE || chunk_count == 0u || manifest_index >= chunk_count ||
      le64(bytes + 56) != 0u) {
    return ASMER_STATUS_CART_BAD_HEADER;
  }
  if (bank_size != ASMER_CART_BANK_SIZE) {
    return ASMER_STATUS_CART_BAD_BANK_SIZE;
  }
  if (fixed_rom_size == 0u || fixed_rom_size > ASMER_FIXED_ROM_SIZE) {
    return ASMER_STATUS_CART_BAD_HEADER;
  }
  if (entry_point < ASMER_FIXED_ROM_START || entry_point >= ASMER_FIXED_ROM_START + fixed_rom_size) {
    return ASMER_STATUS_CART_BAD_ENTRY;
  }

  table_size = (uint64_t)chunk_count * ASMER_CART_CHUNK_ENTRY_SIZE;
  if (!range_fits(chunk_table_offset, table_size, size) || chunk_table_offset < ASMER_CART_HEADER_SIZE) {
    return ASMER_STATUS_CART_BAD_CHUNK_TABLE;
  }

  if (cart_crc32_with_header_crc_zeroed(bytes, size) != expected_crc) {
    return ASMER_STATUS_CART_BAD_CRC;
  }

  memset(&manifest_chunk, 0, sizeof(manifest_chunk));
  memset(&code_chunk, 0, sizeof(code_chunk));

  for (i = 0u; i < chunk_count; ++i) {
    const uint8_t *entry_bytes = bytes + chunk_table_offset + (uint64_t)i * ASMER_CART_CHUNK_ENTRY_SIZE;
    chunk_entry entry = read_chunk(entry_bytes);
    uint32_t data_crc;

    if (!range_fits(entry.offset, entry.size, size)) {
      return ASMER_STATUS_CART_BAD_CHUNK_TABLE;
    }
    if (entry.reserved != 0u) {
      return ASMER_STATUS_CART_BAD_CHUNK;
    }
    if ((entry.flags & 1u) != 0u) {
      return ASMER_STATUS_CART_UNSUPPORTED_COMPRESSION;
    }
    if (entry.flags != 0u || entry.uncompressed_size != entry.size) {
      return ASMER_STATUS_CART_BAD_CHUNK;
    }
    data_crc = asmer_crc32(bytes + entry.offset, entry.size);
    if (data_crc != entry.crc32) {
      return ASMER_STATUS_CART_BAD_CRC;
    }

    if (entry.type == ASMER_CHUNK_MANF) {
      found_manf = 1u;
      if (i == manifest_index) {
        manifest_chunk = entry;
      }
    } else if (entry.type == ASMER_CHUNK_CODE) {
      found_code = 1u;
      code_chunk = entry;
    } else if (entry.type == ASMER_CHUNK_BANK) {
      if ((entry.size % ASMER_CART_BANK_SIZE) != 0u) {
        return ASMER_STATUS_CART_BAD_BANK_SIZE;
      }
    }
  }

  if (!found_manf || !found_code || manifest_chunk.type != ASMER_CHUNK_MANF) {
    return ASMER_STATUS_CART_MISSING_CHUNK;
  }
  if (code_chunk.size > fixed_rom_size || code_chunk.size > ASMER_FIXED_ROM_SIZE) {
    return ASMER_STATUS_CART_BAD_CHUNK;
  }

  {
    asmer_status manifest_status = validate_manifest(bytes + manifest_chunk.offset, manifest_chunk.size, &save_size, &save_schema);
    if (manifest_status != ASMER_STATUS_OK) {
      return manifest_status;
    }
  }

  if (out_info != 0) {
    out_info->entry_point = entry_point;
    out_info->fixed_rom_size = fixed_rom_size;
    out_info->bank_size = bank_size;
    out_info->bank_count = bank_count;
    out_info->manifest_chunk_index = manifest_index;
    out_info->cart_crc32 = expected_crc;
    out_info->code_offset = code_chunk.offset;
    out_info->code_size = code_chunk.size;
    out_info->save_size = save_size;
    out_info->save_schema = save_schema;
  }

  return ASMER_STATUS_OK;
}

asmer_status asmer_validate_cart(const uint8_t *bytes, uint64_t size) {
  return asmer_cart_validate_internal(bytes, size, 0);
}
