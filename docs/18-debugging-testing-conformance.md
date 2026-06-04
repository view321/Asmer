# Debugging, Testing, and Conformance

Status: normative draft v0.2  
Depends on: all Base v0.2 normative specs

This document defines how an Asmer implementation proves that it matches the Base v0.2 specification.

## Conformance Philosophy

An implementation is conforming only when it produces the same virtual machine behavior as the reference rules:

- Same CPU state.
- Same memory state.
- Same video output.
- Same audio event behavior.
- Same save-state restore behavior.
- Same cartridge validation decisions.
- Same syscall behavior.

Host UI, windowing, and editor appearance can differ. Cartridge-visible behavior cannot.

## Required Test Layers

| Layer | Purpose |
| --- | --- |
| Unit tests | individual CPU/device/file-format behavior |
| Golden tests | exact expected outputs for known inputs |
| Conformance cartridges | real cartridges that exercise the VM |
| Replay tests | deterministic input logs |
| Save-state tests | restore equivalence |
| Cross-platform tests | compare desktop/Web/mobile behavior |
| Toolchain tests | compiler, assembler, builder, asset packer |

## Reference Hashes

Conformance tests compare hashes of deterministic outputs.

Required hash points:

- CPU registers after test.
- Work RAM region hash.
- VRAM hash.
- Audio RAM hash.
- Framebuffer hash.
- APU event log hash.
- Save-state file hash after normalizing header timestamps.

Hash algorithm: CRC32 for small in-cartridge checks, SHA-256 for external conformance reports.

## CPU Conformance

CPU tests must cover:

- Opcode decode for every valid opcode.
- Invalid opcode fault.
- Register reads and writes.
- All arithmetic flags.
- Branch conditions.
- Call, return, and stack behavior.
- Interrupt entry and `iret`.
- Misaligned memory faults.
- ROM write faults.
- MMIO read/write behavior.
- Cycle counts for each instruction family.
- Save-state restore after every instruction family.

Each CPU test cartridge should write a result record:

```text
u32 magic = "TRES"
u32 test_id
i32 status
u32 detail0
u32 detail1
u32 crc
```

`status = 0` means pass. Negative values use common error codes.

## Memory Conformance

Memory tests must verify:

- Work RAM read/write.
- VRAM aperture read/write.
- Audio RAM read/write.
- ROM read.
- ROM write fault.
- Cartridge RAM read/write.
- Bank slot switching.
- Zero-filled invalid bank mapping.
- Reserved MMIO behavior.

Memory tests must run with both default and custom cartridge memory layouts.

## GPU Conformance

GPU tests must compare output against the software renderer.

Required cases:

- Palette upload and RGB555 expansion.
- 1bpp, 2bpp, 4bpp, and 8bpp tile patterns.
- Tile layer scroll and wrap.
- Tile priority.
- Sprite priority.
- Sprite flip X/Y.
- Transparent index.
- Command buffer `CLEAR`.
- Command buffer `FILL_RECT`.
- Command buffer `BLIT`.
- Command buffer `UPLOAD`.
- Command buffer `SET_PALETTE`.
- Command buffer `DRAW_LINE`.
- Command buffer `DRAW_SPRITE`.
- Command buffer malformed stream errors.
- Shade pass with fixed-point math.

Framebuffer hashes must be collected for Wide, Classic, and Workbench modes.

## APU Conformance

Audio tests must compare event logs and rendered sample hashes.

Required cases:

- Wavetable playback at fixed frequency.
- Noise LFSR sequence.
- PCM playback.
- Volume.
- Pan.
- Master volume.
- Tracker pattern order.
- Tracker effects 0 through 10.
- Sound effect command streams.
- Save-state restore mid-note.

Audio sample hash window:

- Render exactly 48,000 stereo samples.
- Hash interleaved signed 16-bit little-endian output.

## Syscall Conformance

Syscall tests must verify:

