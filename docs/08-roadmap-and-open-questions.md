# Roadmap and Resolved Questions

This document records the documentation roadmap and the Base v0.2 decisions that close the original open questions.

## Current Pass

Goal: define the implementation-ready documentation set.

Done when:

- Design philosophy is documented.
- System architecture is documented.
- CPU, RAM, and ROM draft is documented.
- GPU and shader draft is documented.
- Language ladder is documented.
- OS and tools are documented.
- Cartridge and platform strategy is documented.
- Implementation-blocking questions are resolved in normative specs.

No software should be built in this pass.

## Completed Documentation Phases

### Phase 1: Stabilize The Machine Shape

Produced versioned specs for:

- CPU instruction set.
- Memory map.
- GPU registers and command buffer.
- APU behavior.
- Cartridge format.
- System calls.
- Save-state format.

Exit criteria:

- A future emulator implementer could build a minimal compliant runtime from docs.
- Major sizes and limits are no longer placeholders.

Status: complete in documents 9 through 15 and 18.

### Phase 2: Stabilize The Developer Surface

Produced versioned specs for:

- AASM grammar.
- AsC grammar and type system.
- Shade grammar and shader limits.
- Mira grammar and runtime model.
- Standard library APIs.
- Debug symbol format.

Exit criteria:

- A future compiler implementer could start without guessing core language behavior.

Status: complete in document 16.

### Phase 3: Stabilize The OS And Tools

Produced specs for:

- Project file layout.
- Asset formats.
- Pixel editor data model.
- Level editor data model.
- Audio instrument format.
- Tracker song format.
- Builder behavior.
- Export behavior.

Exit criteria:

- Tooling can be designed around stable file formats and APIs.

Status: complete in documents 15 and 17.

### Phase 4: Implementation Plan

The docs now define:

- Implementation language: C11.
- Build system: CMake.
- Renderer backend strategy: software renderer required, acceleration optional.
- Audio backend strategy: fixed-point Pulse8 reference output.
- Test suite: conformance layers in document 18.
- Conformance cartridges: required by document 18.
- First prototype scope: milestone order in document 19.

Exit criteria:

- Implementation begins with a small verified target, not a vague ambition.

## Requirement Traceability

| Requirement | Covered by |
| --- | --- |
| Only documentation | This docs-only pass and README non-goals |
| Runs on Windows, Linux, Mac, Android, iOS, Web | Architecture and packaging docs |
| Retro games and retro software | Design philosophy, GPU, OS tools |
| Fast and low-level | Architecture portability rules, CPU design |
| Own CPU and GPU | CPU/RAM/ROM and GPU docs |
| Assembly-like language | AASM section |
| C-like language | AsC section |
| Shader language | Shade section |
| Python-like beginner language | Mira section |
| Retro-style OS and tools | OS and creative tools doc |

## Resolved Decisions

### Name

Decision: use Asmer, A16, G1, Pulse8, Asmer OS, AASM, AsC, Shade, and Mira for Base v0.2 documentation and implementation.

### Reference Implementation Language

Decision: the first reference runtime core is C11 with a stable C ABI and CMake build.

### Exact Color Precision

Decision: RGB555 master palette, expanded to RGB888 for host presentation with the exact conversion in document 9.

### Audio Priority

Decision: Pulse8 APU with 8 voices, wavetable, noise, PCM, sound effects, and tracker music.

### Display Mode Set

Decision: Base requires Wide 320 x 180, Classic 256 x 240, and Workbench 400 x 225.

### Floating Point

Decision: no hardware floating point in Base. Gameplay uses Q16.16. Shade uses deterministic fixed-point Q8.8 and does not include `float` in Base v0.2.

### Mira Compilation Strategy

Decision: Mira compiles to Asmer IR, then A16 object code.

### OS Scope

Decision: Base documentation specifies launcher, file browser, shell, code editor, pixel editor, level editor, sound editor, music tracker, font editor, debugger, profiler, builder, and exporter. Implementation may stage UI richness, but the contracts are fixed.

## Risks

### Too Much Machine Before First Prototype

Risk: the docs define more than can be implemented.

Mitigation:

- Keep a Base profile.
- Mark Plus features clearly.
- Build the first runtime around CPU, memory, simple GPU, and one language.

### Too Many Languages

Risk: four languages are expensive.

Mitigation:

- Implement AASM first.
- Implement AsC second.
- Implement Mira as a smaller compiled beginner language.
- Implement Shade only after the GPU model is stable.

### Tools Become Bigger Than Runtime

Risk: the OS and workbench overwhelm the project.

Mitigation:

- Define file formats early.
- Make command-line tools possible.
- Build editor features incrementally.

### Portability Is Compromised By Speed Work

Risk: platform-specific optimization breaks Web or mobile.

Mitigation:

- Keep the portable interpreter as the reference.
- Treat optimized backends as optional.
- Run conformance tests on every target.

## First Implementation Target, Later

When implementation eventually starts, the smallest useful target should be:

1. Runtime core with memory map.
2. CPU interpreter for a tiny AASM subset.
3. Cartridge loader for a minimal test cartridge.
4. 320 x 180 framebuffer output.
5. Keyboard input.
6. WebAssembly build.
7. Deterministic test runner.

This is intentionally not part of the current pass.

## Documentation Status

Completed normative docs:

- `09-normative-decisions-and-abi.md`
- `10-instruction-set.md`
- `11-memory-map-and-system-calls.md`
- `12-gpu-registers-command-buffer.md`
- `13-apu-audio.md`
- `14-cartridge-save-state-format.md`
- `15-asset-formats.md`
- `16-language-specifications.md`
- `17-os-tools-builder-export.md`
- `18-debugging-testing-conformance.md`
- `19-implementation-handoff.md`

The remaining gaps listed in [Implementation Handoff](19-implementation-handoff.md) are non-blocking product and polish items, not implementation-blocking architecture questions.
