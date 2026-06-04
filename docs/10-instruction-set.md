# A16 Instruction Set

Status: normative draft v0.2  
Depends on: [Normative Decisions and ABI](09-normative-decisions-and-abi.md)

A16 is a 32-bit register virtual CPU with a 24-bit byte-addressed address space. It uses fixed 32-bit instruction words plus optional 32-bit extension words for full-width immediates.

## Encoding Rules

All instruction words are little-endian in memory.

The primary instruction word has this layout:

```text
31          24 23  20 19  16 15  12 11                  0
+-------------+------+------+------+----------------------+
| opcode u8   | A u4 | B u4 | C u4 | K u12                |
+-------------+------+------+------+----------------------+
```

Field use depends on the opcode.

| Format | Fields | Use |
| --- | --- | --- |
| `NONE` | opcode only | `nop`, `ret`, `halt` |
| `R` | A | one register |
| `RR` | A, B | two registers |
| `RRR` | A, B, C | three registers |
| `RK12` | A, signed K | register plus signed 12-bit immediate |
| `RRK12` | A, B, signed K | register, register, signed 12-bit immediate |
| `J24` | low 24 bits from A:B:C:K | signed PC-relative word offset |
| `U24` | low 24 bits from A:B:C:K | unsigned syscall, trap, or absolute value |
| `EXT32` | A plus following word | register plus full 32-bit immediate |

For `J24`, the 24-bit value is sign-extended, multiplied by 4, and added to the address of the next instruction. Branch targets are therefore 4-byte aligned.

For `U24`, the 24-bit value is unsigned.

## Register IDs

| ID | Register |
| ---: | --- |
| 0 | `r0` |
| 1 | `r1` |
| 2 | `r2` |
| 3 | `r3` |
| 4 | `r4` |
| 5 | `r5` |
| 6 | `r6` |
| 7 | `r7` |
| 8 | `r8` |
| 9 | `r9` |
| 10 | `r10` |
| 11 | `r11` |
| 12 | `r12` |
| 13 | `r13` |
| 14 | `r14` |
| 15 | `r15` |

`pc` and `flags` are not encoded as general registers.

## Flags

| Bit | Name | Meaning |
| ---: | --- | --- |
| 0 | Z | result is zero |
| 1 | N | result has sign bit set |
| 2 | C | carry or unsigned borrow |
| 3 | V | signed overflow |
| 4 | I | interrupts enabled |
| 5 | K | kernel mode |
| 6 | F | fault pending |
| 7 | T | trace mode |

Bits 8..31 are reserved and must read as zero in Base v0.2.

## Memory Access

- `ld8` zero-extends to 32 bits.
- `lds8` sign-extends to 32 bits.
- `ld16` zero-extends to 32 bits.
- `lds16` sign-extends to 32 bits.
- `ld32` loads a full word.
- `st8`, `st16`, and `st32` store low bits of the source register.
- Unaligned `ld16`, `ld32`, `st16`, and `st32` fault.
- Addresses are masked to 24 bits after effective address calculation in release mode.
- Development mode should trap high-address misuse when bits 24..31 are nonzero before masking.

Effective address for memory instructions:

```text
addr = (base_register + sign_extend(K12)) & 0x00FFFFFF
```

## Opcode Table

