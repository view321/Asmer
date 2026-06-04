# Languages

Status: design context. For implementation details, use [Language Specifications](16-language-specifications.md).

Asmer has four language layers. They are designed for different users, but they should compile toward the same machine model.

Working names:

- AASM: assembly-like low-level language.
- AsC: C-like statically compiled systems language.
- Shade: GLSL-like shader language.
- Mira: Python-like beginner language.

These names are placeholders. The language roles matter more than the names.

## Language Ladder

| Language | Audience | Output | Main purpose |
| --- | --- | --- | --- |
| AASM | Low-level programmers, compiler output | A16 machine code | Maximum control |
| AsC | Game and systems programmers | A16 machine code | Main compiled language |
| Shade | Graphics programmers | GPU shader bytecode or IR | Retro visual effects |
| Mira | Beginners, designers, educators | A16 bytecode through compiler pipeline | Easy scripting and apps |

The ladder should be progressive. A user can start in Mira, inspect generated AsC or AASM later, and gradually learn lower levels.

## Shared Concepts

All languages should share:

- Asset names.
- Module names.
- Basic numeric types.
- Coordinate conventions.
- Color and palette IDs.
- Sprite IDs.
- Tile map IDs.
- Input action names.
- OS API concepts.

This avoids the feeling that each language is a separate product.

## AASM

AASM is the assembly-like language for the virtual CPU. It should expose registers, labels, memory addressing, constants, macros, sections, and debug symbols.

### AASM Goals

- One-to-one mapping to CPU instructions where practical.
- Stable disassembly.
- Good diagnostics.
- Helpful macro system.
- Usable for boot code, hot loops, and learning.
- Simple enough to implement before the higher-level languages are complete.

### AASM Features

- Labels.
- Local labels.
- Constants.
- Struct offsets.
- Include files.
- Macro definitions.
- Sections for code, data, rodata, and vectors.
- Debug line mapping.
- Conditional assembly only if needed.

### AASM Example

```asm
.section code

.func main
    call init_player

frame:
    sys input.poll
    call update_player
    call draw_scene
    wait vblank
    jmp frame
.end
```

### AASM Design Limits

AASM should not become a second high-level language. Keep macros useful but bounded. If users need complex program structure, AsC should be the better choice.

## AsC

AsC is the main statically compiled language. It should feel familiar to C programmers, but it does not need to preserve every C feature.

### AsC Goals

- Compile predictably to A16 machine code.
- Provide typed access to all systems.
- Avoid undefined behavior where possible.
- Support manual memory control.
- Provide zero-cost or low-cost abstractions.
- Be comfortable for game loops, tools, and libraries.

### AsC Core Types

| Type | Purpose |
| --- | --- |
| `bool` | Boolean |
| `u8`, `u16`, `u32` | Unsigned integers |
| `i8`, `i16`, `i32` | Signed integers |
| `fix16` | Q16.16 fixed-point |
| `char` | 8-bit text unit |
| `ptr<T>` | Typed pointer |
| `array<T, N>` | Fixed-size array |
| `slice<T>` | Pointer plus length |
| `struct` | Data grouping |
| `enum` | Named integer set |

Floating point should not be part of base AsC unless the CPU or standard library defines deterministic behavior.

### AsC Memory Model

AsC should support:

- Stack allocation.
- Static allocation.
- Explicit arenas.
- Fixed pools.
- Optional heap through OS service.

AsC should discourage hidden allocations in frame-critical code. The compiler and tools should be able to warn about accidental allocation inside update and draw loops.

### AsC API Areas

| Module | Purpose |
| --- | --- |
| `cpu` | Intrinsics, cycle counters, interrupts |
| `mem` | Copy, fill, arenas, pools |
| `gfx` | Tile maps, sprites, palettes, command buffers |
| `shade` | Shader loading and uniforms |
| `snd` | Sound effects, instruments, music |
| `input` | Actions, raw buttons, touch, pointer |
| `fs` | Cartridge files and save data |
| `os` | App lifecycle, shell, dialogs inside Asmer OS |
| `debug` | Logging, assertions, profiler markers |

### AsC Example

```c
import gfx;
import input;

struct Player {
    fix16 x;
    fix16 y;
    i16 sprite;
};

fn update_player(ptr<Player> p) {
    if (input.down("left")) {
        p->x -= fix16(1);
    }
    if (input.down("right")) {
        p->x += fix16(1);
    }
}

fn main() {
    Player player = { fix16(80), fix16(80), 0 };

    while (true) {
        input.poll();
        update_player(&player);
        gfx.clear(0);
        gfx.sprite(player.sprite, player.x, player.y);
        gfx.present();
    }
}
```

