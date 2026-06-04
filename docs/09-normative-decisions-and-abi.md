# Normative Decisions and ABI

Status: normative draft v0.2  
Applies to: Asmer Base profile  
Supersedes: earlier "draft", "open", and "to be finalized" notes when there is a conflict.

This document closes the implementation-blocking decisions from the first documentation pass. Future agents should treat these values as the contract for the first emulator, assembler, compiler, tools, and conformance tests.

## Product Names

| Item | Normative name |
| --- | --- |
| Fantasy computer | Asmer |
| Base compatibility profile | Asmer Base |
| Virtual CPU | A16 |
| Virtual GPU | G1 |
| Audio unit | Pulse8 APU |
| System ROM / OS | Asmer OS |
| Assembly language | AASM |
| C-like language | AsC |
| Shader language | Shade |
| Python-like language | Mira |
| Cartridge extension | `.asmcart` |

The names may be rebranded later, but implementation documents should use these names until a new versioned decision replaces them.

## Reference Implementation Decision

The first reference runtime core must be written in C11.

Required properties:

- No mandatory host assembly.
- No mandatory JIT.
- No mandatory writable executable memory.
- No dependency on host pointer size.
- No undefined signed overflow in VM behavior.
- Stable C ABI for embedding.
- Clean WebAssembly build target.

Optional ports may wrap the C11 core from C++, Rust, Zig, Swift, Kotlin, JavaScript, or another host language. Those wrappers must not change virtual machine behavior.

## Build System Decision

The first implementation should use CMake for the portable core and test runner.

Rationale:

- CMake is available on Windows, Linux, and macOS.
- It can produce native builds and feed WebAssembly toolchains.
- It does not constrain mobile wrappers.
- It is familiar to future implementers.

This is a documentation decision only; no build files exist yet.

## Base Profile Constants

| Constant | Value |
| --- | ---: |
| Machine version | `0.2.0` |
| CPU address width | 24 bits |
| CPU register width | 32 bits |
| Address space | 16 MiB |
| Work RAM | 512 KiB |
| VRAM | 256 KiB |
| Audio RAM | 64 KiB |
| I/O region | 64 KiB |
| System ROM window | 128 KiB |
| Cartridge RAM window | 1 MiB |
| Fixed cartridge ROM window | 6 MiB |
| Banked cartridge ROM window | 8 MiB |
| CPU clock | 18,000,000 cycles per second |
| Frame rate | 60 Hz |
| CPU budget per frame | 300,000 cycles |
| Audio output rate | 48,000 Hz |
| Audio sample format | signed 16-bit stereo |
| Endianness | little-endian |

## Required Display Modes

Asmer Base has three required logical display modes.

| Mode | ID | Resolution | Use |
| --- | ---: | ---: | --- |
| Wide | 0 | 320 x 180 | Default game mode |
| Classic | 1 | 256 x 240 | Console-style games |
| Workbench | 2 | 400 x 225 | OS tools and editors |

The earlier Tiny and Tall modes are not required in Base v0.2. Mobile platforms should support rotation, touch controls, safe-area handling, and host scaling around these logical modes. Additional modes belong to a future profile.

## Color Decision

The master palette uses RGB555.

Encoding:

```text
bit 14..10: red   0..31
bit  9.. 5: green 0..31
bit  4.. 0: blue  0..31
```

Palette entry storage is 16-bit little-endian. Host adapters expand RGB555 to host RGB888 during presentation with this exact conversion:

```text
rgb8 = (rgb5 << 3) | (rgb5 >> 2)
```

The active palette has 256 entries. Palette index `0` is transparent by convention for sprites and selected layers, but each GPU layer can override transparency behavior.

## Numeric Decision

The base CPU and gameplay languages do not require hardware floating point.

Required numeric behavior:

- Integer arithmetic is 32-bit two's-complement wrapping unless an instruction explicitly reports overflow.
- Gameplay fixed-point uses signed Q16.16 in a 32-bit word.
- Shade uses deterministic fixed-point semantics in Base v0.2, even when the syntax resembles GLSL.
- Host floating point may be used internally by tools, but not to define runtime-visible cartridge behavior.

## Mira Compilation Decision

Mira compiles to Asmer IR, then to A16 object code.

