#include "asmer_internal.h"

uint32_t asmer_crc32_begin(void) {
  return 0xFFFFFFFFu;
}

uint32_t asmer_crc32_update(uint32_t crc, const uint8_t *bytes, uint64_t size) {
  uint64_t i;

  if (bytes == 0 && size != 0u) {
    return crc;
  }

  for (i = 0u; i < size; ++i) {
    uint32_t x = crc ^ (uint32_t)bytes[i];
    uint32_t bit;
    for (bit = 0u; bit < 8u; ++bit) {
      uint32_t mask = 0u - (x & 1u);
      x = (x >> 1) ^ (0xEDB88320u & mask);
    }
    crc = x;
  }

  return crc;
}

uint32_t asmer_crc32_finish(uint32_t crc) {
  return ~crc;
}

uint32_t asmer_crc32(const uint8_t *bytes, uint64_t size) {
  return asmer_crc32_finish(asmer_crc32_update(asmer_crc32_begin(), bytes, size));
}
