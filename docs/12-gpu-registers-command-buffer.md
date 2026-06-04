# G1 GPU Registers and Command Buffer

Status: normative draft v0.2  
Depends on: [Memory Map and System Calls](11-memory-map-and-system-calls.md)

G1 is the Base profile 2D GPU. It renders palette-indexed tile layers, sprites, framebuffers, and bounded Shade passes into a logical display buffer.

## Required Limits

| Limit | Value |
| --- | ---: |
| VRAM | 256 KiB |
| Active palette entries | 256 |
| Tile layers | 4 |
| Sprite records | 256 |
| Visible sprites per frame | 256 |
| Sprite draw budget per scanline | no separate scanline cap in v0.2 |
| Command buffer bytes per frame | 16 KiB |
| Shader passes | 2 |
| Shader instructions per pass | 256 |
| Shader uniforms per pass | 32 x 32-bit words |
| Max tile size | 16 x 16 |
| Required tile sizes | 8 x 8, 16 x 16 |
| Required sprite sizes | 8, 16, 32, 64 square |

Base v0.2 uses a frame-budget sprite limit instead of a scanline sprite limit. This keeps rendering deterministic and easier to implement on modern hosts while preserving retro constraints.

## VRAM Layout

| Offset | Size | Region |
| --- | ---: | --- |
| `0x00000 - 0x001FF` | 512 B | active RGB555 palette, 256 entries |
| `0x00200 - 0x00FFF` | 3584 B | palette staging and color lookup tables |
| `0x01000 - 0x01FFF` | 4 KiB | sprite attribute table |
| `0x02000 - 0x03FFF` | 8 KiB | GPU state mirrors and command scratch |
| `0x04000 - 0x0BFFF` | 32 KiB | tile maps |
| `0x0C000 - 0x1BFFF` | 64 KiB | tile and sprite pattern memory |
| `0x1C000 - 0x2BFFF` | 64 KiB | framebuffer A |
| `0x2C000 - 0x3BFFF` | 64 KiB | framebuffer B |
| `0x3C000 - 0x3FFFF` | 16 KiB | command buffers and shader constants |

Framebuffer storage is 8-bit palette-indexed. Wide mode uses 57,600 bytes per framebuffer. Classic mode uses 61,440 bytes. Workbench mode uses 90,000 pixels and therefore cannot fit as a full indexed framebuffer in a single 64 KiB buffer; Workbench mode renders through tile/sprite layers plus a clipped framebuffer region unless a future profile expands VRAM.

## GPU Registers

GPU register base: `0x0D1000`.

All registers are 32-bit little-endian unless stated.

| Offset | Name | Access | Meaning |
| ---: | --- | --- | --- |
| `0x000` | `GPU_CTRL` | R/W | enable, reset, debug flags |
| `0x004` | `GPU_STATUS` | R | busy, vblank, command error |
| `0x008` | `GPU_MODE` | R/W | display mode ID |
| `0x00C` | `GPU_BG_COLOR` | R/W | palette index |
| `0x010` | `GPU_FRAMEBUFFER` | R/W | 0=A, 1=B |
| `0x014` | `GPU_PRESENT` | W | write 1 to present at next vblank |
| `0x018` | `GPU_CMD_ADDR` | R/W | address of command buffer |
| `0x01C` | `GPU_CMD_SIZE` | R/W | byte count |
| `0x020` | `GPU_CMD_RUN` | W | write 1 to execute command buffer |
| `0x024` | `GPU_CMD_ERROR` | R | last command error |
| `0x028` | `GPU_VBLANK_IRQ` | R/W | vblank interrupt enable |
| `0x02C` | `GPU_FRAME_INDEX` | R | frame counter seen by GPU |

Layer registers begin at offset `0x100`. Each layer uses 32 bytes.

| Layer offset | Name | Access | Meaning |
| ---: | --- | --- | --- |
| `0x00` | `LAYER_CTRL` | R/W | enable, bpp, tile size, wrap, priority |
| `0x04` | `LAYER_MAP_ADDR` | R/W | VRAM offset of tile map |
| `0x08` | `LAYER_MAP_SIZE` | R/W | width in low 16, height in high 16 |
| `0x0C` | `LAYER_TILE_ADDR` | R/W | VRAM offset of pattern data |
| `0x10` | `LAYER_SCROLL_X` | R/W | Q16.16 |
| `0x14` | `LAYER_SCROLL_Y` | R/W | Q16.16 |
| `0x18` | `LAYER_TRANSPARENT` | R/W | palette index or `-1` disabled |
| `0x1C` | `LAYER_RESERVED` | R/W | must be zero |

Sprite registers begin at offset `0x300`.

| Offset | Name | Access | Meaning |
| ---: | --- | --- | --- |
| `0x300` | `SPR_ADDR` | R/W | VRAM offset of sprite attribute table |
| `0x304` | `SPR_COUNT` | R/W | number of sprite records, max 256 |
| `0x308` | `SPR_TILE_ADDR` | R/W | default pattern base |
| `0x30C` | `SPR_TRANSPARENT` | R/W | palette index or `-1` disabled |

Shader pass registers begin at offset `0x400`. Each pass uses 32 bytes.

| Pass offset | Name | Access | Meaning |
| ---: | --- | --- | --- |
| `0x00` | `SHADER_CTRL` | R/W | enable |
| `0x04` | `SHADER_ID` | R/W | loaded shader asset ID |
| `0x08` | `SHADER_UNIFORM_ADDR` | R/W | VRAM offset of uniform block |
| `0x0C` | `SHADER_INPUT_FB` | R/W | framebuffer source |
| `0x10` | `SHADER_OUTPUT_FB` | R/W | framebuffer destination |
| `0x14` | `SHADER_RESERVED0` | R/W | must be zero |
| `0x18` | `SHADER_RESERVED1` | R/W | must be zero |
| `0x1C` | `SHADER_RESERVED2` | R/W | must be zero |

