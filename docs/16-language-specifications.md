# Language Specifications

Status: normative draft v0.2  
Depends on: [Normative Decisions and ABI](09-normative-decisions-and-abi.md), [A16 Instruction Set](10-instruction-set.md), [Memory Map and System Calls](11-memory-map-and-system-calls.md)

Asmer Base defines four languages:

- AASM: assembly language.
- AsC: C-like systems language.
- Shade: shader language.
- Mira: Python-like beginner language.

The first implementation does not need all compilers at once, but the language contracts are defined here so compiler work can proceed without guessing.

## Common Lexical Rules

Unless a language section overrides this:

- Source files are UTF-8.
- Line endings may be LF or CRLF.
- Identifiers use ASCII: `[A-Za-z_][A-Za-z0-9_]*`.
- Decimal, hexadecimal `0x`, and binary `0b` integer literals are supported.
- `_` may separate digits in numeric literals.
- Strings use double quotes and support `\n`, `\r`, `\t`, `\\`, `\"`, and `\xNN`.
- Comments are language-specific.

## Common Primitive Types

| Type | Size | Alignment | Meaning |
| --- | ---: | ---: | --- |
| `bool` | 1 | 1 | `0` false, `1` true |
| `u8` / `i8` | 1 | 1 | integer |
| `u16` / `i16` | 2 | 2 | integer |
| `u32` / `i32` | 4 | 4 | integer |
| `fix16` | 4 | 4 | signed Q16.16 |
| `ptr<T>` | 4 | 4 | 24-bit virtual pointer in low bits |

All languages must use the ABI layout from [Normative Decisions and ABI](09-normative-decisions-and-abi.md).

## AASM

AASM maps directly to A16 instructions.

### AASM Files

Extension: `.aasm`.

Line comment: `;`.

### AASM Grammar

```ebnf
file        = { statement } ;
statement   = label | directive | instruction | empty ;
label       = identifier ":" ;
directive   = "." identifier { operand } ;
instruction = mnemonic { operand } ;
operand     = register | immediate | identifier | memory | string ;
memory      = "[" register [ ("+" | "-") immediate ] "]" ;
immediate   = integer | character ;
```

### Required Directives

| Directive | Meaning |
| --- | --- |
| `.section name` | switch section: `code`, `data`, `rodata`, `bss` |
| `.global name` | export symbol |
| `.extern name` | import symbol |
| `.func name` | start function symbol |
| `.end` | end current function |
| `.align n` | align to power-of-two byte boundary |
| `.byte values...` | emit bytes |
| `.half values...` | emit 16-bit values |
| `.word values...` | emit 32-bit values |
| `.space n` | reserve zeroed bytes |
| `.string "text"` | emit UTF-8 bytes plus zero |
| `.const name value` | define numeric constant |
| `.include "path"` | include source |

### AASM Instruction Syntax

Canonical form follows opcode semantics:

```asm
add r0, r1, r2
addi r0, r1, 12
ld32 r0, [r1 + 4]
st32 [r1 + 4], r0
call update
sys 0x000200
```

Assembler aliases are allowed:

| Alias | Expands to |
| --- | --- |
| `li rA, value` | `ldk` if value fits K12, else `ldi` |
| `b label` | `jmp label` |
| `ret rA` | `mov r0, rA`; `ret` |
| `push {r4-r7}` | multiple `push` in ascending register order |
| `pop {r4-r7}` | multiple `pop` in descending register order |

### AASM Object Requirements

The assembler must output:

- Code section bytes.
- Data section bytes.
- Symbol table.
- Relocation records.
- Debug line records.

Relocation types:

| Type | Meaning |
| --- | --- |
| `REL_J24` | PC-relative branch target |
| `REL_ABS24` | 24-bit virtual address |
| `REL_ABS32` | 32-bit value |
| `REL_CALL` | PC-relative function call |

## AsC

AsC is the main systems language. Extension: `.asc`.

### AsC Comments

```c
// line comment
/* block comment */
```

### AsC File Structure

```ebnf
file        = { import | declaration } ;
import      = "import" module_name ";" ;
declaration = function | struct_decl | enum_decl | global_decl | const_decl ;
```

### AsC Types

```ebnf
type = primitive
     | "ptr" "<" type ">"
     | "array" "<" type "," integer ">"
     | "slice" "<" type ">"
     | identifier ;
```

