#include "asmer_internal.h"

#include <stdlib.h>
#include <string.h>

typedef struct state_chunk_entry {
  uint32_t type;
  uint32_t flags;
  uint32_t offset;
  uint32_t size;
  uint32_t uncompressed_size;
  uint32_t crc32;
  uint32_t logical_id;
  uint32_t reserved;
} state_chunk_entry;

typedef struct time_state {
  uint64_t frame_index;
  uint64_t cycles;
  uint64_t cycles_this_frame;
  uint32_t waiting;
  uint32_t exit_requested;
  int32_t exit_code;
  uint32_t reserved;
} time_state;

typedef struct gpu_state_header {
  uint32_t mode;
  uint32_t width;
  uint32_t height;
  uint32_t pixel_count;
} gpu_state_header;

static uint32_t display_width(uint32_t mode) {
  if (mode == ASMER_DISPLAY_CLASSIC) {
    return ASMER_DISPLAY_CLASSIC_WIDTH;
  }
  if (mode == ASMER_DISPLAY_WORKBENCH) {
    return ASMER_DISPLAY_WORKBENCH_WIDTH;
  }
  return ASMER_DISPLAY_WIDE_WIDTH;
}

static uint32_t display_height(uint32_t mode) {
  if (mode == ASMER_DISPLAY_CLASSIC) {
    return ASMER_DISPLAY_CLASSIC_HEIGHT;
  }
  if (mode == ASMER_DISPLAY_WORKBENCH) {
    return ASMER_DISPLAY_WORKBENCH_HEIGHT;
  }
  return ASMER_DISPLAY_WIDE_HEIGHT;
}

static uint32_t rgb555_to_rgb888(uint16_t rgb555) {
  uint32_t r5 = (uint32_t)((rgb555 >> 10) & 31u);
  uint32_t g5 = (uint32_t)((rgb555 >> 5) & 31u);
  uint32_t b5 = (uint32_t)(rgb555 & 31u);
  uint32_t r8 = (r5 << 3) | (r5 >> 2);
  uint32_t g8 = (g5 << 3) | (g5 >> 2);
  uint32_t b8 = (b5 << 3) | (b5 >> 2);
  return (r8 << 16) | (g8 << 8) | b8;
}

static uint16_t palette_read(const asmer_runtime *runtime, uint32_t index) {
  const uint8_t *palette = runtime->memory + ASMER_VRAM_START;
  uint32_t offset = index * 2u;
  return (uint16_t)((uint16_t)palette[offset] | ((uint16_t)palette[offset + 1u] << 8));
}

static void set_le32(uint8_t *p, uint32_t value) {
  p[0] = (uint8_t)(value & 255u);
  p[1] = (uint8_t)((value >> 8) & 255u);
  p[2] = (uint8_t)((value >> 16) & 255u);
  p[3] = (uint8_t)((value >> 24) & 255u);
}

static void set_le64(uint8_t *p, uint64_t value) {
  set_le32(p, (uint32_t)(value & 0xFFFFFFFFu));
  set_le32(p + 4, (uint32_t)(value >> 32));
}

static uint32_t get_le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t address_is_rom(uint32_t address) {
  return (address >= ASMER_SYSTEM_ROM_START && address <= ASMER_SYSTEM_ROM_END) ||
         (address >= ASMER_FIXED_ROM_START && address <= ASMER_BANKED_ROM_END);
}

static uint32_t address_is_mmio(uint32_t address) {
  return address >= ASMER_MMIO_START && address <= ASMER_MMIO_END;
}

