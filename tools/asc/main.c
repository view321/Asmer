#include "asmer_tools/toolchain.h"

#include <stdio.h>
#include <stdlib.h>

static uint8_t *read_file(const char *path) {
  FILE *file = fopen(path, "rb");
  uint8_t *bytes;
  long end;
  if (file == 0) {
    return 0;
  }
  fseek(file, 0, SEEK_END);
  end = ftell(file);
  fseek(file, 0, SEEK_SET);
  if (end < 0) {
    fclose(file);
    return 0;
  }
  bytes = (uint8_t *)malloc((size_t)end + 1u);
  if (bytes == 0) {
    fclose(file);
    return 0;
  }
  if (fread(bytes, 1u, (size_t)end, file) != (size_t)end) {
    free(bytes);
    fclose(file);
    return 0;
  }
  fclose(file);
  bytes[end] = 0u;
  return bytes;
}

static int write_file(const char *path, const uint8_t *bytes, uint64_t size) {
  FILE *file = fopen(path, "wb");
  if (file == 0) {
    return 0;
  }
  if (fwrite(bytes, 1u, (size_t)size, file) != (size_t)size) {
    fclose(file);
    return 0;
  }
  fclose(file);
  return 1;
}

int main(int argc, char **argv) {
  uint8_t *source;
  asmer_byte_buffer output;
  asmer_assemble_options options;
  char diagnostic[512];
  asmer_status status;

  if (argc != 3) {
    fprintf(stderr, "usage: asmer-asc <input.asc> <output.bin>\n");
    return 2;
  }

  source = read_file(argv[1]);
  if (source == 0) {
    fprintf(stderr, "asmer-asc: failed to read %s\n", argv[1]);
    return 1;
  }

  options.base_address = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  options.entry_address = options.base_address;
  diagnostic[0] = '\0';
  status = asmer_asc_compile_source((const char *)source, &options, &output, diagnostic, sizeof(diagnostic));
  free(source);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "asmer-asc: %s\n", diagnostic[0] ? diagnostic : asmer_status_name(status));
    return 1;
  }

  if (!write_file(argv[2], output.bytes, output.size)) {
    fprintf(stderr, "asmer-asc: failed to write %s\n", argv[2]);
    asmer_byte_buffer_free(&output);
    return 1;
  }

  asmer_byte_buffer_free(&output);
  return 0;
}
