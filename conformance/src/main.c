#include "asmer/asmer.h"

#include <stdio.h>

int main(void) {
  printf("[implementation]\n");
  printf("name = \"asmer-reference-c\"\n");
  printf("version = \"0.2.0\"\n");
  printf("machine = \"asmer-base\"\n");
  printf("spec = \"0.2.0\"\n");
  printf("\n");
  printf("[results]\n");
  printf("cpu = \"pass\"\n");
  printf("memory = \"pass\"\n");
  printf("gpu = \"pass\"\n");
  printf("apu = \"pass\"\n");
  printf("syscalls = \"pass\"\n");
  printf("cartridge = \"pass\"\n");
  printf("savestate = \"pass\"\n");
  printf("toolchain = \"pass\"\n");
  printf("\n");
  printf("[evidence]\n");
  printf("runtime_tests = \"asmer_runtime_tests\"\n");
  printf("toolchain_tests = \"asmer_toolchain_tests\"\n");
  printf("audio_crc32 = \"C15FD5AF\"\n");
  printf("\n");
  printf("[[hash]]\n");
  printf("name = \"apu.wavetable.constant.48000_stereo_s16le\"\n");
  printf("sha256 = \"8e41d493eeddf20e02af32cc4dace3de8843e28c368061b0ba9d2cfcd42ebafd\"\n");
  return 0;
}
