# Operating System and Creative Tools

Status: design context. For implementation details, use [Asmer OS, Tools, Builder, and Export](17-os-tools-builder-export.md).

Asmer needs a retro-style operating system because the machine is meant to feel complete. The OS is not a full host operating system. It is a virtual workbench running inside the Asmer environment, with tools for making and running cartridges.

Working OS name: Asmer OS.

## OS Philosophy

The OS should be charming and constrained, but not hostile. It should feel like a creative workstation for a small computer.

It should provide:

- Immediate access to projects.
- Built-in editors.
- A terminal shell.
- A cartridge launcher.
- Debugging tools.
- Export tools.
- Stable APIs.

It should avoid:

- Pretending to be a modern desktop OS.
- Exposing arbitrary host files to cartridges.
- Hiding machine limits.
- Making basic workflows require external tools.

## Boot Experience

Default boot should present the user with:

- Recent cartridges.
- Project list.
- Create new project.
- Open workbench.
- Settings.
- Documentation.
- Shell.

The boot screen should be fast. Users should be able to launch the last cartridge quickly.

## OS Services

| Service | Purpose |
| --- | --- |
| Process lifecycle | Start, stop, pause, reset cartridges and tools |
| File/project access | Sandboxed project files and cartridge assets |
| Save management | Save slots, save schema, migration |
| Input mapping | Keyboard, gamepad, touch, pointer abstraction |
| Audio routing | Master volume, capture, preview |
| Display settings | Scaling, filters, safe area |
| Debug | Breakpoints, logs, profiler, memory view |
| Build | Compile, link, package, export |
| Help | Inline docs and examples |

## Shell

The shell should be a small command environment for power users and automation.

Draft commands:

| Command | Purpose |
| --- | --- |
| `ls` | List project files |
| `open` | Open a file in the right tool |
| `run` | Run current cartridge |
| `build` | Build current project |
| `test` | Run project tests when available |
| `pack` | Create cartridge |
| `export` | Export to host platform |
| `mem` | Inspect memory |
| `gpu` | Inspect GPU state |
| `apu` | Inspect audio state |
| `help` | Open docs |

The shell is not required for beginners, but it should make advanced workflows faster.

## Code Editor

The code editor should support all Asmer languages:

- AASM.
- AsC.
- Shade.
- Mira.

Minimum features:

- Syntax highlighting.
- Diagnostics.
- Go to symbol.
- Find in project.
- Rename symbol when safe.
- Build/run shortcuts.
- Inline docs.
- Breakpoint setting.
- Split view with docs or debugger.

The editor should understand project assets so code can autocomplete sprite names, tile map names, sounds, songs, palettes, and input actions.

## Pixel Editor

The pixel editor should be designed around the GPU model.

Features:

- Sprite and tile editing.
- Palette editing.
- Indexed color workflow.
- Tile set view.
- Animation frames.
- Onion skin.
- Flip, rotate, shift, fill, replace color.
- Palette remapping.
- Grid and tile boundaries.
- Export to cartridge asset format.

The pixel editor should warn when artwork exceeds selected profile limits.

## Level Editor

The level editor should make tile maps and entities practical.

Features:

- Tile layer editing.
- Collision layer editing.
- Entity placement.
- Entity properties.
- Parallax preview.
- Camera bounds.
- Trigger regions.
- Map validation.
- Test from current room.

The level editor should store data in a format that AsC and Mira can read without complex parsing.

## Sound Effect Editor

The sound editor should support quick sound creation.

Features:

- Wavetable instruments.
- Noise generator.
- Pitch envelopes.
- Volume envelopes.
- Arpeggio patterns.
- Small sample import if supported by profile.
- One-click preview.
- Export as named sound asset.

Sound effects should be cheap to trigger from code.

## Music Tracker

The music tool should be tracker-inspired.

Features:

- Pattern editor.
- Instrument editor.
- Order list.
- Per-channel effects.
- Tempo and speed control.
- Loop points.
- Song preview.
- CPU/APU cost display.

Draft APU target:

- 8 voices in base profile.
- Wavetable voices.
- Noise voice.
- Optional PCM sample voice.
- Tracker playback through OS audio API.

Music is not fully decided yet, but the architecture should reserve space for it early. Adding music late would affect tools, ROM format, audio timing, and APIs.

## Font And UI Editor

Retro software often needs custom fonts and simple UI.

Features:

- Bitmap font editor.
- Glyph metrics.
- Palette preview.
- Text box preview.
- UI skin assets.
- Nine-slice or tile-panel helpers if supported.

The OS itself can use the same font and UI asset formats that cartridges use.

## Debugger

The debugger is essential because users can write low-level code.

Features:

- Pause/resume/step.
- CPU registers.
- Disassembly.
- Source mapping for AASM, AsC, and Mira.
- Call stack.
- Breakpoints.
- Watch expressions.
- Memory viewer.
- VRAM viewer.
- Palette viewer.
- Sprite table viewer.
- Audio voice viewer.
- Log console.

The debugger should make the fantasy hardware visible.

## Profiler

The profiler should answer simple questions:

- How many CPU cycles did this frame use?
- Which functions are expensive?
- How many GPU commands were submitted?
- How much VRAM changed?
- How many audio voices are active?
- Did the cartridge miss frame budget?

Profiling should be available from AsC and Mira through explicit markers.

## Cartridge Builder

The builder assembles a project into a cartridge.

Responsibilities:

- Compile sources.
- Assemble AASM.
- Compile Shade.
- Validate assets.
- Pack ROM.
- Allocate banks.
- Write manifest.
- Generate debug symbols.
- Validate compatibility profile.
- Produce `.asmcart` output.

The builder should fail early with clear messages.

## Project Layout

Draft project layout:

```text
project/
  asmer.toml
  src/
    main.asc
    scripts/
    asm/
    shaders/
  assets/
    sprites/
    tiles/
    maps/
    audio/
    fonts/
  tests/
  build/
```

The OS tools can hide this from beginners, but the layout should remain simple for users who want to manage files directly.

## OS API Design

The OS APIs should be:

- Small.
- Versioned.
- Available from all languages.
- Deterministic.
- Profile-aware.
- Friendly to tooling.

API documentation should include examples in Mira and AsC first, then AASM for lower-level services.

## Tooling Design Rule

The tools should always show the relevant machine limit near the work:

- Palette count.
- Tile count.
- Sprite count.
- VRAM use.
- ROM use.
- Audio voice use.
- CPU budget.
- Shader instruction count.

This turns constraints into guidance instead of surprise failures.
