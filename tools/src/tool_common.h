#ifndef ASMER_TOOL_COMMON_H
#define ASMER_TOOL_COMMON_H

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asmer_tools/toolchain.h"

static inline void tool_diag(char *diagnostic, uint64_t diagnostic_capacity, const char *fmt, ...) {
  va_list args;
  if (diagnostic == 0 || diagnostic_capacity == 0u) {
    return;
  }
  va_start(args, fmt);
  vsnprintf(diagnostic, (size_t)diagnostic_capacity, fmt, args);
  va_end(args);
}

static inline uint8_t *tool_alloc(uint64_t size) {
  if (size == 0u) {
    size = 1u;
  }
  if (size > (uint64_t)(size_t)-1) {
    return 0;
  }
  return (uint8_t *)malloc((size_t)size);
}

static inline void tool_set_le16(uint8_t *p, uint16_t value) {
  p[0] = (uint8_t)(value & 255u);
  p[1] = (uint8_t)((value >> 8) & 255u);
}

static inline void tool_set_le32(uint8_t *p, uint32_t value) {
  p[0] = (uint8_t)(value & 255u);
  p[1] = (uint8_t)((value >> 8) & 255u);
  p[2] = (uint8_t)((value >> 16) & 255u);
  p[3] = (uint8_t)((value >> 24) & 255u);
}

static inline void tool_set_le64(uint8_t *p, uint64_t value) {
  tool_set_le32(p, (uint32_t)(value & 0xFFFFFFFFu));
  tool_set_le32(p + 4, (uint32_t)(value >> 32));
}

static inline uint32_t tool_fourcc(const char text[4]) {
  return (uint32_t)(uint8_t)text[0] |
         ((uint32_t)(uint8_t)text[1] << 8) |
         ((uint32_t)(uint8_t)text[2] << 16) |
         ((uint32_t)(uint8_t)text[3] << 24);
}

static inline uint32_t tool_cart_crc_zeroed(const uint8_t *bytes, uint64_t size) {
  uint8_t *copy = tool_alloc(size);
  uint32_t crc;
  if (copy == 0) {
    return 0u;
  }
  memcpy(copy, bytes, (size_t)size);
  if (size >= 56u) {
    memset(copy + 52u, 0, 4u);
  }
  crc = asmer_crc32(copy, size);
  free(copy);
  return crc;
}

#endif
