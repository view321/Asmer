# Design Philosophy

Status: design context. For implementation details, use the Base v0.2 normative documents 9 through 19.

Asmer is a fantasy computer for making compact, expressive, retro-style software. It should feel like a complete machine: it has a CPU, GPU, memory map, operating system, development tools, languages, and cartridge format. It is not just a game library with nostalgic styling.

The machine should be small enough to understand, but not so small that every project becomes a workaround. The best version of Asmer gives users clear constraints, fast feedback, and enough power to make games, music tools, visual experiments, educational programs, and tiny applications.

## Core Principles

### 1. The Whole Machine Should Fit In Your Head

Every subsystem should have a short explanation:

- The CPU runs code.
- RAM holds program state.
- ROM holds cartridge code and assets.
- The GPU draws tile maps, sprites, framebuffers, and shader passes.
- The APU plays simple voices, samples, sound effects, and tracker music.
- The OS provides tools and stable APIs.
- The languages compile down to machine concepts instead of hiding the machine completely.

The user should be able to learn the machine in layers. A beginner can start with Mira. A game programmer can use AsC. A systems-minded user can inspect or write AASM. A graphics-minded user can write Shade shaders.

### 2. Retro Is A Constraint, Not A Costume

Asmer should not merely draw scanlines over modern abstractions. It should have real constraints:

- Fixed logical resolutions.
- Palette-oriented graphics.
- Tile maps and sprites as first-class systems.
- Bounded memory.
- Bounded CPU time per frame.
- Bounded shader complexity.
- Small cartridges.

The constraints should be generous enough for creativity, but strict enough to produce a recognizable style.

### 3. Determinism Is A Feature

The same cartridge should behave the same way on every supported host platform. Determinism matters for:

- Replays.
- Debugging.
- Tool-assisted testing.
- Speedrun validation.
- Save-state portability.
- Multiplayer or future network lockstep experiments.

This affects many design choices:

- The base CPU has integer and fixed-point math.
- Floating point is not required for gameplay logic.
- Host time is converted into virtual ticks.
- Input is sampled at defined boundaries.
- Randomness comes from explicit seeded generators.
- Shaders have defined precision and limits.

### 4. Portable Speed Beats Platform Tricks

The eventual runtime should be fast, but it must also run everywhere. Mandatory host-specific assembly would make WebAssembly, iOS, Android, and future ports harder.

The recommended implementation approach is:

- A portable low-level core in C11 for the Base v0.2 reference implementation.
- No mandatory JIT.
- No undefined host behavior.
- Stable C ABI for embedding.
- Optional optimized backends for specific platforms.
- Optional SIMD or assembly only behind feature flags.

This keeps the system fast enough without making the first implementation impossible to port.

### 5. One Machine, Several Entry Points

Asmer should support different kinds of creators:

| Creator | Primary path |
| --- | --- |
| Beginner | Mira and visual tools |
| Game developer | AsC plus asset editors |
| Low-level programmer | AASM, debugger, memory viewer |
| Graphics programmer | Shade, palette tools, render debugger |
| Music maker | Tracker, sound editor, APU instruments |
| Tool maker | OS APIs, file formats, project metadata |

The languages should not be four unrelated worlds. They should share types, asset names, APIs, and build output wherever possible.

### 6. The OS Is Part Of The Fantasy

The operating system should not be only a menu. It should be a creative workbench:

- Cartridge launcher.
- File browser.
- Terminal shell.
- Code editor.
- Pixel editor.
- Level editor.
- Sound effect editor.
- Music tracker.
- Font and UI editor.
- Profiler and debugger.
- Cartridge builder.

The OS should feel retro, but the workflow should not be needlessly painful. It can have modern conveniences such as undo, search, quick open, tooltips, autosave, project validation, and export presets.

### 7. Small APIs, Real Ownership

Users should understand when they are using CPU, GPU, audio, input, storage, or OS services. The higher-level APIs should make work pleasant, but not pretend the machine has infinite resources.

Example design expectation:

- A Mira user can call `sprite.draw(player, x, y)`.
- An AsC user can configure sprite memory and submit draw commands.
- An AASM user can write to command buffers directly.
- A Shade user can write a palette or post-process shader.

Each level should be useful, and each lower level should remain inspectable.

## Design Tensions

### Simplicity vs Power

Asmer needs enough features for real games, but every feature increases emulator, compiler, tool, and documentation cost. The default answer should be "small and explicit" unless a feature unlocks many projects.

Good features:

- Tile maps.
- Sprites.
- Palette animation.
- Wavetable audio.
- Tracker music.
- Fixed-point math.
- Simple save data.
- Debug overlays.

Features to be careful with:

- Threads.
- Dynamic linking.
- Runtime code generation.
- Complex file permissions.
- Full 3D rendering.
- Arbitrary host APIs.
- Unbounded reflection or dynamic language behavior.

### Virtual CPU vs Host Native Code

A virtual CPU makes the machine portable, deterministic, inspectable, and fun to program at a low level. Host-native plugins would be faster, but they would weaken the fantasy computer model and complicate platform support.

Draft rule: cartridges target the virtual machine, not the host CPU.

### Own Languages vs Familiar Languages

Asmer needs its own languages because the languages are part of the machine. They should still borrow familiar syntax:

- AASM borrows from assembly.
- AsC borrows from C.
- Shade borrows from GLSL.
- Mira borrows from Python.

The purpose is not novelty for its own sake. The purpose is to make each language map cleanly to the fantasy hardware.

### Retro Limits vs Modern Tools

The runtime should be constrained. The tools can be comfortable.

This means:

- Runtime memory is limited.
- Cartridge APIs are limited.
- Export format is strict.
- The editor can have modern conveniences.
- The host application can use modern UI features.

The tool should help users stay inside the machine instead of forcing them to fight it.

## Draft Product Shape

Asmer eventually consists of:

1. A specification for the machine.
2. A reference runtime that executes cartridges.
3. A system ROM that provides OS services.
4. A workbench app containing editors and build tools.
5. A command-line tool for automation.
6. A cartridge format.
7. Platform exporters.
8. Documentation and tutorials.

This pass only creates the specification and planning documentation.

## Definition Of A Good First Version

The first real version should prove these claims:

- A cartridge can boot on desktop and Web.
- CPU execution is deterministic.
- Tile maps and sprites are usable.
- Audio can play sound effects and simple music.
- AsC can build a small game.
- Mira can build a tiny beginner-friendly app.
- The OS can launch projects and edit basic assets.
- The same cartridge can be packaged for multiple hosts.

Anything beyond that should wait until the foundation is stable.
