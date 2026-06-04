# Asmer Fantasy Computer Documentation

Status: normative draft v0.2  
Scope: documentation only. No emulator, compiler, tools, or runtime are implemented in this pass.

Asmer is the working name for a fantasy computer and fantasy console for retro games, retro software, music, and creative tools. The documentation is intentionally written before the system exists so it can act as the anchor for future design, implementation, tests, and tooling.

The goal is not to simulate a real historical machine. The goal is to define a small, coherent, portable computer that feels retro, stays understandable, and can eventually run the same cartridge on Windows, Linux, macOS, Android, iOS, and the Web through WebAssembly.

## Reading Order

1. [Design Philosophy](01-design-philosophy.md)
2. [System Architecture](02-system-architecture.md)
3. [CPU, RAM, and ROM](03-cpu-ram-rom.md)
4. [GPU, Display, and Shaders](04-gpu-display-shaders.md)
5. [Languages](05-languages.md)
6. [Operating System and Creative Tools](06-operating-system-and-tools.md)
7. [Cartridges, Packaging, and Platforms](07-cartridges-packaging-platforms.md)
8. [Roadmap and Open Questions](08-roadmap-and-open-questions.md)
9. [Normative Decisions and ABI](09-normative-decisions-and-abi.md)
10. [A16 Instruction Set](10-instruction-set.md)
11. [Memory Map and System Calls](11-memory-map-and-system-calls.md)
12. [G1 GPU Registers and Command Buffer](12-gpu-registers-command-buffer.md)
13. [Pulse8 APU and Audio Formats](13-apu-audio.md)
14. [Cartridge and Save-State Format](14-cartridge-save-state-format.md)
15. [Asset Formats](15-asset-formats.md)
16. [Language Specifications](16-language-specifications.md)
17. [Asmer OS, Tools, Builder, and Export](17-os-tools-builder-export.md)
18. [Debugging, Testing, and Conformance](18-debugging-testing-conformance.md)
19. [Implementation Handoff](19-implementation-handoff.md)

The first eight documents explain intent and design context. Documents 9 through 19 are the Base v0.2 implementation contract. If an earlier exploratory note conflicts with a normative document, the normative document wins.

## System At A Glance

| Area | Base v0.2 decision |
| --- | --- |
| Machine type | Deterministic virtual fantasy computer |
| Primary use | Retro games, visual toys, small apps, music, learning |
| Host platforms | Windows, Linux, macOS, Android, iOS, WebAssembly |
| Reference implementation target | C11 portable core with stable C ABI |
| Runtime strategy | Interpreter first, optional optimized dispatch later |
| JIT requirement | None. The base system must work without runtime code generation |
| CPU | 32-bit register VM with 24-bit address space and simple RISC-like instructions |
| Address space | 16 MiB virtual address space |
| Work RAM | 512 KiB base |
| VRAM | 256 KiB base |
| ROM | Cartridge ROM windows with banked access |
| Display | RGB555 palette-first 2D GPU, tile/sprite/framebuffer pipeline |
| Audio | Pulse8 APU with wavetable, noise, PCM, SFX, and tracker music |
| Low-level language | AASM, an assembly-like language for the virtual CPU |
| Systems language | AsC, a small C-like statically compiled language |
| Shader language | Shade, a restricted fixed-point GLSL-like language for the virtual GPU |
| Beginner language | Mira, a Python-like compiled language targeting Asmer IR |
| OS | Retro workbench with launcher, shell, editors, debugger, and bundler |

## Documentation Rules

These docs should stay readable enough to guide implementation without becoming an implementation dump.

- Prefer small fixed rules over large configurable systems.
- Prefer deterministic behavior over host-specific behavior.
- Prefer explicit limits over vague "unlimited" claims.
- Prefer portable low-level implementation choices over hand-written host assembly in the core.
- Keep optional features behind compatibility profiles.
- Record open questions instead of hiding uncertainty.

## Non-Goals For This Pass

- No source code.
- No prototype emulator.
- No compiler implementation.
- No real asset pipeline.
- No UI mockups beyond textual tool descriptions.
- No final branding decision.
