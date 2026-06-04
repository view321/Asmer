# GPU, Display, and Shaders

Status: design context. For implementation details, use [G1 GPU Registers and Command Buffer](12-gpu-registers-command-buffer.md).

The GPU is a virtual 2D graphics processor designed for retro games and visual software. It should make tile maps, sprites, palette effects, and simple shader passes natural. It should not try to become a full modern 3D GPU.

Working GPU name: G1.

## GPU Goals

- Fast 2D rendering.
- Tile maps and sprites as first-class features.
- Palette-driven art.
- Deterministic draw order.
- Small but useful shader model.
- Easy debugging of layers, sprites, VRAM, palettes, and command buffers.
- Portable implementation on native platforms and WebAssembly.

## Display Philosophy

The machine should render to a logical display. The host scales that display to the window or device screen.

Draft rules:

- Integer scaling is preferred.
- Non-integer scaling is allowed with user choice.
- The cartridge sees logical pixels, not host pixels.
- The host may add letterboxing or pillarboxing.
- CRT effects are optional presentation effects unless implemented as cartridge shaders.

## Display Modes

The base machine should offer a small number of modes.

| Mode | Resolution | Primary use |
| --- | ---: | --- |
| Tiny | 160 x 144 | handheld-style games |
| Classic | 256 x 240 | console-style games |
| Wide | 320 x 180 | default 16:9 mode |
| Tall | 240 x 320 | portrait mobile games and tools |
| Workbench | 400 x 225 | OS tools and editor surfaces |

The default cartridge mode is Wide, 320 x 180. Workbench mode is intended for tools and OS surfaces, not necessarily for every game.

## Color Model

The primary graphics model is palette-indexed.

Draft values:

- Master color precision: RGB555.
- Active palette entries: 256 per frame in base profile.
- Tile and sprite bit depths: 1, 2, 4, or 8 bits per pixel.
- Transparent palette index: configurable per layer or sprite.
- Palette animation: supported by palette writes during safe periods.

Framebuffer modes may allow RGB565 or RGBA8888 internally for tools and shader passes, but base game art should remain palette-oriented.

## VRAM

Base VRAM size: 256 KiB.

Draft VRAM layout:

| Offset | Size | Region |
| --- | ---: | --- |
| `0x00000 - 0x00FFF` | 4 KiB | Palettes |
| `0x01000 - 0x03FFF` | 12 KiB | Sprite attributes and GPU state |
| `0x04000 - 0x0BFFF` | 32 KiB | Tile maps |
| `0x0C000 - 0x1BFFF` | 64 KiB | Tile and sprite patterns |
| `0x1C000 - 0x2BFFF` | 64 KiB | Framebuffer A |
| `0x2C000 - 0x3BFFF` | 64 KiB | Framebuffer B or command buffers |
| `0x3C000 - 0x3FFFF` | 16 KiB | Scratch, lookup tables, shader constants |

This layout is a starting point. The final layout may allow configurable partitions, but the base profile should define one default layout that tools can rely on.

## Rendering Pipeline

Draft frame pipeline:

1. Apply display mode and viewport state.
2. Clear or preserve framebuffer according to mode.
3. Draw background color.
4. Draw tile layers in priority order.
5. Draw sprite groups in priority order.
6. Process command-buffer blits and simple vector draws.
7. Run optional Shade passes.
8. Present logical frame to host scaler.

Every draw step must have deterministic ordering.

## Tile Layers

Base profile:

- 4 tile layers.
- 8 x 8 and 16 x 16 tiles.
- Per-layer scroll.
- Per-layer wrapping.
- Per-tile palette bank.
- Per-tile flip X/Y.
- Per-tile priority.
- Optional collision metadata attached by tools, not necessarily used by GPU.

Possible future Plus feature:

- Affine tile layer for mode-7-style effects.

## Sprites

Base profile:

- Up to 256 sprite records.
- 256 visible sprites per frame in Base v0.2.
- Sizes: 8 x 8, 16 x 16, 32 x 32, 64 x 64.
- Palette bank per sprite.
- Flip X/Y.
- Priority.
- Optional rotation and scale only if the cost stays simple.

The default sprite path should be hardware-style and cheap. More complex sprite effects can be done through command buffers or shaders.

## Command Buffers

The CPU can submit GPU commands through a command buffer. This is useful for:

- Blitting.
- Filling rectangles.
- Drawing lines.
- Copying tile data.
- Uploading palette data.
- Scheduling shader passes.
- Updating framebuffers.

Command buffers should be bounded and inspectable. If a command buffer overflows, the OS should report a development warning instead of corrupting memory silently.

## Shader Model

Shade is a restricted GLSL-like shader language for retro graphics.

It should support:

- Fragment-style post-processing.
- Palette transforms.
- Sprite material effects.
- Tile layer effects.
- Simple lookup textures.
- Fixed iteration loops.
- Small uniform blocks.

It should not support:

- Recursion.
- Unbounded loops.
- Host GPU-specific extensions.
- Compute shaders in the base profile.
- Arbitrary texture sizes.
- Undefined precision behavior.

Shade shaders compile to a virtual GPU shader bytecode or an intermediate representation. Host implementations may translate that representation to GLSL, HLSL, Metal, WGSL, or a CPU fallback, but cartridge behavior must remain defined by the Asmer shader spec.

## Shade Example

This is documentation syntax only.

```glsl
shader scanline_fade {
    uniform float strength;

    fragment vec4 main(vec2 uv, vec4 color) {
        int y = int(uv.y);
        float line = (y % 2 == 0) ? 1.0 : (1.0 - strength);
        return vec4(color.rgb * line, color.a);
    }
}
```

Base v0.2 Shade uses deterministic fixed-point semantics; `float` is not part of the Base shader language.

## GPU Debug Views

The OS and tools should eventually provide:

- Layer visibility toggles.
- Sprite table viewer.
- Palette viewer.
- VRAM viewer.
- Tile map inspector.
- Frame capture.
- Shader constant inspector.
- Overdraw or draw-order visualization.
- Command buffer trace.

These tools are important because retro systems are easier to learn when users can see the machine state.

## Performance Rules

Base cartridges should be designed for:

- 60 Hz output.
- 300,000 CPU cycles per frame.
- Bounded GPU command count.
- Bounded shader instruction count.
- Predictable VRAM upload budget.

Shaders should be treated as a limited visual effect system, not as a replacement for the tile and sprite pipeline.