static asmer_status check_high_address(asmer_runtime *runtime, uint32_t address) {
  if (runtime != 0 && runtime->config.development_mode != 0u && (address & ~ASMER_ADDRESS_MASK) != 0u) {
    asmer_runtime_set_fault(runtime, ASMER_FAULT_HIGH_ADDRESS);
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  return ASMER_STATUS_OK;
}

static uint32_t mmio_read32(const asmer_runtime *runtime, uint32_t address) {
  switch (address) {
    case 0x0D0000u:
      return ASMER_MACHINE_VERSION_PACKED;
    case 0x0D0004u:
      return ASMER_PROFILE_BASE;
    case 0x0D0008u:
      return (uint32_t)runtime->frame_index;
    case 0x0D000Cu:
      return (uint32_t)runtime->cpu.cycles;
    case 0x0D0010u:
      return (runtime->cpu.halted ? 1u : 0u) | (runtime->waiting ? 2u : 0u) | (runtime->exit_requested ? 4u : 0u);
    case 0x0D0014u:
      return runtime->cpu.fault;
    case 0x0D1008u:
      return runtime->video_mode;
    case 0x0D102Cu:
      return (uint32_t)runtime->frame_index;
    case 0x0D1024u:
      return get_le32(runtime->memory + address);
    case 0x0D3000u:
      return runtime->input.actions_down;
    case 0x0D3004u:
      return runtime->input.actions_pressed;
    case 0x0D3008u:
      return runtime->input.actions_released;
    default:
      return get_le32(runtime->memory + address);
  }
}

static asmer_status mmio_write32(asmer_runtime *runtime, uint32_t address, uint32_t value) {
  if (address == 0x0D0018u && value == 0xA55E0001u) {
    runtime->soft_reset_requested = 1u;
    return ASMER_STATUS_OK;
  }
  if (address == 0x0D1008u) {
    asmer_runtime_set_video_mode(runtime, value);
    return ASMER_STATUS_OK;
  }
  if (address == 0x0D100Cu) {
    set_le32(runtime->memory + address, value & 255u);
    return ASMER_STATUS_OK;
  }
  if (address == 0x0D1020u && value == 1u) {
    uint32_t cmd_addr = get_le32(runtime->memory + 0x0D1018u);
    uint32_t cmd_size = get_le32(runtime->memory + 0x0D101Cu);
    return asmer_runtime_submit_gpu_commands(runtime, cmd_addr, cmd_size);
  }
  if (address == 0x0D2000u && (value & 2u) != 0u) {
    uint32_t i;
    for (i = 0u; i < ASMER_APU_VOICES; ++i) {
      runtime->apu_lfsr[i] = 0x4000u | (i + 1u);
    }
  }
  set_le32(runtime->memory + address, value);
  return ASMER_STATUS_OK;
}

void asmer_runtime_set_fault(asmer_runtime *runtime, uint32_t fault) {
  runtime->cpu.fault = fault;
  runtime->cpu.flags = (runtime->cpu.flags | ASMER_FLAG_F) & ASMER_FLAG_MASK;
}

uint32_t asmer_runtime_can_execute(uint32_t address) {
  address &= ASMER_ADDRESS_MASK;
  return (address <= ASMER_WORK_RAM_END) ||
         (address >= ASMER_SYSTEM_ROM_START && address <= ASMER_SYSTEM_ROM_END) ||
         (address >= ASMER_FIXED_ROM_START && address <= ASMER_BANKED_ROM_END);
}

asmer_status asmer_runtime_read8(asmer_runtime *runtime, uint32_t address, uint8_t *value) {
  if (runtime == 0 || value == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (check_high_address(runtime, address) != ASMER_STATUS_OK) {
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  address &= ASMER_ADDRESS_MASK;
  *value = runtime->memory[address];
  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_read16(asmer_runtime *runtime, uint32_t address, uint16_t *value) {
  uint8_t lo;
  uint8_t hi;
  if ((address & 1u) != 0u) {
    asmer_runtime_set_fault(runtime, ASMER_FAULT_MISALIGNED_MEMORY);
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  if (asmer_runtime_read8(runtime, address, &lo) != ASMER_STATUS_OK ||
      asmer_runtime_read8(runtime, address + 1u, &hi) != ASMER_STATUS_OK) {
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  *value = (uint16_t)((uint16_t)lo | ((uint16_t)hi << 8));
  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_read32(asmer_runtime *runtime, uint32_t address, uint32_t *value) {
  if (runtime == 0 || value == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (check_high_address(runtime, address) != ASMER_STATUS_OK) {
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  if ((address & 3u) != 0u) {
    asmer_runtime_set_fault(runtime, ASMER_FAULT_MISALIGNED_MEMORY);
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  address &= ASMER_ADDRESS_MASK;
  if (address_is_mmio(address)) {
    *value = mmio_read32(runtime, address);
  } else {
    *value = get_le32(runtime->memory + address);
  }
  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_write8(asmer_runtime *runtime, uint32_t address, uint8_t value) {
  if (runtime == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (check_high_address(runtime, address) != ASMER_STATUS_OK) {
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  address &= ASMER_ADDRESS_MASK;
  if (address_is_rom(address)) {
    asmer_runtime_set_fault(runtime, ASMER_FAULT_ROM_WRITE);
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  runtime->memory[address] = value;
  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_write16(asmer_runtime *runtime, uint32_t address, uint16_t value) {
  if ((address & 1u) != 0u) {
    asmer_runtime_set_fault(runtime, ASMER_FAULT_MISALIGNED_MEMORY);
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  if (asmer_runtime_write8(runtime, address, (uint8_t)(value & 255u)) != ASMER_STATUS_OK ||
      asmer_runtime_write8(runtime, address + 1u, (uint8_t)((value >> 8) & 255u)) != ASMER_STATUS_OK) {
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_write32(asmer_runtime *runtime, uint32_t address, uint32_t value) {
  if (runtime == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (check_high_address(runtime, address) != ASMER_STATUS_OK) {
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  if ((address & 3u) != 0u) {
    asmer_runtime_set_fault(runtime, ASMER_FAULT_MISALIGNED_MEMORY);
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  address &= ASMER_ADDRESS_MASK;
  if (address_is_rom(address)) {
    asmer_runtime_set_fault(runtime, ASMER_FAULT_ROM_WRITE);
    return ASMER_STATUS_RUNTIME_FAULT;
  }
  if (address_is_mmio(address)) {
    return mmio_write32(runtime, address, value);
  }
  set_le32(runtime->memory + address, value);
  return ASMER_STATUS_OK;
}

void asmer_runtime_copy_to_memory(asmer_runtime *runtime, uint32_t address, const uint8_t *bytes, uint32_t size) {
  if (runtime == 0 || bytes == 0 || size == 0u) {
    return;
  }
  memcpy(runtime->memory + (address & ASMER_ADDRESS_MASK), bytes, size);
}

void asmer_runtime_set_video_mode(asmer_runtime *runtime, uint32_t mode) {
  if (mode > ASMER_DISPLAY_WORKBENCH) {
    mode = ASMER_DISPLAY_WIDE;
  }
  runtime->video_mode = mode;
  runtime->video_width = display_width(mode);
  runtime->video_height = display_height(mode);
}

void asmer_runtime_clear_video(asmer_runtime *runtime, uint8_t palette_index) {
  uint32_t y;
  for (y = 0u; y < runtime->video_height; ++y) {
    memset(runtime->video_indexed + (uint64_t)y * runtime->video_width, palette_index, runtime->video_width);
  }
}

void asmer_runtime_expand_video(asmer_runtime *runtime) {
  uint32_t x;
  uint32_t y;
  for (y = 0u; y < runtime->video_height; ++y) {
    for (x = 0u; x < runtime->video_width; ++x) {
      uint8_t index = runtime->video_indexed[(uint64_t)y * runtime->video_width + x];
      uint32_t rgb = rgb555_to_rgb888(palette_read(runtime, index));
      set_le32(runtime->video_rgb + ((uint64_t)y * runtime->video_width + x) * 4u, rgb);
    }
  }
}

static void set_gpu_error(asmer_runtime *runtime, uint32_t code) {
  set_le32(runtime->memory + 0x0D1024u, code);
}

static void put_pixel(asmer_runtime *runtime, int32_t x, int32_t y, uint8_t palette_index) {
  if (x < 0 || y < 0 || x >= (int32_t)runtime->video_width || y >= (int32_t)runtime->video_height) {
    return;
  }
  runtime->video_indexed[(uint64_t)(uint32_t)y * runtime->video_width + (uint32_t)x] = palette_index;
}

static void fill_rect(asmer_runtime *runtime, int32_t x, int32_t y, uint32_t w, uint32_t h, uint8_t palette_index) {
  uint32_t iy;
  uint32_t ix;
  for (iy = 0u; iy < h; ++iy) {
    for (ix = 0u; ix < w; ++ix) {
      put_pixel(runtime, x + (int32_t)ix, y + (int32_t)iy, palette_index);
    }
  }
}

static void draw_line(asmer_runtime *runtime, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t palette_index) {
  int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1;
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t err = dx + dy;
  while (1) {
    int32_t e2;
    put_pixel(runtime, x0, y0, palette_index);
    if (x0 == x1 && y0 == y1) {
      break;
    }
    e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

static uint8_t pattern_pixel(const uint8_t *pattern, uint32_t tile_size, uint32_t bpp, uint32_t x, uint32_t y, uint32_t palette_bank);
static uint32_t bytes_per_tile(uint32_t tile_size, uint32_t bpp);

static void draw_8bpp_tile(asmer_runtime *runtime, uint32_t tile_addr, uint32_t tile_index, uint32_t size,
                           int32_t dst_x, int32_t dst_y, uint32_t flags, int32_t transparent) {
  uint32_t tile_bytes = bytes_per_tile(size, 8u);
  uint32_t pattern_offset = tile_addr + tile_index * tile_bytes;
  uint32_t y;
  if (pattern_offset > ASMER_VRAM_SIZE || tile_bytes > ASMER_VRAM_SIZE - pattern_offset) {
    return;
  }
  for (y = 0u; y < size; ++y) {
    uint32_t x;
    for (x = 0u; x < size; ++x) {
      uint32_t px = (flags & 2u) != 0u ? size - 1u - x : x;
      uint32_t py = (flags & 4u) != 0u ? size - 1u - y : y;
      uint8_t pixel = pattern_pixel(runtime->memory + ASMER_VRAM_START + pattern_offset, size, 8u, px, py, 0u);
      if ((flags & 16u) != 0u && transparent >= 0 && pixel == (uint8_t)transparent) {
        continue;
      }
      put_pixel(runtime, dst_x + (int32_t)x, dst_y + (int32_t)y, pixel);
    }
  }
}

static uint8_t pattern_pixel(const uint8_t *pattern, uint32_t tile_size, uint32_t bpp, uint32_t x, uint32_t y, uint32_t palette_bank) {
  uint32_t pixel_index = y * tile_size + x;
  if (bpp == 8u) {
    return pattern[pixel_index];
  }
  if (bpp == 4u) {
    uint8_t packed = pattern[pixel_index / 2u];
    uint8_t value = (pixel_index & 1u) == 0u ? (uint8_t)(packed >> 4) : (uint8_t)(packed & 15u);
    return (uint8_t)(palette_bank * 16u + value);
  }
  if (bpp == 2u) {
    uint8_t packed = pattern[pixel_index / 4u];
    uint32_t shift = 6u - (pixel_index & 3u) * 2u;
    return (uint8_t)((packed >> shift) & 3u);
  }
  {
    uint8_t packed = pattern[pixel_index / 8u];
    uint32_t shift = 7u - (pixel_index & 7u);
    return (uint8_t)((packed >> shift) & 1u);
  }
}

static uint32_t bytes_per_tile(uint32_t tile_size, uint32_t bpp) {
  return (tile_size * tile_size * bpp + 7u) / 8u;
}

static void render_tile_layer(asmer_runtime *runtime, uint32_t layer) {
  uint32_t base = 0x0D1100u + layer * 32u;
  uint32_t ctrl = get_le32(runtime->memory + base + 0x00u);
  uint32_t map_addr = get_le32(runtime->memory + base + 0x04u);
  uint32_t map_size = get_le32(runtime->memory + base + 0x08u);
  uint32_t tile_addr = get_le32(runtime->memory + base + 0x0Cu);
  int32_t scroll_x = (int32_t)get_le32(runtime->memory + base + 0x10u) / 65536;
  int32_t scroll_y = (int32_t)get_le32(runtime->memory + base + 0x14u) / 65536;
  int32_t transparent = (int32_t)get_le32(runtime->memory + base + 0x18u);
  uint32_t bpp = 1u << ((ctrl >> 1) & 3u);
  uint32_t tile_size = (ctrl & (1u << 3)) != 0u ? 16u : 8u;
  uint32_t wrap = (ctrl & (1u << 4)) != 0u;
  uint32_t map_w = map_size & 0xFFFFu;
  uint32_t map_h = (map_size >> 16) & 0xFFFFu;
  uint32_t tile_bytes = bytes_per_tile(tile_size, bpp);
  uint32_t y;

  if ((ctrl & 1u) == 0u || map_w == 0u || map_h == 0u ||
      map_addr > ASMER_VRAM_SIZE || tile_addr > ASMER_VRAM_SIZE ||
      map_w > ASMER_VRAM_SIZE / 4u || map_h > ASMER_VRAM_SIZE / 4u ||
      map_w * map_h * 4u > ASMER_VRAM_SIZE - map_addr) {
    return;
  }

  for (y = 0u; y < runtime->video_height; ++y) {
    uint32_t x;
    for (x = 0u; x < runtime->video_width; ++x) {
      int32_t sx = (int32_t)x + scroll_x;
      int32_t sy = (int32_t)y + scroll_y;
      uint32_t tile_x;
      uint32_t tile_y;
      uint32_t local_x;
      uint32_t local_y;
      uint32_t entry;
      uint32_t tile_index;
      uint32_t palette_bank;
      uint32_t px;
      uint32_t py;
      uint32_t pattern_offset;
      uint8_t pixel;

      if (sx < 0 || sy < 0) {
        if (!wrap) {
          continue;
        }
        while (sx < 0) {
          sx += (int32_t)(map_w * tile_size);
        }
        while (sy < 0) {
          sy += (int32_t)(map_h * tile_size);
        }
      }
      if (wrap) {
        sx %= (int32_t)(map_w * tile_size);
        sy %= (int32_t)(map_h * tile_size);
      } else if (sx >= (int32_t)(map_w * tile_size) || sy >= (int32_t)(map_h * tile_size)) {
        continue;
      }

      tile_x = (uint32_t)sx / tile_size;
      tile_y = (uint32_t)sy / tile_size;
      local_x = (uint32_t)sx % tile_size;
      local_y = (uint32_t)sy % tile_size;
      entry = get_le32(runtime->memory + ASMER_VRAM_START + map_addr + (tile_y * map_w + tile_x) * 4u);
      tile_index = entry & 0xFFFFu;
      palette_bank = (entry >> 16) & 15u;
      px = (entry & (1u << 20)) != 0u ? tile_size - 1u - local_x : local_x;
      py = (entry & (1u << 21)) != 0u ? tile_size - 1u - local_y : local_y;
      pattern_offset = tile_addr + tile_index * tile_bytes;
      if (pattern_offset > ASMER_VRAM_SIZE || tile_bytes > ASMER_VRAM_SIZE - pattern_offset) {
        continue;
      }
      pixel = pattern_pixel(runtime->memory + ASMER_VRAM_START + pattern_offset, tile_size, bpp, px, py, palette_bank);
      if (transparent >= 0 && pixel == (uint8_t)transparent) {
        continue;
      }
      put_pixel(runtime, (int32_t)x, (int32_t)y, pixel);
    }
  }
}

static void render_sprites(asmer_runtime *runtime) {
  uint32_t spr_addr = get_le32(runtime->memory + 0x0D1300u);
  uint32_t spr_count = get_le32(runtime->memory + 0x0D1304u);
  uint32_t tile_addr = get_le32(runtime->memory + 0x0D1308u);
  int32_t transparent = (int32_t)get_le32(runtime->memory + 0x0D130Cu);
  uint32_t i;

  if (spr_count > 256u) {
    spr_count = 256u;
  }
  if (spr_addr == 0u) {
    spr_addr = 0x1000u;
  }
  if (spr_addr > ASMER_VRAM_SIZE || spr_count * 16u > ASMER_VRAM_SIZE - spr_addr) {
    return;
  }

  for (i = 0u; i < spr_count; ++i) {
    uint8_t *record = runtime->memory + ASMER_VRAM_START + spr_addr + i * 16u;
    int32_t sx = (int16_t)((uint16_t)record[0] | ((uint16_t)record[1] << 8));
    int32_t sy = (int16_t)((uint16_t)record[2] | ((uint16_t)record[3] << 8));
    uint32_t tile_index = (uint16_t)((uint16_t)record[4] | ((uint16_t)record[5] << 8));
    uint32_t size_code = record[6] & 3u;
    uint32_t flags = (uint16_t)((uint16_t)record[8] | ((uint16_t)record[9] << 8));
    uint32_t size = 8u << size_code;
    if ((flags & 1u) == 0u) {
      continue;
    }
    draw_8bpp_tile(runtime, tile_addr, tile_index, size, sx, sy, flags, transparent);
  }
}

static void asmer_runtime_render_g1(asmer_runtime *runtime) {
  uint32_t layer;
  for (layer = 0u; layer < 4u; ++layer) {
    render_tile_layer(runtime, layer);
  }
  render_sprites(runtime);
}

static uint32_t unpack_low16_signed(uint32_t packed) {
  uint32_t value = packed & 0xFFFFu;
  return (value & 0x8000u) ? (value | 0xFFFF0000u) : value;
}

static uint32_t unpack_high16_signed(uint32_t packed) {
  uint32_t value = (packed >> 16) & 0xFFFFu;
  return (value & 0x8000u) ? (value | 0xFFFF0000u) : value;
}

asmer_status asmer_runtime_submit_gpu_commands(asmer_runtime *runtime, uint32_t address, uint32_t byte_count) {
  uint32_t offset = 0u;
  if (runtime == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if ((address & 3u) != 0u || (byte_count & 3u) != 0u) {
    set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_UNALIGNED_ADDRESS);
    return ASMER_STATUS_OK;
  }
  if (byte_count > ASMER_GPU_CMD_MAX_BYTES) {
    set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_BUFFER_OVERFLOW);
    return ASMER_STATUS_OK;
  }
  set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_NONE);

  while (offset < byte_count) {
    uint32_t header;
    uint32_t opcode;
    uint32_t word_count;
    uint32_t args[8];
    uint32_t i;
    asmer_status status = asmer_runtime_read32(runtime, address + offset, &header);
    if (status != ASMER_STATUS_OK) {
      set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_BAD_VRAM_ADDRESS);
      return ASMER_STATUS_OK;
    }
    opcode = header & 255u;
    word_count = (header >> 8) & 255u;
    if (word_count == 0u || offset + word_count * 4u > byte_count || word_count > 8u) {
      set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
      return ASMER_STATUS_OK;
    }
    for (i = 1u; i < word_count; ++i) {
      status = asmer_runtime_read32(runtime, address + offset + i * 4u, &args[i - 1u]);
      if (status != ASMER_STATUS_OK) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_BAD_VRAM_ADDRESS);
        return ASMER_STATUS_OK;
      }
    }

    if (opcode == 0x00u) {
      return ASMER_STATUS_OK;
    } else if (opcode == 0x01u) {
      if (word_count != 2u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      asmer_runtime_clear_video(runtime, (uint8_t)(args[0] & 255u));
    } else if (opcode == 0x02u) {
      if (word_count != 4u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      fill_rect(runtime,
                (int32_t)unpack_low16_signed(args[0]),
                (int32_t)unpack_high16_signed(args[0]),
                args[1] & 0xFFFFu,
                (args[1] >> 16) & 0xFFFFu,
                (uint8_t)(args[2] & 255u));
    } else if (opcode == 0x03u) {
      uint32_t src_addr;
      uint32_t src_wh;
      uint32_t dst_xy;
      uint32_t copy_wh;
      uint32_t src_w;
      uint32_t copy_w;
      uint32_t copy_h;
      uint32_t y;
      if (word_count != 6u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      src_addr = args[0];
      src_wh = args[2];
      dst_xy = args[3];
      copy_wh = args[4];
      src_w = src_wh & 0xFFFFu;
      copy_w = copy_wh & 0xFFFFu;
      copy_h = (copy_wh >> 16) & 0xFFFFu;
      if (src_w == 0u || src_addr > ASMER_VRAM_SIZE) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_BAD_VRAM_ADDRESS);
        return ASMER_STATUS_OK;
      }
      for (y = 0u; y < copy_h; ++y) {
        uint32_t x;
        for (x = 0u; x < copy_w; ++x) {
          uint32_t src = src_addr + y * src_w + x;
          if (src >= ASMER_VRAM_SIZE) {
            set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_BAD_VRAM_ADDRESS);
            return ASMER_STATUS_OK;
          }
          put_pixel(runtime,
                    (int32_t)unpack_low16_signed(dst_xy) + (int32_t)x,
                    (int32_t)unpack_high16_signed(dst_xy) + (int32_t)y,
                    runtime->memory[ASMER_VRAM_START + src]);
        }
      }
    } else if (opcode == 0x04u) {
      uint32_t src;
      uint32_t dst;
      uint32_t count;
      if (word_count != 4u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      src = args[0];
      dst = args[1];
      count = args[2];
      if (dst > ASMER_VRAM_SIZE || count > ASMER_VRAM_SIZE - dst) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_BAD_VRAM_ADDRESS);
        return ASMER_STATUS_OK;
      }
      for (i = 0u; i < count; ++i) {
        uint8_t value;
        if (asmer_runtime_read8(runtime, src + i, &value) != ASMER_STATUS_OK) {
          set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_BAD_VRAM_ADDRESS);
          return ASMER_STATUS_OK;
        }
        runtime->memory[ASMER_VRAM_START + dst + i] = value;
      }
    } else if (opcode == 0x05u) {
      uint32_t first;
      uint32_t count;
      uint32_t src;
      if (word_count != 3u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      first = args[0] & 0xFFFFu;
      count = (args[0] >> 16) & 0xFFFFu;
      src = args[1];
      if (first >= ASMER_PALETTE_ENTRIES || count > ASMER_PALETTE_ENTRIES - first) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_PROFILE_LIMIT);
        return ASMER_STATUS_OK;
      }
      for (i = 0u; i < count * 2u; ++i) {
        uint8_t value;
        if (asmer_runtime_read8(runtime, src + i, &value) != ASMER_STATUS_OK) {
          set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_BAD_VRAM_ADDRESS);
          return ASMER_STATUS_OK;
        }
        runtime->memory[ASMER_VRAM_START + first * 2u + i] = value;
      }
    } else if (opcode == 0x06u) {
      if (word_count != 4u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      draw_line(runtime,
                (int32_t)unpack_low16_signed(args[0]),
                (int32_t)unpack_high16_signed(args[0]),
                (int32_t)unpack_low16_signed(args[1]),
                (int32_t)unpack_high16_signed(args[1]),
                (uint8_t)(args[2] & 255u));
    } else if (opcode == 0x07u) {
      uint32_t tile_flags;
      uint32_t tile_index;
      uint32_t size_code;
      uint32_t flags = 1u;
      uint32_t tile_addr = get_le32(runtime->memory + 0x0D1308u);
      if (word_count != 5u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      tile_flags = args[2];
      tile_index = tile_flags & 0xFFFFu;
      size_code = (tile_flags >> 16) & 3u;
      if ((tile_flags & (1u << 20)) != 0u) flags |= 2u;
      if ((tile_flags & (1u << 21)) != 0u) flags |= 4u;
      if ((tile_flags & (1u << 24)) != 0u) flags |= 16u;
      if (tile_addr == 0u) {
        tile_addr = 0x0C000u;
      }
      draw_8bpp_tile(runtime,
                     tile_addr,
                     tile_index,
                     8u << size_code,
                     (int32_t)unpack_low16_signed(args[1]),
                     (int32_t)unpack_high16_signed(args[1]),
                     flags,
                     (int32_t)get_le32(runtime->memory + 0x0D130Cu));
    } else if (opcode == 0x08u) {
      uint32_t layer;
      uint32_t base;
      if (word_count != 5u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      layer = args[0];
      if (layer >= 4u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_PROFILE_LIMIT);
        return ASMER_STATUS_OK;
      }
      base = 0x0D1100u + layer * 32u;
      set_le32(runtime->memory + base + 0x04u, args[1]);
      set_le32(runtime->memory + base + 0x0Cu, args[2]);
      set_le32(runtime->memory + base + 0x00u, args[3]);
    } else if (opcode == 0x09u) {
      uint32_t layer;
      uint32_t base;
      if (word_count != 4u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      layer = args[0];
      if (layer >= 4u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_PROFILE_LIMIT);
        return ASMER_STATUS_OK;
      }
      base = 0x0D1100u + layer * 32u;
      set_le32(runtime->memory + base + 0x10u, args[1]);
      set_le32(runtime->memory + base + 0x14u, args[2]);
    } else if (opcode == 0x0Au) {
      if (word_count != 4u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_WORD_COUNT);
        return ASMER_STATUS_OK;
      }
      if (args[0] >= 2u) {
        set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_PROFILE_LIMIT);
        return ASMER_STATUS_OK;
      }
    } else {
      set_gpu_error(runtime, ASMER_GPU_CMD_ERROR_INVALID_OPCODE);
      return ASMER_STATUS_OK;
    }

    offset += word_count * 4u;
  }

  return ASMER_STATUS_OK;
}

asmer_runtime *asmer_runtime_create(const asmer_config *config, const asmer_host_callbacks *callbacks) {
  asmer_runtime *runtime = (asmer_runtime *)calloc(1u, sizeof(asmer_runtime));
  if (runtime == 0) {
    return 0;
  }

  runtime->memory = (uint8_t *)calloc(1u, ASMER_ADDRESS_SPACE_SIZE);
  runtime->video_indexed = (uint8_t *)calloc(1u, ASMER_DISPLAY_MAX_WIDTH * ASMER_DISPLAY_MAX_HEIGHT);
  runtime->video_rgb = (uint8_t *)calloc(1u, ASMER_DISPLAY_MAX_WIDTH * ASMER_DISPLAY_MAX_HEIGHT * 4u);
  if (runtime->memory == 0 || runtime->video_indexed == 0 || runtime->video_rgb == 0) {
    asmer_runtime_destroy(runtime);
    return 0;
  }

  if (config != 0) {
    runtime->config = *config;
  } else {
    runtime->config.profile_id = ASMER_PROFILE_BASE;
    runtime->config.development_mode = 1u;
  }
  if (callbacks != 0) {
    runtime->callbacks = *callbacks;
  }

  if (runtime->config.profile_id != ASMER_PROFILE_BASE) {
    asmer_runtime_destroy(runtime);
    return 0;
  }

  asmer_runtime_set_video_mode(runtime, ASMER_DISPLAY_WIDE);
  if (asmer_runtime_reset(runtime) != ASMER_STATUS_OK) {
    asmer_runtime_destroy(runtime);
    return 0;
  }

  return runtime;
}

void asmer_runtime_destroy(asmer_runtime *runtime) {
  if (runtime == 0) {
    return;
  }
  free(runtime->video_rgb);
  free(runtime->video_indexed);
  free(runtime->memory);
  free(runtime);
}

asmer_status asmer_runtime_reset(asmer_runtime *runtime) {
  if (runtime == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }

  memset(runtime->memory + ASMER_WORK_RAM_START, 0, ASMER_WORK_RAM_SIZE);
  memset(runtime->memory + ASMER_VRAM_START, 0, ASMER_VRAM_SIZE);
  memset(runtime->memory + ASMER_AUDIO_RAM_START, 0, ASMER_AUDIO_RAM_SIZE);
  memset(runtime->memory + ASMER_MMIO_START, 0, ASMER_MMIO_SIZE);
  memset(runtime->memory + ASMER_CART_RAM_START, 0, ASMER_CART_RAM_SIZE);
  memset(&runtime->cpu, 0, sizeof(runtime->cpu));
  memset(&runtime->input, 0, sizeof(runtime->input));
  memset(&runtime->previous_input, 0, sizeof(runtime->previous_input));

  runtime->cpu.r[15] = ASMER_DEFAULT_STACK_TOP;
  runtime->cpu.pc = runtime->loaded ? runtime->cart_entry_point : ASMER_SYSTEM_ROM_START;
  runtime->cpu.flags = runtime->loaded ? 0u : ASMER_FLAG_K;
  runtime->frame_index = 0u;
  runtime->cycles_this_frame = 0u;
  runtime->waiting = 0u;
  runtime->exit_requested = 0u;
  runtime->exit_code = 0;
  runtime->soft_reset_requested = 0u;
  {
    uint32_t i;
    for (i = 0u; i < ASMER_APU_VOICES; ++i) {
      runtime->apu_lfsr[i] = 0x4000u | (i + 1u);
    }
  }
  set_le32(runtime->memory + 0x0D2008u, ASMER_APU_MASTER_VOL_DEFAULT);
  asmer_runtime_set_video_mode(runtime, ASMER_DISPLAY_WIDE);
  asmer_runtime_clear_video(runtime, 0u);
  asmer_runtime_expand_video(runtime);

  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_load_cart(asmer_runtime *runtime, const uint8_t *bytes, uint64_t size) {
  asmer_cart_info info;
  asmer_status status;

  if (runtime == 0 || bytes == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }

  memset(&info, 0, sizeof(info));
  status = asmer_cart_validate_internal(bytes, size, &info);
  if (status != ASMER_STATUS_OK) {
    return status;
  }

  memset(runtime->memory + ASMER_FIXED_ROM_START, 0, ASMER_FIXED_ROM_SIZE);
  memset(runtime->memory + ASMER_BANKED_ROM_START, 0, ASMER_BANKED_ROM_SIZE);
  asmer_runtime_copy_to_memory(runtime, ASMER_FIXED_ROM_START, bytes + info.code_offset, info.code_size);

  runtime->loaded = 1u;
  runtime->cart_crc32 = info.cart_crc32;
  runtime->cart_entry_point = info.entry_point;
  runtime->fixed_rom_loaded_size = info.fixed_rom_size;
  runtime->save_size = info.save_size;
  runtime->save_schema = info.save_schema;

  return asmer_runtime_reset(runtime);
}

asmer_status asmer_runtime_set_input(asmer_runtime *runtime, const asmer_input_frame *input) {
  if (runtime == 0 || input == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  runtime->previous_input = runtime->input;
  runtime->input = *input;
  runtime->input.actions_pressed = runtime->input.actions_down & ~runtime->previous_input.actions_down;
  runtime->input.actions_released = runtime->previous_input.actions_down & ~runtime->input.actions_down;
  if (runtime->input.text_len > ASMER_INPUT_TEXT_BYTES) {
    runtime->input.text_len = ASMER_INPUT_TEXT_BYTES;
  }
  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_step_frame(asmer_runtime *runtime) {
  uint64_t start_cycles;

  if (runtime == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }

  if (runtime->soft_reset_requested) {
    return asmer_runtime_reset(runtime);
  }

  runtime->cycles_this_frame = 0u;
  start_cycles = runtime->cpu.cycles;

  while (runtime->loaded && !runtime->cpu.halted && runtime->cpu.fault == ASMER_FAULT_NONE &&
         !runtime->waiting && !runtime->exit_requested &&
         runtime->cpu.cycles - start_cycles < ASMER_CPU_CYCLES_PER_FRAME) {
    asmer_status status = asmer_cpu_step(runtime);
    if (status != ASMER_STATUS_OK) {
      return status;
    }
  }

  runtime->cycles_this_frame = runtime->cpu.cycles - start_cycles;
  runtime->waiting = 0u;
  runtime->frame_index += 1u;
  runtime->input.frame_index = runtime->frame_index;
  asmer_runtime_render_g1(runtime);
  asmer_runtime_expand_video(runtime);

  return runtime->cpu.fault == ASMER_FAULT_NONE ? ASMER_STATUS_OK : ASMER_STATUS_RUNTIME_FAULT;
}

asmer_video_frame_view asmer_runtime_get_video(const asmer_runtime *runtime) {
  asmer_video_frame_view view;
  memset(&view, 0, sizeof(view));
  if (runtime == 0) {
    return view;
  }
  view.mode = runtime->video_mode;
  view.width = runtime->video_width;
  view.height = runtime->video_height;
  view.indexed_stride = runtime->video_width;
  view.rgb_stride = runtime->video_width * 4u;
  view.palette_count = ASMER_PALETTE_ENTRIES;
  view.indexed_pixels = (uint64_t)(uintptr_t)runtime->video_indexed;
  view.rgb_pixels = (uint64_t)(uintptr_t)runtime->video_rgb;
  view.palette_rgb555 = (uint64_t)(uintptr_t)(runtime->memory + ASMER_VRAM_START);
  view.frame_index = runtime->frame_index;
  return view;
}

uint32_t asmer_runtime_read_audio(asmer_runtime *runtime, int16_t *buffer, uint32_t frames) {
  uint32_t frame;
  if (buffer == 0) {
    return 0u;
  }
  if (runtime == 0) {
    memset(buffer, 0, (uint64_t)frames * ASMER_AUDIO_CHANNELS * sizeof(int16_t));
    return 0u;
  }
  for (frame = 0u; frame < frames; ++frame) {
    int64_t mix_l = 0;
    int64_t mix_r = 0;
    uint32_t voice;
    uint32_t apu_ctrl = get_le32(runtime->memory + 0x0D2000u);
    int32_t master = (int32_t)get_le32(runtime->memory + 0x0D2008u);
    if ((apu_ctrl & 1u) != 0u) {
      for (voice = 0u; voice < ASMER_APU_VOICES; ++voice) {
        uint32_t base = 0x0D2100u + voice * 0x20u;
        uint32_t ctrl = get_le32(runtime->memory + base + 0x00u);
        uint32_t freq = get_le32(runtime->memory + base + 0x04u);
        int32_t vol = (int32_t)get_le32(runtime->memory + base + 0x08u);
        int32_t pan = (int32_t)get_le32(runtime->memory + base + 0x0Cu);
        uint32_t phase = get_le32(runtime->memory + base + 0x10u);
        uint32_t sample_addr = get_le32(runtime->memory + base + 0x1Cu);
        uint32_t type = (ctrl >> 1) & 3u;
        int32_t sample = 0;
        if ((ctrl & 1u) == 0u || vol == 0) {
          continue;
        }
        if (type == 1u) {
          uint32_t bit = ((runtime->apu_lfsr[voice] >> 0) ^ (runtime->apu_lfsr[voice] >> 1)) & 1u;
          runtime->apu_lfsr[voice] = (runtime->apu_lfsr[voice] >> 1) | (bit << 14);
          sample = (runtime->apu_lfsr[voice] & 1u) != 0u ? 32767 : -32768;
        } else {
          uint32_t index = (phase >> 16) & 31u;
          uint32_t addr = ASMER_AUDIO_RAM_START + ((sample_addr + index) & (ASMER_AUDIO_RAM_SIZE - 1u));
          int8_t wav = (int8_t)runtime->memory[addr];
          sample = (int32_t)wav * 256;
        }
        {
          int64_t scaled = ((int64_t)sample * vol) / 65536;
          int64_t left_gain = (65536 - (int64_t)pan) / 2;
          int64_t right_gain = (65536 + (int64_t)pan) / 2;
          mix_l += (scaled * left_gain) / 65536;
          mix_r += (scaled * right_gain) / 65536;
        }
        phase += freq;
        set_le32(runtime->memory + base + 0x10u, phase);
      }
      mix_l = (mix_l * master) / 65536;
      mix_r = (mix_r * master) / 65536;
    }
    if (mix_l > 32767) mix_l = 32767;
    if (mix_l < -32768) mix_l = -32768;
    if (mix_r > 32767) mix_r = 32767;
    if (mix_r < -32768) mix_r = -32768;
    buffer[frame * 2u] = (int16_t)mix_l;
    buffer[frame * 2u + 1u] = (int16_t)mix_r;
  }
  return frames;
}

static void write_state_chunk(uint8_t *entry_bytes, uint32_t type, uint32_t offset, uint32_t size, const uint8_t *data) {
  set_le32(entry_bytes + 0, type);
  set_le32(entry_bytes + 4, 0u);
  set_le32(entry_bytes + 8, offset);
  set_le32(entry_bytes + 12, size);
  set_le32(entry_bytes + 16, size);
  set_le32(entry_bytes + 20, asmer_crc32(data, size));
  set_le32(entry_bytes + 24, 0u);
  set_le32(entry_bytes + 28, 0u);
}

asmer_status asmer_runtime_save_state(asmer_runtime *runtime, uint8_t *buffer, uint64_t capacity, uint64_t *bytes_written) {
  enum { CHUNK_COUNT = 8 };
  uint64_t table_offset = ASMER_STATE_HEADER_SIZE;
  uint64_t data_offset = ASMER_STATE_HEADER_SIZE + CHUNK_COUNT * ASMER_CART_CHUNK_ENTRY_SIZE;
  uint64_t cpu_size = sizeof(asmer_cpu_state);
  uint64_t ram_size = ASMER_WORK_RAM_SIZE;
  uint64_t vram_size = ASMER_VRAM_SIZE;
  uint64_t aram_size = ASMER_AUDIO_RAM_SIZE;
  uint64_t mmio_size = ASMER_MMIO_SIZE;
  uint64_t gpu_pixel_count = ASMER_DISPLAY_MAX_WIDTH * ASMER_DISPLAY_MAX_HEIGHT;
  uint64_t gpu_size = sizeof(gpu_state_header) + gpu_pixel_count;
  uint64_t apu_size = sizeof(runtime->apu_lfsr);
  time_state time;
  uint64_t total = data_offset + cpu_size + ram_size + vram_size + aram_size + mmio_size + gpu_size + apu_size + sizeof(time);
  uint8_t *entry;
  uint64_t offset;

  if (runtime == 0 || bytes_written == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  *bytes_written = total;
  if (buffer == 0 || capacity < total) {
    return ASMER_STATUS_BUFFER_TOO_SMALL;
  }

  memset(buffer, 0, total);
  memcpy(buffer, ASMER_STATE_MAGIC, ASMER_STATE_MAGIC_SIZE);
  buffer[8] = ASMER_STATE_FORMAT_MAJOR & 255u;
  buffer[10] = ASMER_STATE_FORMAT_MINOR & 255u;
  set_le32(buffer + 12, ASMER_MACHINE_VERSION_PACKED);
  set_le32(buffer + 16, ASMER_PROFILE_BASE);
  set_le32(buffer + 20, runtime->cart_crc32);
  set_le32(buffer + 24, (uint32_t)table_offset);
  set_le32(buffer + 28, CHUNK_COUNT);
  set_le64(buffer + 32, runtime->frame_index);
  set_le64(buffer + 40, runtime->cpu.cycles);

  time.frame_index = runtime->frame_index;
  time.cycles = runtime->cpu.cycles;
  time.cycles_this_frame = runtime->cycles_this_frame;
  time.waiting = runtime->waiting;
  time.exit_requested = runtime->exit_requested;
  time.exit_code = runtime->exit_code;
  time.reserved = 0u;

  offset = data_offset;
  entry = buffer + table_offset;
  memcpy(buffer + offset, &runtime->cpu, cpu_size);
  write_state_chunk(entry, 0x30555043u, (uint32_t)offset, (uint32_t)cpu_size, buffer + offset);
  offset += cpu_size;
  entry += ASMER_CART_CHUNK_ENTRY_SIZE;

  memcpy(buffer + offset, runtime->memory + ASMER_WORK_RAM_START, ram_size);
  write_state_chunk(entry, 0x304D4152u, (uint32_t)offset, (uint32_t)ram_size, buffer + offset);
  offset += ram_size;
  entry += ASMER_CART_CHUNK_ENTRY_SIZE;

  memcpy(buffer + offset, runtime->memory + ASMER_VRAM_START, vram_size);
  write_state_chunk(entry, 0x4D415256u, (uint32_t)offset, (uint32_t)vram_size, buffer + offset);
  offset += vram_size;
  entry += ASMER_CART_CHUNK_ENTRY_SIZE;

  memcpy(buffer + offset, runtime->memory + ASMER_AUDIO_RAM_START, aram_size);
  write_state_chunk(entry, 0x4D415241u, (uint32_t)offset, (uint32_t)aram_size, buffer + offset);
  offset += aram_size;
  entry += ASMER_CART_CHUNK_ENTRY_SIZE;

  memcpy(buffer + offset, runtime->memory + ASMER_MMIO_START, mmio_size);
  write_state_chunk(entry, 0x4F494D4Du, (uint32_t)offset, (uint32_t)mmio_size, buffer + offset);
  offset += mmio_size;
  entry += ASMER_CART_CHUNK_ENTRY_SIZE;

  {
    gpu_state_header gpu;
    gpu.mode = runtime->video_mode;
    gpu.width = runtime->video_width;
    gpu.height = runtime->video_height;
    gpu.pixel_count = (uint32_t)gpu_pixel_count;
    memcpy(buffer + offset, &gpu, sizeof(gpu));
    memcpy(buffer + offset + sizeof(gpu), runtime->video_indexed, gpu_pixel_count);
    write_state_chunk(entry, 0x30555047u, (uint32_t)offset, (uint32_t)gpu_size, buffer + offset);
    offset += gpu_size;
    entry += ASMER_CART_CHUNK_ENTRY_SIZE;
  }

  memcpy(buffer + offset, runtime->apu_lfsr, apu_size);
  write_state_chunk(entry, 0x30555041u, (uint32_t)offset, (uint32_t)apu_size, buffer + offset);
  offset += apu_size;
  entry += ASMER_CART_CHUNK_ENTRY_SIZE;

  memcpy(buffer + offset, &time, sizeof(time));
  write_state_chunk(entry, 0x454D4954u, (uint32_t)offset, (uint32_t)sizeof(time), buffer + offset);

  set_le32(buffer + 48, asmer_crc32(buffer, 48u));
  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_load_state(asmer_runtime *runtime, const uint8_t *bytes, uint64_t size) {
  uint32_t table_offset;
  uint32_t chunk_count;
  uint32_t i;

  if (runtime == 0 || bytes == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (size < ASMER_STATE_HEADER_SIZE || memcmp(bytes, ASMER_STATE_MAGIC, ASMER_STATE_MAGIC_SIZE) != 0) {
    return ASMER_STATUS_BAD_STATE;
  }
  if (bytes[8] != ASMER_STATE_FORMAT_MAJOR || bytes[10] > ASMER_STATE_FORMAT_MINOR ||
      get_le32(bytes + 12) != ASMER_MACHINE_VERSION_PACKED ||
      get_le32(bytes + 16) != ASMER_PROFILE_BASE) {
    return ASMER_STATUS_UNSUPPORTED;
  }

  table_offset = get_le32(bytes + 24);
  chunk_count = get_le32(bytes + 28);
  if ((uint64_t)table_offset + (uint64_t)chunk_count * ASMER_CART_CHUNK_ENTRY_SIZE > size) {
    return ASMER_STATUS_BAD_STATE;
  }

  for (i = 0u; i < chunk_count; ++i) {
    const uint8_t *entry = bytes + table_offset + (uint64_t)i * ASMER_CART_CHUNK_ENTRY_SIZE;
    uint32_t type = get_le32(entry + 0);
    uint32_t offset = get_le32(entry + 8);
    uint32_t chunk_size = get_le32(entry + 12);
    uint32_t crc = get_le32(entry + 20);
    const uint8_t *data;

    if ((uint64_t)offset + chunk_size > size) {
      return ASMER_STATUS_BAD_STATE;
    }
    data = bytes + offset;
    if (asmer_crc32(data, chunk_size) != crc) {
      return ASMER_STATUS_BAD_STATE;
    }

    if (type == 0x30555043u && chunk_size == sizeof(asmer_cpu_state)) {
      memcpy(&runtime->cpu, data, sizeof(asmer_cpu_state));
    } else if (type == 0x304D4152u && chunk_size == ASMER_WORK_RAM_SIZE) {
      memcpy(runtime->memory + ASMER_WORK_RAM_START, data, ASMER_WORK_RAM_SIZE);
    } else if (type == 0x4D415256u && chunk_size == ASMER_VRAM_SIZE) {
      memcpy(runtime->memory + ASMER_VRAM_START, data, ASMER_VRAM_SIZE);
    } else if (type == 0x4D415241u && chunk_size == ASMER_AUDIO_RAM_SIZE) {
      memcpy(runtime->memory + ASMER_AUDIO_RAM_START, data, ASMER_AUDIO_RAM_SIZE);
    } else if (type == 0x4F494D4Du && chunk_size == ASMER_MMIO_SIZE) {
      memcpy(runtime->memory + ASMER_MMIO_START, data, ASMER_MMIO_SIZE);
    } else if (type == 0x30555047u && chunk_size >= sizeof(gpu_state_header)) {
      gpu_state_header gpu;
      memcpy(&gpu, data, sizeof(gpu));
      if (gpu.pixel_count == ASMER_DISPLAY_MAX_WIDTH * ASMER_DISPLAY_MAX_HEIGHT &&
          chunk_size == sizeof(gpu_state_header) + gpu.pixel_count) {
        runtime->video_mode = gpu.mode;
        runtime->video_width = gpu.width;
        runtime->video_height = gpu.height;
        memcpy(runtime->video_indexed, data + sizeof(gpu), gpu.pixel_count);
      }
    } else if (type == 0x30555041u && chunk_size == sizeof(runtime->apu_lfsr)) {
      memcpy(runtime->apu_lfsr, data, sizeof(runtime->apu_lfsr));
    } else if (type == 0x454D4954u && chunk_size == sizeof(time_state)) {
      time_state time;
      memcpy(&time, data, sizeof(time));
      runtime->frame_index = time.frame_index;
      runtime->cpu.cycles = time.cycles;
      runtime->cycles_this_frame = time.cycles_this_frame;
      runtime->waiting = time.waiting;
      runtime->exit_requested = time.exit_requested;
      runtime->exit_code = time.exit_code;
    }
  }

  asmer_runtime_expand_video(runtime);
  return ASMER_STATUS_OK;
}

asmer_status asmer_runtime_get_cpu_state(const asmer_runtime *runtime, asmer_cpu_state *state) {
  if (runtime == 0 || state == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  *state = runtime->cpu;
  return ASMER_STATUS_OK;
}

const char *asmer_status_name(asmer_status status) {
  switch (status) {
    case ASMER_STATUS_OK: return "ok";
    case ASMER_STATUS_INVALID_ARGUMENT: return "invalid_argument";
    case ASMER_STATUS_OUT_OF_MEMORY: return "out_of_memory";
    case ASMER_STATUS_UNSUPPORTED: return "unsupported";
    case ASMER_STATUS_BAD_STATE: return "bad_state";
    case ASMER_STATUS_BUFFER_TOO_SMALL: return "buffer_too_small";
    case ASMER_STATUS_HOST_CALLBACK_FAILED: return "host_callback_failed";
    case ASMER_STATUS_RUNTIME_FAULT: return "runtime_fault";
    case ASMER_STATUS_LIMIT: return "limit";
    case ASMER_STATUS_CART_BAD_MAGIC: return "cart_bad_magic";
    case ASMER_STATUS_CART_TOO_SMALL: return "cart_too_small";
    case ASMER_STATUS_CART_UNSUPPORTED_VERSION: return "cart_unsupported_version";
    case ASMER_STATUS_CART_UNSUPPORTED_MACHINE: return "cart_unsupported_machine";
    case ASMER_STATUS_CART_UNSUPPORTED_PROFILE: return "cart_unsupported_profile";
    case ASMER_STATUS_CART_BAD_HEADER: return "cart_bad_header";
    case ASMER_STATUS_CART_BAD_CHUNK_TABLE: return "cart_bad_chunk_table";
    case ASMER_STATUS_CART_BAD_CRC: return "cart_bad_crc";
    case ASMER_STATUS_CART_MISSING_CHUNK: return "cart_missing_chunk";
    case ASMER_STATUS_CART_BAD_CHUNK: return "cart_bad_chunk";
    case ASMER_STATUS_CART_BAD_ENTRY: return "cart_bad_entry";
    case ASMER_STATUS_CART_BAD_BANK_SIZE: return "cart_bad_bank_size";
    case ASMER_STATUS_CART_BAD_MANIFEST: return "cart_bad_manifest";
    case ASMER_STATUS_CART_SAVE_TOO_LARGE: return "cart_save_too_large";
    case ASMER_STATUS_CART_UNSUPPORTED_COMPRESSION: return "cart_unsupported_compression";
    default: return "unknown";
  }
}