| Opcode | Mnemonic | Format | Cycles | Semantics |
| ---: | --- | --- | ---: | --- |
| `0x00` | `nop` | NONE | 1 | no operation |
| `0x01` | `halt` | NONE | 1 | stop cartridge until reset |
| `0x02` | `wait` | U24 | variable | wait for event ID |
| `0x03` | `trap` | U24 | 1 | enter debugger trap |
| `0x04` | `sys` | U24 | variable | invoke system call ID |
| `0x05` | `ei` | NONE | 1 | enable interrupts |
| `0x06` | `di` | NONE | 1 | disable interrupts |
| `0x07` | `iret` | NONE | 4 | return from interrupt |
| `0x10` | `mov` | RR | 1 | `A = B` |
| `0x11` | `ldi` | EXT32 | 2 | `A = next_word`; skip extension word |
| `0x12` | `ldk` | RK12 | 1 | `A = sign_extend(K12)` |
| `0x13` | `lea` | RRK12 | 1 | `A = B + sign_extend(K12)` |
| `0x18` | `ld8` | RRK12 | 2 | `A = u8[B + K]` |
| `0x19` | `lds8` | RRK12 | 2 | `A = i8[B + K]` |
| `0x1A` | `ld16` | RRK12 | 2 | `A = u16[B + K]` |
| `0x1B` | `lds16` | RRK12 | 2 | `A = i16[B + K]` |
| `0x1C` | `ld32` | RRK12 | 2 | `A = u32[B + K]` |
| `0x20` | `st8` | RRK12 | 2 | `u8[A + K] = low8(B)` |
| `0x21` | `st16` | RRK12 | 2 | `u16[A + K] = low16(B)` |
| `0x22` | `st32` | RRK12 | 2 | `u32[A + K] = B` |
| `0x28` | `add` | RRR | 1 | `A = B + C` |
| `0x29` | `addi` | RRK12 | 1 | `A = B + sign_extend(K12)` |
| `0x2A` | `sub` | RRR | 1 | `A = B - C` |
| `0x2B` | `subi` | RRK12 | 1 | `A = B - sign_extend(K12)` |
| `0x2C` | `mul` | RRR | 3 | `A = low32(B * C)` |
| `0x2D` | `div` | RRR | 12 | signed divide; divide by zero faults |
| `0x2E` | `mod` | RRR | 12 | signed remainder; divide by zero faults |
| `0x2F` | `neg` | RR | 1 | `A = -B` |
| `0x30` | `and` | RRR | 1 | `A = B & C` |
| `0x31` | `or` | RRR | 1 | `A = B | C` |
| `0x32` | `xor` | RRR | 1 | `A = B ^ C` |
| `0x33` | `not` | RR | 1 | `A = ~B` |
| `0x34` | `shl` | RRR | 1 | `A = B << (C & 31)` |
| `0x35` | `shr` | RRR | 1 | logical right shift |
| `0x36` | `sar` | RRR | 1 | arithmetic right shift |
| `0x37` | `shli` | RRK12 | 1 | `A = B << (K & 31)` |
| `0x38` | `shri` | RRK12 | 1 | logical right shift |
| `0x39` | `sari` | RRK12 | 1 | arithmetic right shift |
| `0x3A` | `rol` | RRR | 1 | rotate left |
| `0x3B` | `ror` | RRR | 1 | rotate right |
| `0x40` | `cmp` | RR | 1 | set flags from `A - B`; no write |
| `0x41` | `cmpi` | RK12 | 1 | set flags from `A - K`; no write |
| `0x42` | `test` | RR | 1 | set flags from `A & B`; no write |
| `0x48` | `jmp` | J24 | 2 | unconditional branch |
| `0x49` | `beq` | J24 | 1/2 | branch if Z |
| `0x4A` | `bne` | J24 | 1/2 | branch if not Z |
| `0x4B` | `blt` | J24 | 1/2 | signed less than |
| `0x4C` | `ble` | J24 | 1/2 | signed less or equal |
| `0x4D` | `bgt` | J24 | 1/2 | signed greater than |
| `0x4E` | `bge` | J24 | 1/2 | signed greater or equal |
| `0x4F` | `bcs` | J24 | 1/2 | branch if carry set |
| `0x50` | `bcc` | J24 | 1/2 | branch if carry clear |
| `0x58` | `call` | J24 | 4 | `r14 = next_pc`; branch |
| `0x59` | `callr` | R | 4 | `r14 = next_pc`; `pc = A & 0x00FFFFFC` |
| `0x5A` | `ret` | NONE | 4 | `pc = r14 & 0x00FFFFFC` |
| `0x5B` | `tail` | R | 2 | `pc = A & 0x00FFFFFC` |
| `0x60` | `push` | R | 2 | `r15 -= 4`; store A |
| `0x61` | `pop` | R | 2 | load A; `r15 += 4` |
| `0x62` | `enter` | RK12 | 4 | push `r13`; `r13 = r15`; `r15 -= K` |
| `0x63` | `leave` | NONE | 4 | `r15 = r13`; pop `r13` |
| `0x68` | `fmul` | RRR | 5 | Q16.16 multiply |
| `0x69` | `fdiv` | RRR | 16 | Q16.16 divide; divide by zero faults |
| `0x6A` | `ffloor` | RR | 1 | floor Q16.16 to integer |
| `0x6B` | `fceil` | RR | 1 | ceil Q16.16 to integer |
| `0x70` | `in` | RRK12 | 3 | read MMIO port |
| `0x71` | `out` | RRK12 | 3 | write MMIO port |
| `0x72` | `dma` | U24 | variable | start DMA channel or operation |

Opcodes not listed are invalid and must fault.

## Flag Behavior

Instructions that write integer results set Z and N. Arithmetic instructions also set C and V. Bitwise and load instructions clear C and V.

`cmp` and `cmpi` set flags as if a subtraction occurred but do not store the result.

`test` sets Z and N from `A & B` and clears C and V.

Branch instructions do not change flags.

## Division Semantics

`div` and `mod` are signed. They truncate toward zero.

Fault cases:

- Divisor is zero.
- `INT32_MIN / -1` overflows.

Unsigned division can be added later as a separate opcode. Base v0.2 compilers must synthesize unsigned division through library routines if needed.

## Fixed-Point Semantics

`fix16` is signed Q16.16.

`fmul`:

```text
A = (i64(B) * i64(C)) >> 16
```

`fdiv`:

```text
A = (i64(B) << 16) / i64(C)
```

Results wrap to 32 bits. Divide by zero faults.

## Interrupt Entry

On interrupt:

1. CPU clears I flag.
2. CPU pushes `flags`.
3. CPU pushes `pc`.
4. CPU jumps to the interrupt vector.

`iret` reverses this sequence.

Interrupt vector addresses are stored in the System ROM vector table and can be configured only by kernel mode.

## Wait Events

`wait` accepts these event IDs in U24:

| ID | Name |
| ---: | --- |
| 0 | `vblank` |
| 1 | `audio_buffer` |
| 2 | `input_frame` |
| 3 | `dma_complete` |

`wait` may yield control to the runtime. It must not advance cartridge-visible time except through the normal scheduler.

## Assembler Requirements

AASM must:

- Reject unaligned branch targets.
- Reject immediates outside opcode range.
- Emit extension words after `ldi`.
- Produce stable disassembly.
- Emit debug line records when source information is available.
- Support labels for `J24` targets.

## Minimum CPU Test Cases

A conforming runtime must test:

- Every opcode.
- Every branch condition.
- Flag behavior.
- Misaligned memory faults.
- ROM write faults.
- Divide by zero faults.
- Call and return behavior.
- Stack push/pop behavior.
- Interrupt entry and return.
- Save-state restore around every instruction family.
