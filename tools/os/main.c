#include "asmer/asmer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *read_file(const char *path, uint64_t *size) {
  FILE *file = fopen(path, "rb");
  uint8_t *bytes;
  long end;
  if (file == 0) return 0;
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

static void print_help(void) {
  printf("asmer-os commands:\n");
  printf("  inspect <cart.asmcart>   validate cartridge metadata\n");
  printf("  run <cart.asmcart>       load, reset, and execute one frame\n");
  printf("  help                     show this help\n");
}

static int inspect_cart(const char *path) {
  uint64_t size = 0u;
  uint8_t *bytes = read_file(path, &size);
  asmer_status status;
  if (bytes == 0 && size != 0u) {
    fprintf(stderr, "asmer-os: failed to read %s\n", path);
    return 1;
  }
  status = asmer_validate_cart(bytes, size);
  free(bytes);
  if (status != ASMER_STATUS_OK) {
    fprintf(stderr, "invalid: %s\n", asmer_status_name(status));
    return 1;
  }
  printf("valid = true\n");
  printf("bytes = %llu\n", (unsigned long long)size);
  return 0;
}

static int run_cart(const char *path) {
  uint64_t size = 0u;
  uint8_t *bytes = read_file(path, &size);
  asmer_runtime *runtime;
  asmer_status status;
  asmer_cpu_state cpu;
  if (bytes == 0 && size != 0u) {
    fprintf(stderr, "asmer-os: failed to read %s\n", path);
    return 1;
  }
  runtime = asmer_runtime_create(0, 0);
  if (runtime == 0) {
    free(bytes);
    fprintf(stderr, "asmer-os: runtime allocation failed\n");
    return 1;
  }
  status = asmer_runtime_load_cart(runtime, bytes, size);
  free(bytes);
  if (status != ASMER_STATUS_OK) {
    asmer_runtime_destroy(runtime);
    fprintf(stderr, "load = \"%s\"\n", asmer_status_name(status));
    return 1;
  }
  status = asmer_runtime_step_frame(runtime);
  asmer_runtime_get_cpu_state(runtime, &cpu);
  printf("step = \"%s\"\n", asmer_status_name(status));
  printf("pc = %u\n", cpu.pc);
  printf("cycles = %llu\n", (unsigned long long)cpu.cycles);
  printf("halted = %u\n", cpu.halted);
  printf("fault = %u\n", cpu.fault);
  asmer_runtime_destroy(runtime);
  return status == ASMER_STATUS_OK ? 0 : 1;
}

int main(int argc, char **argv) {
  if (argc < 2 || strcmp(argv[1], "help") == 0) {
    print_help();
    return argc < 2 ? 2 : 0;
  }
  if (strcmp(argv[1], "inspect") == 0 && argc == 3) {
    return inspect_cart(argv[2]);
  }
  if (strcmp(argv[1], "run") == 0 && argc == 3) {
    return run_cart(argv[2]);
  }
  print_help();
  return 2;
}
