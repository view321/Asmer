# Asmer OS, Tools, Builder, and Export

Status: normative draft v0.2  
Depends on: [Asset Formats](15-asset-formats.md), [Language Specifications](16-language-specifications.md)

Asmer OS is the retro workbench and system ROM environment. It provides launch, editing, debugging, asset creation, build, and export workflows.

## Required OS Components

Base v0.2 workbench must specify these tools:

| Tool | Required for v0.2 docs | Minimum implementation target |
| --- | --- | --- |
| Launcher | yes | launch cartridges and projects |
| File browser | yes | project tree and cartridge assets |
| Shell | yes | run build, pack, export, inspect |
| Code editor | yes | AASM, AsC, Shade, Mira |
| Pixel editor | yes | sprites, tiles, palettes |
| Level editor | yes | tile maps and entities |
| Sound editor | yes | sound effects and instruments |
| Music tracker | yes | Pulse8 songs |
| Font editor | yes | bitmap fonts |
| Debugger | yes | CPU, memory, GPU, APU views |
| Profiler | yes | per-frame budgets |
| Cartridge builder | yes | pack `.asmcart` |
| Exporter | yes | wrap cartridges for host platforms |

An implementation may stage UI richness, but every tool must have a documented data model and command-line equivalent.

## Project Layout

Required source project layout:

```text
project/
  asmer.toml
  src/
    main.asc
    asm/
    shaders/
    mira/
  assets/
    palettes/
    sprites/
    tiles/
    maps/
    audio/
    fonts/
  tests/
  build/
```

The OS may hide folders from beginners, but the builder must accept this layout.

## Project Manifest

`asmer.toml` required fields:

```toml
[cart]
id = "author.project"
title = "Project Title"
version = "0.1.0"
profile = "base"

[runtime]
display = "wide"
entry = "main"

[source]
main = "src/main.asc"

[save]
size = 0
schema = 0
```

Asset declarations may be explicit:

```toml
[[asset]]
name = "hero"
type = "sprite"
path = "assets/sprites/hero.png"
palette = "main"
```

or discovered by convention. Explicit declarations override convention.

## Builder Pipeline

The builder must run these stages in order:

1. Load `asmer.toml`.
2. Discover sources and assets.
3. Validate names and profile limits.
4. Compile AASM, AsC, Shade, and Mira sources.
5. Link A16 objects.
6. Convert source assets to packed asset formats.
7. Allocate fixed ROM and banked ROM.
8. Generate asset table.
9. Generate manifest chunk.
10. Generate optional debug symbols.
11. Write `.asmcart`.
12. Validate the cartridge by loading it in the runtime validator.

Build failure must report:

- File path.
- Line and column when applicable.
- Diagnostic code.
- Human-readable message.
- Suggested fix when obvious.

## Shell Commands

Required shell commands:

| Command | Meaning |
| --- | --- |
| `new <template> <name>` | create project |
| `open <path>` | open project or file |
| `run [path]` | run project or cartridge |
| `build [path]` | compile project |
| `pack [path]` | produce `.asmcart` |
| `export <target> [path]` | produce host package |
| `test [path]` | run project and conformance tests |
| `inspect <cart>` | show cartridge metadata |
| `mem` | open memory view |
| `gpu` | open GPU inspector |
| `apu` | open APU inspector |
| `help [topic]` | open docs |

All shell commands should have non-interactive equivalents for CI and automation.

## Code Editor Contract

The editor must support:

- Syntax highlighting.
- Diagnostics.
- Symbol list.
- Find in project.
- Asset name completion.
- Build/run action.
- Breakpoint placement.
- Source-to-disassembly view.

Supported file extensions:

| Extension | Language |
| --- | --- |
| `.aasm` | AASM |
| `.asc` | AsC |
| `.shade` | Shade |
| `.mira` | Mira |
| `.toml` | project manifest |

## Pixel Editor Data Model

The pixel editor edits:

- `APAL` palettes.
- `ASPR` sprite sheets.
- `ATIL` tile sets.

Required operations:

- Pencil.
- Eraser.
- Fill.
- Line.
- Rectangle.
- Flip.
- Shift.
- Replace color.
- Palette remap.
- Frame add/delete/reorder.
- Animation preview.

Every operation must preserve indexed color unless explicitly converting source artwork.

## Level Editor Data Model

The level editor edits `AMAP`.

Required operations:

- Place tiles.
- Select and fill regions.
- Edit layer properties.
- Edit collision metadata.
- Place entities.
- Edit entity properties.
- Preview parallax.
- Test from selected position.

Entity properties are stored as typed key-value records:

| Type ID | Type |
| ---: | --- |
| 0 | bool |
| 1 | i32 |
| 2 | fix16 |
| 3 | string |
| 4 | asset ID |

## Sound Editor Data Model

The sound editor edits `AINST`, `ASFX`, and `APCM`.

Required operations:

- Edit 32-sample wavetable.
- Edit ADSR values.
- Edit noise mode.
- Import short PCM sample.
- Create SFX command sequence.
- Preview on selected voice.
- Show active voice cost.

## Music Tracker Data Model

The tracker edits `AMUS`.

Required operations:

- Pattern grid.
- Order list.
- Instrument selection.
- Effect entry.
- Playback controls.
- Loop preview.
- Export to `AMUS`.

The tracker must visibly show the 8 Pulse8 voices.

## Font Editor Data Model

The font editor edits `AFNT`.

Required operations:

- Draw glyph.
- Edit advance.
- Edit bearing.
- Preview text.
- Validate printable ASCII coverage.

## Debugger Contract

Required debugger panels:

- CPU registers.
- Disassembly.
- Source view.
- Call stack.
- Memory viewer.
- Breakpoints.
- Watch expressions.
- VRAM viewer.
- Palette viewer.
- Tile map viewer.
- Sprite table viewer.
- Command buffer trace.
- APU voice viewer.
- Log console.

Breakpoints must support:

- Execute address.
- Source line.
- Memory read/write range.
- Syscall ID.
- Frame number.

## Export Targets

Required export target IDs:

| ID | Target |
| --- | --- |
| `web` | WebAssembly plus static web loader |
| `windows` | Windows desktop bundle |
| `linux` | Linux desktop bundle |
| `macos` | macOS app bundle |
| `android` | Android project or APK pipeline |
| `ios` | iOS project pipeline |

The exporter wraps the cartridge with a runtime. It does not compile cartridge code to host-native code.

## Export Package Requirements

Every export includes:

- Runtime version.
- Cartridge.
- License text.
- Settings defaults.
- Save storage adapter.
- Input mapping defaults.
- Display scaling defaults.

Web export must run as static files when browser storage and audio permissions allow.

## Tool Permissions

Tools may request elevated OS permissions inside the Asmer workbench, but ordinary cartridges cannot.

Tool-only capabilities:

- Read/write project files.
- Run builder jobs.
- Export host bundles.
- Access debug symbol files.
- Launch editor panels.

These permissions do not imply host filesystem access outside user-selected project roots.

