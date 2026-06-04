# Cartridge and Save-State Format

Status: normative draft v0.2  
Depends on: [Normative Decisions and ABI](09-normative-decisions-and-abi.md)

`.asmcart` is the portable software unit for Asmer. It contains code, assets, metadata, and save declarations.

## File Container

The cartridge is a single binary file with a fixed header and chunk table.

All integers are little-endian.

## Cartridge Header

Offset `0`, size 64 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `char[8]` | magic: `ASMRCART` |
| 8 | `u16` | cartridge format major |
| 10 | `u16` | cartridge format minor |
| 12 | `u16` | required machine major |
| 14 | `u16` | required machine minor |
| 16 | `u32` | profile ID, `0` Base |
| 20 | `u32` | header size, must be 64 |
| 24 | `u32` | chunk table offset |
| 28 | `u32` | chunk count |
| 32 | `u32` | fixed ROM size |
| 36 | `u32` | bank size, Base requires 524288 |
| 40 | `u32` | bank count |
| 44 | `u32` | entry point virtual address |
| 48 | `u32` | manifest chunk index |
| 52 | `u32` | CRC32 of file with this field zeroed |
| 56 | `u64` | reserved, must be zero |

Current cartridge format version: `0.2`.

## Chunk Table Entry

Each entry is 32 bytes.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `char[4]` | chunk type |
| 4 | `u32` | flags |
| 8 | `u32` | file offset |
| 12 | `u32` | byte size |
| 16 | `u32` | uncompressed size |
| 20 | `u32` | CRC32 of chunk data |
| 24 | `u32` | logical ID |
| 28 | `u32` | reserved |

Compression flag:

- bit 0 clear: uncompressed.
- bit 0 set: LZ4 block compression.

LZ4 support is optional for the first prototype but required for Base v0.2 release. Uncompressed chunks must always be supported.

## Required Chunks

| Type | Required | Purpose |
| --- | --- | --- |
| `MANF` | yes | manifest text encoded as UTF-8 TOML subset |
| `CODE` | yes | A16 machine code for fixed ROM |
| `BANK` | no | banked ROM data |
| `SYMB` | no | debug symbols |
| `SAVE` | no | save schema |
| `PAL0` | no | default palette |
| `ASST` | no | asset table |

Asset files may also appear as typed chunks such as `ASPR`, `AMAP`, `AMUS`, and `AFNT`.

## Manifest Schema

The `MANF` chunk is a strict TOML subset:

- UTF-8.
- No duplicate keys.
- Strings, integers, booleans, arrays, and tables only.
- No floats.
- Unknown mandatory keys are errors if prefixed with `required_`.

Required fields:

```toml
[cart]
id = "author.project"
title = "Project Title"
version = "0.1.0"
profile = "base"

[runtime]
display = "wide"
entry = "main"

[save]
size = 0
schema = 0
```

Optional fields:

```toml
[cart]
author = "Name"
description = "Short description"
license = "Custom"

[runtime]
cpu_budget = 300000
unsafe_work_ram_exec = false

[permissions]
tool = false
network = false
host_files = false
```

Base player runtimes must reject `network = true` and `host_files = true`. These permissions are reserved for future profiles and development tools.

## ROM Layout

Fixed ROM virtual range: `0x200000 - 0x7FFFFF`.

Required fixed ROM layout:

| Virtual offset | Size | Purpose |
| ---: | ---: | --- |
| `0x000000` | 256 B | cartridge boot block |
| `0x000100` | variable | code |
| after code | variable | read-only data |
| aligned end | variable | asset lookup tables |

The boot block contains:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `char[8]` | `ASMRBOOT` |
| 8 | `u32` | entry point |
| 12 | `u32` | initial stack pointer |
| 16 | `u32` | asset table address |
| 20 | `u32` | syscall ABI version |
| 24 | `u32[58]` | reserved |

## Banked ROM

Bank size: 512 KiB. Bank numbers are zero-based.

The runtime maps banks into 16 slots in the `0x800000 - 0xFFFFFF` region. The builder assigns banks and writes asset table entries.

## Asset Table

Asset table entries are 32 bytes.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | asset ID |
| 4 | `char[4]` | asset type |
| 8 | `u32` | bank number or `0xFFFFFFFF` for fixed ROM |
| 12 | `u32` | virtual address or bank offset |
| 16 | `u32` | byte size |
| 20 | `u32` | flags |
| 24 | `u32` | name string offset |
| 28 | `u32` | reserved |

Asset IDs are stable within a cartridge build. Debug tools resolve IDs to names through the manifest and asset table.

## Save Schema Chunk

`SAVE` chunk payload:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | save size |
| 4 | `u32` | schema version |
| 8 | `u32` | slot count |
| 12 | `u32` | flags |
| 16 | `u32` | field count |
| 20 | field records | schema fields |

Save field record, 32 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | offset |
| 4 | `u32` | size |
| 8 | `u32` | type ID |
| 12 | `u32` | flags |
| 16 | `u32` | name offset |
| 20 | `u32[3]` | reserved |

The schema is used by tools for inspection and migration. The runtime only enforces size and slot count.

## Save-State Format

Save states are runtime snapshots, separate from cartridge save data.

File magic: `ASMSTATE`.

Header, 64 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `char[8]` | magic: `ASMSTATE` |
| 8 | `u16` | state format major |
| 10 | `u16` | state format minor |
| 12 | `u32` | machine version |
| 16 | `u32` | profile ID |
| 20 | `u32` | source cartridge CRC32 |
| 24 | `u32` | chunk table offset |
| 28 | `u32` | chunk count |
| 32 | `u64` | frame index |
| 40 | `u64` | cycle index |
| 48 | `u32` | header CRC32 |
| 52 | `u32[3]` | reserved |

Required save-state chunks:

| Type | Purpose |
| --- | --- |
| `CPU0` | registers, flags, pc |
| `RAM0` | Work RAM |
| `VRAM` | VRAM |
| `ARAM` | Audio RAM |
| `MMIO` | device register state |
| `GPU0` | renderer state not already in VRAM/MMIO |
| `APU0` | voice phases, envelopes, tracker state |
| `BANK` | active bank slot mapping |
| `TIME` | frame/cycle/timer state |

Save states must not include host-specific pointers or handles.

## Save-State Determinism Rule

If a runtime:

1. Loads a cartridge.
2. Replays the same input log to frame N.
3. Saves state.
4. Restores state.
5. Replays the same input log from frame N onward.

Then video, audio event stream, RAM hashes, and CPU state must match a continuous run.

## Cartridge Validation

Runtime must validate:

- Header magic and version.
- Chunk table bounds.
- CRC32.
- Required chunks.
- Entry point in executable memory.
- Profile compatibility.
- ROM bank sizes.
- Manifest required fields.
- Save size within profile limits.
- Asset table bounds.

Invalid cartridges must fail before executing cartridge code.