## Sprite Record

Each sprite record is 16 bytes.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `i16` | x in logical pixels |
| 2 | `i16` | y in logical pixels |
| 4 | `u16` | tile index |
| 6 | `u8` | size code: 0=8, 1=16, 2=32, 3=64 |
| 7 | `u8` | palette bank, high 4 bits only for 4bpp |
| 8 | `u16` | flags |
| 10 | `u16` | priority |
| 12 | `u32` | user/debug tag |

Sprite flags:

| Bit | Meaning |
| ---: | --- |
| 0 | enable |
| 1 | flip X |
| 2 | flip Y |
| 3 | use tile base from sprite record extension, reserved in Base |
| 4 | transparent index enabled |
| 5 | draw behind equal-priority tiles |
| 6..15 | reserved |

Sprites render in ascending priority. Equal priority preserves increasing record index.

## Tile Map Entry

Each tile map entry is 32 bits.

| Bits | Field |
| --- | --- |
| 0..15 | tile index |
| 16..19 | palette bank |
| 20 | flip X |
| 21 | flip Y |
| 22..23 | priority |
| 24..31 | metadata for tools and collision |

GPU rendering ignores metadata bits except priority.

## Pattern Data

Required bit depths:

- 1bpp.
- 2bpp.
- 4bpp.
- 8bpp.

Pixels are stored row-major. For packed formats, leftmost pixel is in the most significant bits of the byte.

For 4bpp tiles, the palette index is:

```text
palette_index = palette_bank * 16 + pixel_value
```

For 8bpp tiles, pixel values are full palette indices and palette bank is ignored.

## Frame Pipeline

Each frame:

1. Runtime samples input.
2. CPU runs until it yields, waits, or exhausts frame budget.
3. GPU command buffer submissions are executed in submission order.
4. At vblank, G1 renders enabled layers, sprites, framebuffer effects, and Shade passes.
5. Presented frame becomes available to the host adapter.

The renderer must be deterministic. If a command is invalid, the GPU sets `GPU_CMD_ERROR`, ignores that command, and continues with later commands unless the command stream is malformed.

## Command Buffer Format

Command buffers are sequences of 32-bit words in RAM or VRAM. Every command starts with:

```text
u8 opcode
u8 word_count
u16 flags
u32 args[word_count - 1]
```

`word_count` includes the header word. `word_count` must be at least 1. Command buffers must be 4-byte aligned.

## GPU Commands

| Opcode | Name | Words | Args |
| ---: | --- | ---: | --- |
| `0x00` | `END` | 1 | none |
| `0x01` | `CLEAR` | 2 | `palette_index` |
| `0x02` | `FILL_RECT` | 4 | `x_y`, `w_h`, `palette_index` |
| `0x03` | `BLIT` | 6 | `src_addr`, `dst_addr`, `src_w_h`, `dst_x_y`, `copy_w_h` |
| `0x04` | `UPLOAD` | 4 | `src_cpu_addr`, `dst_vram_addr`, `byte_count` |
| `0x05` | `SET_PALETTE` | 3 | `index_count`, `src_cpu_addr` |
| `0x06` | `DRAW_LINE` | 4 | `x0_y0`, `x1_y1`, `palette_index` |
| `0x07` | `DRAW_SPRITE` | 5 | `sprite_id`, `x_y`, `tile_flags`, `priority` |
| `0x08` | `SET_LAYER` | 5 | `layer`, `map_addr`, `tile_addr`, `ctrl` |
| `0x09` | `SET_SCROLL` | 4 | `layer`, `scroll_x_fix16`, `scroll_y_fix16` |
| `0x0A` | `RUN_SHADER` | 4 | `pass`, `input_fb`, `output_fb` |

Packed fields:

- `x_y`: low 16 bits x, high 16 bits y, signed.
- `w_h`: low 16 bits width, high 16 bits height, unsigned.
- `index_count`: low 16 bits first palette index, high 16 bits count.

## Shade Base Semantics

Shade runs as a bounded fragment transform over a logical framebuffer.

Base v0.2:

- One fragment invocation per logical pixel.
- Inputs are palette-indexed color plus logical coordinates.
- Arithmetic is fixed-point Q8.8 for `fixed`.
- `color` stores four Q8.8 channels.
- Texture access is nearest-neighbor only.
- Loops require compile-time constant bounds.
- Branches are allowed.
- Recursion is not allowed.

Shader output is mapped to the nearest RGB555 palette entry unless the target is a direct-color internal pass. Base profile presentation remains palette-indexed.

## GPU Faults and Errors

GPU command error codes:

| Code | Meaning |
| ---: | --- |
| 0 | no error |
| 1 | invalid opcode |
| 2 | invalid word count |
| 3 | out-of-range VRAM address |
| 4 | profile limit exceeded |
| 5 | unaligned address |
| 6 | invalid shader |
| 7 | command buffer overflow |

Invalid MMIO register writes in cartridge mode fault only for privileged registers. Ordinary invalid GPU settings set status errors and clamp or ignore as documented.

## Required Renderer Backends

The first implementation must include:

- A CPU software renderer for conformance.
- A host-presented output path for at least desktop and WebAssembly.

Hardware-accelerated renderers may exist, but conformance is measured against the software renderer.