Mira is not interpreted by host Python and is not Python-compatible. It is a small statically analyzable language with Python-like syntax.

## Runtime Execution Decision

The reference runtime must implement an interpreter first.

Allowed later optimizations:

- Direct-threaded interpreter dispatch where portable.
- Static ahead-of-time translation as a build-time tool.
- Host-specific SIMD for rendering or audio.
- Host GPU acceleration for G1.

Disallowed as Base requirements:

- JIT-only execution.
- Host-native cartridge plugins.
- Runtime code generation required for correctness.

## Virtual Machine ABI

The ABI defines how code calls functions, invokes system calls, and shares data between languages.

### Registers

| Register | ABI role |
| --- | --- |
| `r0` | argument 0, return value 0 |
| `r1` | argument 1, return value 1 |
| `r2` | argument 2, return value 2 |
| `r3` | argument 3, return value 3 |
| `r4` to `r11` | callee-saved |
| `r12` | caller-saved scratch |
| `r13` | frame pointer |
| `r14` | link register |
| `r15` | stack pointer |
| `pc` | program counter |
| `flags` | condition and control flags |

### Stack

- Stack grows downward.
- Stack pointer is 4-byte aligned at all public call boundaries.
- The caller pushes arguments beyond `r0` to `r3` right-to-left.
- The callee may use `r13` as a frame pointer.
- Interrupt handlers must preserve all general registers unless documented otherwise.

### Function Calls

Function call contract:

1. Caller places up to four 32-bit arguments in `r0` to `r3`.
2. Caller pushes remaining arguments on the stack.
3. Caller executes `call target`.
4. Callee returns primary result in `r0`.
5. Callee returns secondary result in `r1` when needed.
6. Callee preserves `r4` to `r11`, `r13`, and `r15`.
7. Caller assumes `r0` to `r3`, `r12`, `r14`, and flags may change.

### System Calls

System calls use the same argument registers.

Return convention:

- `r0 = 0` means success unless the syscall returns a value by definition.
- Negative `i32` in `r0` means an error code.
- Additional return values use `r1`, `r2`, and `r3`.
- Syscalls may clobber `r0` to `r3`, `r12`, and flags.
- Syscalls must preserve `r4` to `r11`, `r13`, and `r15`.

### Data Layout

AsC, Mira-generated code, and AASM modules share this layout:

- `u8` and `i8`: alignment 1.
- `u16` and `i16`: alignment 2.
- `u32`, `i32`, `fix16`, and pointers: alignment 4.
- Struct fields are laid out in declaration order.
- Field padding is inserted to satisfy field alignment.
- Struct size is rounded up to the largest field alignment.
- Enums use `i32` unless explicitly declared smaller.
- Pointers are stored as 32-bit values; only the low 24 bits are an address.

### Text Encoding

Runtime strings use UTF-8 bytes with explicit length. Null-terminated strings are allowed only where an API explicitly says so.

The OS font system must support at least printable ASCII for Base v0.2. Full Unicode display is a tooling and Plus-profile concern.

## Privilege Levels

The VM has two privilege modes:

| Mode | Purpose |
| --- | --- |
| Kernel | System ROM, OS, privileged device setup |
| Cartridge | User cartridge code |

Cartridge code cannot:

- Write System ROM.
- Access privileged MMIO registers.
- Change protected interrupt vectors directly.
- Read or write another cartridge's save data.
- Access host files directly.

Kernel code can expose controlled services through syscalls.

## Compatibility Rule

A cartridge declares:

- Required machine version.
- Required compatibility profile.
- Required OS API version.
- Required language/runtime feature flags.

The runtime must refuse launch when a required feature is unavailable. It must not silently approximate missing required behavior.

## Implementation Stop Condition

An implementation of Base v0.2 is minimally complete when it can:

1. Load a valid `.asmcart`.
2. Execute A16 code deterministically.
3. Provide the Base memory map.
4. Draw G1 tile, sprite, framebuffer, and command-buffer output.
5. Play Pulse8 audio.
6. Handle input through the defined input API.
7. Run required syscalls.
8. Save and load declared save data.
9. Serialize and restore save states.
10. Pass the conformance tests described in [Debugging, Testing, and Conformance](18-debugging-testing-conformance.md).

