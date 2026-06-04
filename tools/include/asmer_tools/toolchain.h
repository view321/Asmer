#ifndef ASMER_TOOLS_TOOLCHAIN_H
#define ASMER_TOOLS_TOOLCHAIN_H

#include <stdint.h>

#include "asmer/asmer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct asmer_byte_buffer {
  uint8_t *bytes;
  uint64_t size;
} asmer_byte_buffer;

typedef struct asmer_assemble_options {
  uint32_t base_address;
  uint32_t entry_address;
} asmer_assemble_options;

typedef struct asmer_pack_options {
  const char *cart_id;
  const char *title;
  const char *version;
  const char *display;
  uint32_t entry_point;
  uint32_t initial_stack;
  uint32_t save_size;
  uint32_t save_schema;
} asmer_pack_options;

asmer_status asmer_aasm_assemble_source(const char *source,
                                        const asmer_assemble_options *options,
                                        asmer_byte_buffer *out,
                                        char *diagnostic,
                                        uint64_t diagnostic_capacity);

asmer_status asmer_asc_compile_source(const char *source,
                                      const asmer_assemble_options *options,
                                      asmer_byte_buffer *out,
                                      char *diagnostic,
                                      uint64_t diagnostic_capacity);

asmer_status asmer_mira_compile_source(const char *source,
                                       const asmer_assemble_options *options,
                                       asmer_byte_buffer *out,
                                       char *diagnostic,
                                       uint64_t diagnostic_capacity);

asmer_status asmer_shade_compile_source(const char *source,
                                        asmer_byte_buffer *out,
                                        char *diagnostic,
                                        uint64_t diagnostic_capacity);

asmer_status asmer_pack_minimal_cart(const uint8_t *code,
                                     uint64_t code_size,
                                     const asmer_pack_options *options,
                                     asmer_byte_buffer *out,
                                     char *diagnostic,
                                     uint64_t diagnostic_capacity);

asmer_status asmer_pack_palette_asset(const uint16_t *colors,
                                      uint32_t color_count,
                                      uint32_t first_index,
                                      uint32_t logical_id,
                                      asmer_byte_buffer *out,
                                      char *diagnostic,
                                      uint64_t diagnostic_capacity);

void asmer_byte_buffer_free(asmer_byte_buffer *buffer);

#ifdef __cplusplus
}
#endif

#endif
