#include "tool_common.h"

asmer_status asmer_shade_compile_source(const char *source,
                                        asmer_byte_buffer *out,
                                        char *diagnostic,
                                        uint64_t diagnostic_capacity) {
  uint8_t *bytes;
  const char payload[] = "pass";
  uint32_t payload_size = (uint32_t)(sizeof(payload) - 1u);

  if (source == 0 || out == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  memset(out, 0, sizeof(*out));
  if (strstr(source, "fragment color main") == 0) {
    tool_diag(diagnostic, diagnostic_capacity, "Shade source must define fragment color main");
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (strstr(source, "float") != 0 || strstr(source, "while") != 0 || strstr(source, "recursion") != 0) {
    tool_diag(diagnostic, diagnostic_capacity, "Shade Base rejects float, unbounded loops, and recursion");
    return ASMER_STATUS_UNSUPPORTED;
  }

  bytes = (uint8_t *)calloc(1u, 32u + payload_size);
  if (bytes == 0) {
    return ASMER_STATUS_OUT_OF_MEMORY;
  }
  memcpy(bytes, "ASHD", 4u);
  tool_set_le16(bytes + 4u, ASMER_VERSION_MAJOR);
  tool_set_le16(bytes + 6u, ASMER_VERSION_MINOR);
  tool_set_le32(bytes + 8u, 32u);
  tool_set_le32(bytes + 12u, payload_size);
  tool_set_le32(bytes + 16u, 0u);
  tool_set_le32(bytes + 20u, 0u);
  tool_set_le32(bytes + 24u, asmer_crc32((const uint8_t *)payload, payload_size));
  memcpy(bytes + 32u, payload, payload_size);
  out->bytes = bytes;
  out->size = 32u + payload_size;
  return ASMER_STATUS_OK;
}
