# Asset Formats

Status: normative draft v0.2  
Depends on: [Cartridge and Save-State Format](14-cartridge-save-state-format.md)

Asmer assets are small binary records packed into cartridges. Source projects may use friendly editable files, but the packed cartridge formats below are the runtime contract.

## Common Asset Header

Every packed asset chunk begins with a 32-byte header.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `char[4]` | asset magic |
| 4 | `u16` | major version |
| 6 | `u16` | minor version |
| 8 | `u32` | header size |
| 12 | `u32` | payload size |
| 16 | `u32` | flags |
| 20 | `u32` | logical ID |
| 24 | `u32` | CRC32 of payload |
| 28 | `u32` | reserved |

All asset versions in Base v0.2 use major `0`, minor `2`.

## Palette Asset: `APAL`

Payload:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | color count, max 256 |
| 2 | `u16` | first palette index |
| 4 | `u16[color_count]` | RGB555 colors |

Palette uploads must not exceed index 255.

## Sprite Sheet Asset: `ASPR`

Payload header:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | sprite width |
| 2 | `u16` | sprite height |
| 4 | `u16` | frame count |
| 6 | `u8` | bits per pixel: 1, 2, 4, or 8 |
| 7 | `u8` | palette bank |
| 8 | `u32` | frame data offset |
| 12 | `u32` | animation table offset |
| 16 | `u32` | animation count |
| 20 | `u32` | reserved |

Frame data is row-major and uses the packed pixel rules from [G1 GPU Registers and Command Buffer](12-gpu-registers-command-buffer.md).

Animation record, 16 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | name offset |
| 4 | `u16` | first frame |
| 6 | `u16` | frame count |
| 8 | `u16` | ticks per frame |
| 10 | `u16` | flags, bit 0 loop |
| 12 | `u32` | reserved |

## Tile Set Asset: `ATIL`

Payload header:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | tile width, 8 or 16 |
| 2 | `u16` | tile height, 8 or 16 |
| 4 | `u16` | tile count |
| 6 | `u8` | bits per pixel |
| 7 | `u8` | palette bank |
| 8 | `u32` | tile data offset |
| 12 | `u32` | metadata offset |
| 16 | `u32` | reserved |

Metadata is one `u32` per tile:

| Bits | Meaning |
| --- | --- |
| 0 | solid |
| 1 | platform |
| 2 | hazard |
| 3 | ladder |
| 4..7 | slope type |
| 8..15 | material ID |
| 16..31 | user-defined |

The GPU ignores tile metadata. Level tools and game libraries use it.

## Tile Map Asset: `AMAP`

Payload header:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | width in tiles |
| 2 | `u16` | height in tiles |
| 4 | `u16` | layer count |
| 6 | `u16` | flags |
| 8 | `u32` | tile set asset ID |
| 12 | `u32` | layer table offset |
| 16 | `u32` | entity table offset |
| 20 | `u32` | entity count |
| 24 | `u32` | reserved |

Layer table entry, 24 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | name offset |
| 4 | `u32` | tile entry data offset |
| 8 | `u16` | width |
| 10 | `u16` | height |
| 12 | `i16` | parallax x Q8.8 |
| 14 | `i16` | parallax y Q8.8 |
| 16 | `u32` | flags |
| 20 | `u32` | reserved |

Tile entry data uses the 32-bit G1 tile map entry format.

Entity record, 32 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | type ID |
| 4 | `i32` | x Q16.16 |
| 8 | `i32` | y Q16.16 |
| 12 | `i16` | width |
| 14 | `i16` | height |
| 16 | `u32` | property offset |
| 20 | `u32` | property byte size |
| 24 | `u32` | name offset |
| 28 | `u32` | flags |

## Font Asset: `AFNT`

Payload header:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | glyph width |
| 2 | `u16` | glyph height |
| 4 | `u16` | glyph count |
| 6 | `u16` | first codepoint |
| 8 | `u8` | bits per pixel |
| 9 | `u8` | palette bank |
| 10 | `u16` | line height |
| 12 | `u32` | glyph data offset |
| 16 | `u32` | metrics offset |

Base v0.2 requires printable ASCII glyphs `32..126`.

Glyph metrics, 8 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `i8` | bearing x |
| 1 | `i8` | bearing y |
| 2 | `u8` | advance |
| 3 | `u8` | flags |
| 4 | `u32` | glyph data offset |

## Instrument Bank: `AINST`

Payload:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | instrument count, max 64 |
| 2 | `u16` | record size, must be 64 |
| 4 | records | Pulse8 instrument records |

The instrument record is defined in [Pulse8 APU and Audio Formats](13-apu-audio.md).

## Sound Effect Bank: `ASFX`

Payload:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | sound count |
| 2 | `u16` | reserved |
| 4 | `u32[sound_count]` | offsets to command streams |

Each command stream uses the SFX command format from the APU spec and must end with command `0`.

## Music Asset: `AMUS`

Payload header:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | order count |
| 2 | `u16` | pattern count |
| 4 | `u16` | instrument bank asset ID low bits |
| 6 | `u16` | initial tempo |
| 8 | `u16` | initial speed |
| 10 | `u16` | flags |
| 12 | `u32` | order table offset |
| 16 | `u32` | pattern data offset |

Pattern data stores 64 rows x 8 channels x 8 bytes per pattern.

## PCM Sample Bank: `APCM`

Payload header:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u16` | sample count |
| 2 | `u16` | flags |
| 4 | `u32` | sample table offset |
| 8 | `u32` | data offset |

Sample record, 24 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | data offset |
| 4 | `u32` | sample count |
| 8 | `u32` | loop start |
| 12 | `u32` | loop end |
| 16 | `u16` | sample rate |
| 18 | `u8` | format: 0=i8 mono, 1=i16 mono |
| 19 | `u8` | flags, bit 0 loop |
| 20 | `u32` | name offset |

## Source Project Asset Policy

Source projects may store assets as PNG, WAV, JSON, TOML, or other friendly source formats. The builder must convert them into packed Asmer assets and validate Base limits.

Required builder validations:

- Palette index range.
- Tile dimensions.
- Sprite dimensions.
- Map dimensions and layer count.
- Audio voice compatibility.
- Song pattern limits.
- Font ASCII coverage.
- Asset ID uniqueness.
- Asset names valid as language identifiers when requested.

## Asset Naming

Asset names:

- UTF-8.
- Max 63 bytes.
- Must be unique within a project.
- Recommended identifier form: `[A-Za-z_][A-Za-z0-9_]*`.

Language bindings should expose only identifier-safe aliases unless the user explicitly requests string lookup.