Required derived types:

- `ptr<T>`: raw pointer.
- `slice<T>`: `{ ptr<T> data; u32 len; }`.
- `array<T, N>`: inline fixed array.

### AsC Functions

```c
fn name(arg: Type, arg2: Type) -> Type {
    return value;
}
```

Void return omits `-> Type`.

The compiler may accept this C-like alternative for familiarity:

```c
fn update(ptr<Player> p) {
}
```

Canonical documentation should use the `name: Type` form for arguments.

### AsC Statements

Required statements:

- Block `{ ... }`.
- Variable declaration: `let name: Type = expr;`.
- Mutable declaration: `var name: Type = expr;`.
- Assignment.
- `if` / `else`.
- `while`.
- `for name in range(start, end)`.
- `break`.
- `continue`.
- `return`.
- `defer` is not in Base v0.2.

### AsC Expressions

Operators, highest precedence first:

1. calls, indexing, field access, pointer dereference.
2. unary `!`, `~`, `-`, `&`, `*`.
3. `*`, `/`, `%`.
4. `+`, `-`.
5. `<<`, `>>`.
6. `<`, `<=`, `>`, `>=`.
7. `==`, `!=`.
8. `&`.
9. `^`.
10. `|`.
11. `&&`.
12. `||`.

No implicit narrowing conversions are allowed. Widening integer conversions are allowed when no sign ambiguity exists. Other conversions require `cast<T>(expr)`.

### AsC Memory

Required allocation forms:

- Static globals.
- Stack locals.
- Explicit arenas through `mem.Arena`.
- Fixed pools through `mem.Pool<T, N>`.

The Base standard library must not allocate hidden heap memory in `update` or `draw` helpers.

### AsC Standard Library Surface

The standard library is a typed wrapper over syscalls and MMIO.

Required modules:

| Module | Required APIs |
| --- | --- |
| `input` | `poll`, `down`, `pressed`, `released`, `axis`, `pointer` |
| `gfx` | `set_mode`, `clear`, `present`, `sprite`, `tilemap_set`, `tilemap_scroll`, `palette_set`, `command_submit` |
| `audio` | `sfx_play`, `sfx_stop`, `music_play`, `music_stop`, `set_master` |
| `save` | `info`, `read`, `write`, `flush`, `clear` |
| `debug` | `log`, `assert`, `marker_begin`, `marker_end`, `breakpoint` |
| `mem` | `copy`, `fill`, `cmp`, `Arena`, `Pool` |
| `math` | fixed-point helpers, min, max, clamp, abs |

### AsC Entry Point

Every game cartridge must define one of:

```c
fn main() {
}
```

or:

```c
fn on_start() {}
fn on_update() {}
fn on_draw() {}
```

If event functions are used, the AsC runtime library supplies the main loop.

### AsC Undefined Behavior Policy

Base v0.2 avoids C-style undefined behavior.

Required behavior:

- Signed overflow wraps.
- Null pointer dereference faults.
- Out-of-range array access faults in development mode and is unchecked in release mode unless bounds checking is enabled.
- Division by zero faults.
- Invalid enum values are allowed at runtime but tools should warn.

## Shade

Shade is the G1 shader language. Extension: `.shade`.

### Shade Program Shape

```glsl
shader name {
    uniform fixed amount;

    fragment color main(vec2 uv, color src) {
        return src;
    }
}
```

Every shader must define exactly one `fragment color main(vec2 uv, color src)`.

### Shade Types

| Type | Runtime representation |
| --- | --- |
| `bool` | 0 or 1 |
| `int` | i32 |
| `uint` | u32 |
| `fixed` | Q8.8 in i32 |
| `vec2` | two `fixed` |
| `vec3` | three `fixed` |
| `vec4` | four `fixed` |
| `color` | alias of `vec4`, channels 0..1 |
| `sampler2d` | asset or framebuffer reference |

`float` is not part of Base v0.2 Shade. Documentation examples should use `fixed`.

### Shade Limits

The compiler must reject:

- Recursion.
- Dynamic allocation.
- Unbounded loops.
- More than 256 IR instructions.
- More than 32 uniform words.
- Texture sampling outside declared resources.
- Function pointers.
- Host GPU extensions.

