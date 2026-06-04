# CPU, RAM, and ROM

Status: design context. For implementation details, use [Normative Decisions and ABI](09-normative-decisions-and-abi.md), [A16 Instruction Set](10-instruction-set.md), and [Memory Map and System Calls](11-memory-map-and-system-calls.md).

The CPU is the center of the fantasy computer. It should be easy to emulate, easy to compile to, and pleasant to inspect in a debugger. It should feel lower-level than a scripting VM, but simpler than a real modern CPU.

Working CPU name: A16.

The name reflects the 16 MiB address space, not a 16-bit arithmetic limit. The CPU uses 32-bit registers because that makes C-like compilation, fixed-point math, indexing, and tool development much simpler.

## CPU Goals

- Deterministic execution.
- Fast portable interpreter.
- Simple instruction decoding.
- Friendly assembly language.
- Good target for AsC and Mira compilers.
- No mandatory floating point.
- Debuggable call stacks.
- Stable cycle accounting.
- Enough power for games without becoming a general-purpose modern CPU.

## Register Model

| Register | Purpose |
| --- | --- |
| `r0` to `r11` | General-purpose registers |
| `r12` | Temporary register reserved by calling convention |
| `r13` | Frame/base pointer by convention |
| `r14` | Link register by convention |
| `r15` | Stack pointer by convention |
| `pc` | Program counter |
| `flags` | Zero, negative, carry, overflow, interrupt, fault flags |

All general-purpose registers are 32-bit. Memory addresses use the low 24 bits. Arithmetic wraps unless the instruction explicitly checks overflow.

There is no hardwired zero register. This keeps beginner-facing debugging clearer: every general register behaves like a normal register.

## Data Types

The CPU understands bytes, halfwords, words, and fixed-point conventions.

| Type | Size | Notes |
| --- | --- | --- |
| `u8` / `i8` | 8 bits | Bytes, palette indices, small counters |
| `u16` / `i16` | 16 bits | Tiles, coordinates, packed data |
| `u32` / `i32` | 32 bits | Registers, addresses, integer math |
| `fix16` | 32 bits | Signed Q16.16 fixed-point convention |
| `ptr` | 24-bit logical address stored in 32-bit register | Upper bits must be zero or ignored by address masking |

Floating point is not part of the base CPU. If future tooling offers floats in a high-level language, they should compile to fixed-point or a software library unless a profile explicitly adds floating-point behavior.

## Endianness

Asmer is little-endian.

Multi-byte values in RAM, ROM, save states, and cartridges use little-endian encoding. This keeps the virtual machine independent from host endianness.

## Address Space

The CPU has a 24-bit byte-addressed address space:

```text
0x000000 - 0xFFFFFF
```

Total visible address space: 16 MiB.

The CPU stores addresses in 32-bit registers. Addressing instructions mask or validate the low 24 bits according to the instruction. Debug builds should detect accidental high-bit use.

## Draft Memory Map

| Range | Size | Region |
| --- | ---: | --- |
| `0x000000 - 0x07FFFF` | 512 KiB | Work RAM |
| `0x080000 - 0x0BFFFF` | 256 KiB | VRAM aperture |
| `0x0C0000 - 0x0CFFFF` | 64 KiB | Audio RAM and APU registers |
| `0x0D0000 - 0x0DFFFF` | 64 KiB | Memory-mapped I/O |
| `0x0E0000 - 0x0FFFFF` | 128 KiB | System ROM window |
| `0x100000 - 0x1FFFFF` | 1 MiB | Cartridge RAM / save window |
| `0x200000 - 0x7FFFFF` | 6 MiB | Fixed cartridge ROM window |
| `0x800000 - 0xFFFFFF` | 8 MiB | Banked cartridge ROM / asset window |

This map is deliberately compact. The base machine should be able to support meaningful games while still making memory management a real design concern.

## Work RAM

Work RAM is general mutable memory for:

- Stack.
- Heap or arenas.
- Game state.
- Runtime buffers.
- Decompressed assets.
- Temporary build data inside OS tools.

Draft rule: cartridge code should not assume the whole 512 KiB is free. The OS and runtime reserve small regions for system services. The exact reserved layout should be specified before implementation.

Recommended memory culture:

- Prefer arenas and fixed pools.
- Prefer explicit asset lifetime.
- Avoid hidden unbounded allocation.
- Keep memory visible in tools.

## ROM

ROM contains cartridge code and assets. It is read-only from cartridge code.

The fixed ROM window should contain:

