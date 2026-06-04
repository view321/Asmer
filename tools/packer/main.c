#include "asmer_tools/toolchain.h"

#include <stdio.h>
#include <stdlib.h>

static uint8_t *read_file(const char *path, uint64_t *size) {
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
  bytes = (uint8_t *)malloc((size_t)end);
  if (bytes == 0 && end != 0) {
    fclose(file);
    return 0;
  }
  if (end != 0 && fread(bytes, 1u, (size_t)end, file) != (size_t)end) {
    free(bytes);
    fclose(file);
    return 0;
  }
  fclose(file);
  *size = (uint64_t)end;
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
  uint64_t code_size = 0u;
  uint8_t *code;
  asmer_byte_buffer cart;
  asmer_pack_options options;
  char diagnostic[512];
  asmer_status status;

  if (argc != 5) {
    fprintf(stderr, "usage: asmer-pack <code.bin> <output.asmcart> <cart-id> <title>\n");
    return 2;
  }

  code = read_file(argv[1], &code_size);
  if (code == 0 && code_size != 0u) {
    fprintf(stderr, "asmer-pack: failed to read %s\n", argv[1]);
    return 1;
  }

  options.cart_id = argv[3];
  options.title = argv[4];
  options.version = "0.1.0";
  options.display = "wide";
  options.entry_point = ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE;
  options.initial_stack = ASMER_DEFAULT_STACK_TOP;
  options.save_size = 0u;
  options.save_schema = 0u;

  diagnostic[0] = '\0';
  status = asmer_pack_minimal_cart(code, code_size, &options, &cart, diagnostic, sizeof(diagnostic));
  free(code);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "asmer-pack: %s\n", diagnostic[0] ? diagnostic : asmer_status_name(status));
    return 1;
  }

  if (!write_file(argv[2], cart.bytes, cart.size)) {
    fprintf(stderr, "asmer-pack: failed to write %s\n", argv[2]);
    asmer_byte_buffer_free(&cart);
    return 1;
  }

  asmer_byte_buffer_free(&cart);
  return 0;
}