- Valid argument behavior.
- Invalid argument errors.
- Permission errors.
- Register preservation.
- Return conventions.
- Debug syscall behavior in development mode.
- Release behavior for debug calls.

Every syscall ID listed in [Memory Map and System Calls](11-memory-map-and-system-calls.md) must have at least one test.

## Cartridge Validation Conformance

Validation tests must include:

- Valid minimal cartridge.
- Bad magic.
- Unsupported machine version.
- Unsupported profile.
- Missing `MANF`.
- Missing `CODE`.
- Bad CRC32.
- Chunk table out of bounds.
- Entry point outside executable memory.
- Bank size mismatch.
- Save size over limit.
- Unknown required manifest key.

Invalid cartridges must fail before CPU execution.

## Save-State Conformance

Save-state tests must verify:

- CPU restore.
- RAM restore.
- VRAM restore.
- APU restore.
- GPU register restore.
- Bank restore.
- Timer restore.
- Input frame boundary behavior.

Save-state equivalence test:

1. Run from reset to frame 120 with input log A.
2. Save state.
3. Continue to frame 240 and record hashes.
4. Restore state from frame 120.
5. Replay input log A from frame 120 to 240.
6. Compare hashes with step 3.

## Toolchain Conformance

Assembler tests:

- Every instruction encodes correctly.
- Labels relocate correctly.
- Out-of-range immediates fail.
- Debug line records map to addresses.

AsC compiler tests:

- Primitive types and layout.
- Function calls.
- Struct layout.
- Pointers and slices.
- Syscall wrappers.
- Fixed-point math.

Shade compiler tests:

- Valid shader compiles.
- Unbounded loop rejected.
- Too many instructions rejected.
- Fixed-point output matches reference.

Mira compiler tests:

- Event functions.
- Type inference.
- Fixed-capacity lists.
- Standard library wrappers.
- Beginner diagnostics.

Builder tests:

- Asset conversion.
- ROM bank allocation.
- Manifest generation.
- Cartridge CRC.
- Debug symbols.

## Debug Symbol Format

Debug symbols are stored in `SYMB` chunks.

`SYMB` payload:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `char[4]` | magic: `SYMB` |
| 4 | `u16` | major |
| 6 | `u16` | minor |
| 8 | `u32` | file table offset |
| 12 | `u32` | file count |
| 16 | `u32` | symbol table offset |
| 20 | `u32` | symbol count |
| 24 | `u32` | line table offset |
| 28 | `u32` | line count |

File record, 16 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | file ID |
| 4 | `u32` | path string offset |
| 8 | `u32` | path byte length |
| 12 | `u32` | flags |

Symbol record, 24 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | symbol ID |
| 4 | `u32` | name string offset |
| 8 | `u32` | address |
| 12 | `u32` | byte size |
| 16 | `u32` | kind |
| 20 | `u32` | file ID |

Line record, 20 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u32` | address |
| 4 | `u32` | byte size |
| 8 | `u32` | file ID |
| 12 | `u32` | line |
| 16 | `u16` | column |
| 18 | `u16` | flags |

## Debugger Correctness

The debugger must not change cartridge behavior except when:

- Paused.
- Single-stepping.
- Breakpoint traps.
- Watchpoints.
- Explicit debug syscalls.

When debugger is detached, a development build and a release build should produce the same VM-visible behavior unless debug assertions or logging are configured to trap.

## Conformance Report

Every implementation should produce a machine-readable report:

```toml
[implementation]
name = "runtime-name"
version = "0.1.0"
machine = "asmer-base"
spec = "0.2.0"

[results]
cpu = "pass"
memory = "pass"
gpu = "pass"
apu = "pass"
syscalls = "pass"
cartridge = "pass"
savestate = "pass"
toolchain = "pass"

[[hash]]
name = "gpu.tiles.basic"
sha256 = "..."
```

An implementation must not claim Base v0.2 compatibility unless all required groups pass.