Loops must be of the form:

```glsl
for (int i = 0; i < CONST; i = i + 1) {
}
```

where `CONST` is a compile-time integer no greater than 64.

### Shade Built-ins

| Built-in | Meaning |
| --- | --- |
| `pixel_pos()` | current pixel as `ivec2` |
| `screen_size()` | logical display size as `ivec2` |
| `frame_index()` | current frame as `uint` |
| `palette_read(index)` | RGB555 palette entry as `color` |
| `palette_nearest(color)` | nearest palette index |
| `texel(sampler, uv)` | nearest texture sample |
| `dither2x2(pos, value)` | deterministic ordered dither |
| `mix(a, b, t)` | linear interpolation |
| `clamp(x, lo, hi)` | clamp |

## Mira

Mira is the beginner language. Extension: `.mira`.

Mira is Python-like, but it is not Python. It compiles to Asmer IR and then A16 code.

### Mira Layout

- Indentation is significant.
- One statement per line.
- Blocks begin after `:`.
- Comments begin with `#`.

### Mira Program Shape

```python
def on_start():
    pass

def on_update():
    pass

def on_draw():
    pass
```

Required event functions:

- `on_start`: optional, called once.
- `on_update`: optional, called once per frame before draw.
- `on_draw`: optional, called once per frame after update.

If a file defines `main`, it may control the loop manually.

### Mira Types

Mira performs static type inference.

Required types:

- `Bool`.
- `Int` maps to `i32`.
- `UInt` maps to `u32`.
- `Fixed` maps to `fix16`.
- `String` is UTF-8 slice.
- `List[T, N]` fixed-capacity list.
- `Record` through simple classes.

No arbitrary precision integers. No host Python objects.

### Mira Syntax

```ebnf
file      = { statement } ;
statement = func | class | assign | if | while | for | return | expr ;
func      = "def" identifier "(" [ params ] ")" ":" block ;
class     = "class" identifier ":" block ;
assign    = identifier "=" expr ;
if        = "if" expr ":" block [ "else" ":" block ] ;
while     = "while" expr ":" block ;
for       = "for" identifier "in" expr ":" block ;
return    = "return" [ expr ] ;
block     = newline indent { statement } dedent ;
```

### Mira Standard Library

Beginner aliases wrap the same APIs:

| Module | Required calls |
| --- | --- |
| `screen` | `clear`, `present`, `set_mode` |
| `sprite` | `draw`, `animate` |
| `map` | `load`, `draw`, `solid_at` |
| `input` | `down`, `pressed`, `released`, `axis`, `pointer` |
| `sound` | `play`, `stop`, `music`, `music_stop` |
| `save` | `get`, `set`, `flush` |
| `debug` | `log`, `watch` |

### Mira Limits

The compiler must enforce:

- No reflection.
- No monkey patching.
- No dynamic import.
- No exceptions in Base v0.2.
- No unbounded lists.
- No recursion unless explicitly enabled by project setting.
- No implicit allocation inside `on_update` or `on_draw` unless capacity is statically known.

### Mira Error Style

Diagnostics should be written for beginners:

- Point at the exact token or indentation.
- Explain expected syntax.
- Suggest a nearby asset or function name on typo.
- Avoid exposing A16 internals unless advanced mode is enabled.

## Interlanguage Calls

Allowed:

- AsC calls AASM through `extern`.
- AASM calls AsC symbols using the ABI.
- Mira calls exported AsC functions marked `mira_safe`.
- AsC and Mira configure Shade shaders through `gfx` and `shade` APIs.

Not allowed in Base v0.2:

- Shade calling CPU functions.
- Runtime dynamic linking of cartridge modules.
- Mira directly manipulating raw pointers.

## Debug Information

All compilers should emit debug records mapping:

- Source file.
- Line.
- Column.
- Symbol.
- Generated A16 address range.
- Local variable stack/register location where available.

Debug symbols are stored in the `SYMB` cartridge chunk.

## Compiler Implementation Order

Required order for a practical first implementation:

1. AASM assembler.
2. A16 linker and cartridge packer.
3. Minimal AsC compiler.
4. Shade compiler for one fragment pass.
5. Mira compiler for event functions.

This order lets the emulator and tools be tested before all high-level language features exist.

