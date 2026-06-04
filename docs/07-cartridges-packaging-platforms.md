# Cartridges, Packaging, and Platforms

Status: design context. For implementation details, use [Cartridge and Save-State Format](14-cartridge-save-state-format.md), [Asset Formats](15-asset-formats.md), and [Asmer OS, Tools, Builder, and Export](17-os-tools-builder-export.md).

An Asmer cartridge is the portable unit of software. It contains executable code, assets, metadata, compatibility requirements, and save data declarations.

Working extension: `.asmcart`.

## Cartridge Goals

- One file or directory bundle for distribution.
- Deterministic content.
- Validated before launch.
- Portable across host platforms.
- Friendly to tooling.
- Supports debug symbols during development.
- Supports signed or verified packages in the future.

## Cartridge Contents

Draft contents:

| Item | Purpose |
| --- | --- |
| Header | Magic bytes, version, profile, checksum |
| Manifest | Metadata, entry points, assets, permissions |
| Code objects | A16 machine code |
| Shader objects | Compiled Shade objects |
| Assets | Sprites, tiles, maps, fonts, audio |
| ROM bank table | Asset and code bank layout |
| Save schema | Persistent save declarations |
| Debug symbols | Optional development data |
| Preview metadata | Icon, screenshots, title, author |

## Manifest

The manifest should be human-readable in project form and compiled into a compact cartridge form.

Draft project manifest shape:

```toml
[cart]
id = "example.adventure"
title = "Example Adventure"
version = "0.1.0"
profile = "base"

[runtime]
display = "wide"
fps = 60
entry = "main"

[save]
size = 8192
schema = 1

[permissions]
storage = "save-only"
network = "none"
```

This is documentation syntax only. Exact fields should be finalized before the builder exists.

## ROM Banking

The cartridge format should support banked ROM without making normal users manage banks manually.

Draft model:

- Fixed ROM window for startup code and critical data.
- Banked ROM window for large assets and optional modules.
- Builder assigns banks by default.
- AsC and Mira use asset handles.
- AASM can request explicit bank control.

The debugger should show active banks and asset origins.

## Save Data

Save data should be explicit.

The manifest declares:

- Save size.
- Schema version.
- Optional migration function.
- Human-readable description.
- Whether multiple save slots are supported.

The OS owns physical host storage. The cartridge sees a virtual save region or API.

## Packaging Outputs

The builder should eventually produce:

| Output | Purpose |
| --- | --- |
| `.asmcart` | Portable cartridge |
| Web export | WebAssembly runtime plus cartridge |
| Windows export | Native desktop app bundle |
| Linux export | Native desktop app bundle or AppImage-style bundle |
| macOS export | App bundle |
| Android export | APK or project export |
| iOS export | Xcode project or app package workflow |

The cartridge remains the canonical artifact. Platform exports wrap the cartridge with a runtime.

## Web Platform

Web support is required.

Constraints:

- Runtime core must compile to WebAssembly.
- No mandatory JIT.
- Audio must work through browser audio APIs.
- Persistent data should use IndexedDB or an equivalent browser storage layer.
- Rendering should support Canvas2D, WebGL, or WebGPU through an adapter.
- Input must support keyboard, gamepad, touch, and pointer where available.

Web exports should be static-file friendly when possible.

## iOS Platform

iOS support affects architecture strongly.

Constraints:

- No required runtime code generation.
- No arbitrary executable memory.
- Cartridge code runs in the VM.
- Files are sandboxed.
- Touch and controller support must be first-class.
- Packaging must respect app store constraints.

These constraints support the decision to use an interpreted or ahead-of-time virtual machine rather than a JIT-only runtime.

## Android Platform

Android support should use the same runtime core.

Expected adapter concerns:

- Touch controls.
- Gamepad support.
- Audio latency.
- App lifecycle pause/resume.
- Scoped storage.
- Different screen shapes.

The cartridge should not observe host-specific lifecycle quirks except through defined pause/resume events.

## Desktop Platforms

Windows, Linux, and macOS should share as much code as possible.

Expected adapter concerns:

- Window creation.
- Fullscreen and scaling.
- Keyboard mapping.
- Gamepad mapping.
- Audio device selection.
- File associations.
- Drag-and-drop cartridge loading.
- Developer console integration.

Desktop builds are the easiest place to start implementation later, but the architecture must not make desktop assumptions that break mobile or Web.

## Platform Adapter Contract

Every platform adapter should provide:

- Video presentation.
- Audio output.
- Input events.
- Monotonic host timing.
- Sandboxed storage.
- Clipboard if allowed.
- Cartridge loading.
- Settings persistence.
- Crash/error reporting.

The runtime core should request services through this adapter instead of calling host APIs directly.

## Sandboxing

Cartridges should be sandboxed by default.

Base permissions:

- Read own ROM assets.
- Read/write own save data.
- Receive input.
- Produce video/audio.
- Use OS debug services in development.

Not allowed by default:

- Arbitrary host filesystem access.
- Network access.
- Native process spawning.
- Host clipboard access.
- Reading other cartridges' save data.

If future profiles add more permissions, they should be explicit in the manifest and visible to users.

## Versioning

Versioned artifacts:

- Machine spec version.
- Cartridge format version.
- System ROM API version.
- Language version.
- Compatibility profile.
- Toolchain version.

The runtime should reject cartridges that require unsupported mandatory versions. It may offer compatibility shims for older cartridges if the behavior can remain deterministic.

## Distribution

Possible distribution forms:

- Standalone `.asmcart`.
- Hosted web page.
- Native app export.
- Project source bundle.
- Future package index.

The cartridge format should not require a central store.