This is documentation syntax only. The final AsC grammar should be specified before compiler work begins.

### AsC Differences From C

Draft differences:

- No preprocessor as C has it.
- No undefined signed overflow.
- No implicit int.
- No pointer arithmetic without explicit opt-in.
- No host system calls.
- No platform-dependent type sizes.
- Modules instead of textual headers.
- Fixed build target: Asmer.

## Shade

Shade is the graphics language. It looks like a small GLSL dialect but targets the virtual GPU, not the host GPU directly.

### Shade Goals

- Palette and post-process effects.
- Sprite and tile material variation.
- Deterministic visual output.
- Easy compile-time validation.
- Small enough for CPU fallback.

### Shade Types

Draft types:

- `bool`.
- `int`.
- `uint`.
- `fixed`.
- `fixed` for deterministic Base v0.2 shader math.
- `vec2`, `vec3`, `vec4`.
- `ivec2`, `ivec3`, `ivec4`.
- `color`.
- `sampler2d`.
- Fixed-size arrays.

### Shade Built-ins

Possible built-ins:

- `pixel_pos`.
- `screen_size`.
- `frame_index`.
- `palette_read`.
- `palette_map`.
- `texel`.
- `dither`.
- `posterize`.
- `nearest`.
- `noise8` with deterministic seed.

### Shade Example

```glsl
shader damage_flash {
    uniform color flash;
    uniform fixed amount;

    fragment color main(vec2 uv, color src) {
        return mix(src, flash, amount);
    }
}
```

### Shade Limits

The compiler should reject:

- Unbounded loops.
- Recursion.
- Dynamic allocation.
- Host-specific extensions.
- Texture sampling outside declared resources.
- Excessive instruction count for the selected profile.

## Mira

Mira is the Python-like language for people who want to make games and apps without learning low-level programming first.

Mira should be friendly, but it should not be a full Python clone. A full Python runtime would be too complex for the machine and would weaken deterministic performance.

### Mira Goals

- Indentation-based readable syntax.
- Small standard library.
- Helpful errors.
- No pointers.
- No manual memory management.
- Simple game loop model.
- Good access to sprites, sounds, maps, and input.
- Compiled output, not host Python execution.

### Mira Features

- Variables.
- Functions.
- Records or simple classes.
- Lists with explicit size limits.
- Dictionaries only if bounded and deterministic.
- `if`, `while`, `for`.
- Modules.
- Event functions such as `on_start`, `on_update`, and `on_draw`.
- Asset references by name.
- Optional type annotations.

### Mira Example

```python
player_x = 80
player_y = 80

def on_update():
    global player_x

    if input.down("left"):
        player_x = player_x - 1

    if input.down("right"):
        player_x = player_x + 1

def on_draw():
    screen.clear(0)
    sprite.draw("hero", player_x, player_y)
```

This is documentation syntax only. The final language should keep the simple feel while making performance costs visible.

### Mira Design Limits

Mira should avoid:

- Runtime reflection.
- Metaclasses.
- Monkey patching.
- Hidden network or file access.
- Unbounded dynamic allocation.
- Exceptions as normal control flow.
- Host Python package compatibility.

Mira is inspired by Python syntax, not Python compatibility.

## Interoperability

Draft rules:

- AsC can call AASM functions with declared signatures.
- AASM can call AsC functions that use the standard calling convention.
- Mira can call approved AsC APIs through safe bindings.
- Shade shaders are loaded and configured by AsC or Mira.
- All languages can refer to assets through manifest names.

## Build Pipeline

Draft pipeline:

```text
Mira source -> Mira compiler -> Asmer IR -> A16 object
AsC source  -> AsC compiler  -> Asmer IR -> A16 object
AASM source -> assembler               -> A16 object
Shade       -> shader compiler          -> GPU shader object

objects + assets + manifest -> cartridge
```

The intermediate representation is optional in the first implementation, but the docs should assume compilers eventually share enough infrastructure to avoid four disconnected toolchains.

## Language Documentation Still Needed

Before implementation, each language needs:

- Grammar.
- Type system.
- Standard library reference.
- Error model.
- Module system.
- ABI rules.
- Debug info format.
- Example programs.
- Compatibility tests.