- Cartridge header.
- Manifest.
- Main executable module.
- Export table.
- Critical boot assets.
- Small standard metadata.

The banked ROM window should contain:

- Large sprite sheets.
- Tile sets.
- Maps.
- Music.
- Samples.
- Dialogue.
- Extra compiled modules.

Bank switching is controlled through memory-mapped registers or system calls. AsC and Mira should hide most bank switching for normal users, but AASM should be able to control it directly.

## Cartridge RAM And Save RAM

Cartridge RAM is mutable memory associated with a cartridge. Some of it may be persistent save data.

Draft split:

- Volatile cartridge RAM: optional working expansion.
- Persistent save RAM: declared in cartridge manifest.

Save data should be schema-versioned. The OS should refuse unsafe save migration unless the cartridge declares a migration path.

## Instruction Encoding

Draft direction: fixed 32-bit instruction words, with optional immediate extension words.

Reasons:

- Simple decoding.
- Easier debugging.
- Easier compiler backend.
- Better interpreter dispatch.
- Stable disassembly.
- Less complexity than dense variable-length encodings.

The cost is larger code size. In a 16 MiB address space, this is acceptable for a first version.

## Instruction Families

| Family | Examples | Purpose |
| --- | --- | --- |
| Move/load | `mov`, `ldi`, `ld8`, `ld16`, `ld32` | Register and memory reads |
| Store | `st8`, `st16`, `st32` | Memory writes |
| Arithmetic | `add`, `sub`, `mul`, `div`, `mod`, `neg` | Integer math |
| Fixed-point | `fmul`, `fdiv`, `floor`, `ceil` | Q16.16 helpers |
| Bitwise | `and`, `or`, `xor`, `not`, `shl`, `shr`, `sar`, `rol`, `ror` | Packed data and flags |
| Compare | `cmp`, `test` | Set flags |
| Branch | `jmp`, `beq`, `bne`, `blt`, `bgt`, `ble`, `bge` | Control flow |
| Calls | `call`, `ret`, `tail` | Functions |
| Stack | `push`, `pop`, `enter`, `leave` | Calling convention support |
| System | `sys`, `trap`, `wait`, `halt` | OS and debugger interaction |
| Device | `in`, `out`, `dma` | Controlled device interaction |

The first implementation should keep the instruction set small. Add instructions only when they clearly simplify compilers, games, or emulation.

## Cycle Model

The cycle model should be simple enough for users to reason about.

Draft approach:

- Most register-register ALU instructions: 1 cycle.
- Simple loads and stores: 2 cycles plus wait states for special memory.
- Branches: 1 cycle if not taken, 2 cycles if taken.
- Multiplication: 3 cycles.
- Division: 12 cycles.
- System calls: variable but bounded and documented.
- DMA: device-owned transfer cost, visible in profiler.

This model is not meant to imitate real hardware perfectly. It is meant to create useful budgets and predictable performance.

## Interrupts

Draft interrupt sources:

- Reset.
- VBlank.
- Timer.
- Audio buffer.
- Input event.
- DMA complete.
- Debug trap.
- Fault.

Interrupts should be optional for beginner code. The OS and AsC runtime can provide frame callbacks. AASM users can install explicit interrupt handlers.

## Faults

The CPU should fault on:

- Invalid instruction.
- Misconfigured system call.
- Execute from non-executable memory.
- Write to ROM.
- Privileged register access from cartridge mode.
- Stack overflow if guard pages are enabled.
- Debug breakpoint.

In release cartridges, faults should produce a clear OS error screen. In development, they should open the debugger at the faulting instruction.

## Calling Convention

Draft convention:

- `r0` to `r3`: argument and return registers.
- `r4` to `r11`: callee-saved registers.
- `r12`: scratch temporary.
- `r13`: frame pointer.
- `r14`: link register.
- `r15`: stack pointer.

This gives compilers a straightforward target and makes mixed AsC/AASM code possible.

## AASM Example

This is documentation syntax only, not an implemented assembler.

```asm
.func tick
    ; r0 = player pointer
    ld16 r1, [r0 + player.x]
    ld16 r2, [r0 + player.vx]
    add  r1, r1, r2
    st16 [r0 + player.x], r1
    ret
.end
```

## CPU Design Rules For Future Work

- Do not add hidden host-dependent behavior.
- Do not require JIT for performance.
- Do not let high-level languages depend on undefined CPU behavior.
- Keep disassembly stable.
- Keep invalid states debuggable.
- Keep the cycle model visible to users.
