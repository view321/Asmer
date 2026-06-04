# Implementation Handoff

Status: normative draft v0.2  
Purpose: enough direction for a separate implementation agent to build the first Asmer computer without asking architectural questions.

This document turns the specs into a recommended build order. It is still documentation only.

## Implementation Authority

When implementing Asmer Base v0.2, follow the normative docs in this order:

1. [Normative Decisions and ABI](09-normative-decisions-and-abi.md)
2. [A16 Instruction Set](10-instruction-set.md)
3. [Memory Map and System Calls](11-memory-map-and-system-calls.md)
4. [G1 GPU Registers and Command Buffer](12-gpu-registers-command-buffer.md)
5. [Pulse8 APU and Audio Formats](13-apu-audio.md)
6. [Cartridge and Save-State Format](14-cartridge-save-state-format.md)
7. [Asset Formats](15-asset-formats.md)
8. [Language Specifications](16-language-specifications.md)
9. [Asmer OS, Tools, Builder, and Export](17-os-tools-builder-export.md)
10. [Debugging, Testing, and Conformance](18-debugging-testing-conformance.md)

Earlier philosophy docs explain intent. Normative docs define behavior.

## Non-Negotiable Constraints

- Reference core is C11.
- Cartridge code targets A16, not host-native code.
- No mandatory JIT.
- No mandatory host assembly.
- WebAssembly support is required.
- CPU behavior is deterministic.
- G1 conformance is measured against the software renderer.
- Pulse8 audio output must match fixed-point reference behavior.
- Syscalls must preserve ABI registers as specified.
- Invalid cartridges fail before execution.

## First Milestone: Core Skeleton

Deliverables:

- C11 project skeleton.
- Memory map constants.
- Runtime create/destroy/reset API.
- Cartridge validation stub that can reject malformed headers.
- Test runner harness.

Stop condition:

- Unit tests can instantiate and reset a VM.
- Address ranges are defined in one source of truth.

## Second Milestone: CPU Interpreter

Deliverables:

- A16 register file.
- Instruction fetch/decode.
- Every Base opcode.
- Fault handling.
- Cycle counting.
- Minimal debugger trace hook.

Stop condition:

- CPU conformance tests pass for arithmetic, branches, calls, memory, and faults.

## Third Milestone: Cartridge Loader

Deliverables:

- `.asmcart` header parser.
- Chunk table parser.
- CRC validation.
- Manifest parser for required fields.
- Fixed ROM mapping.
- Bank mapping.
- Entry point setup.

Stop condition:

- Valid minimal cartridge reaches entry point.
- Invalid validation test cartridges fail before execution.

## Fourth Milestone: AASM Toolchain

Deliverables:

- AASM parser.
- Instruction encoder.
- Symbol table.
- Relocation support.
- Linker for fixed ROM.
- Cartridge packer.

Stop condition:

- A hand-written AASM program builds into `.asmcart` and runs in the runtime.

## Fifth Milestone: G1 Software Renderer

Deliverables:

- VRAM layout.
- Palette handling.
- Display modes.
- Tile rendering.
- Sprite rendering.
- Command buffer execution.
- Basic Shade fixed-point pass.

Stop condition:

- GPU conformance frame hashes match expected outputs.

## Sixth Milestone: Input, Syscalls, and Main Loop

Deliverables:

- Input frame sampling.
- Lifecycle syscalls.
- Input syscalls.
- Graphics syscalls.
- Debug logging.
- Frame scheduler.

Stop condition:

- A minimal cartridge can read input, move a sprite, and present frames deterministically.

## Seventh Milestone: Pulse8 APU

Deliverables:

- Voice state.
- Wavetable playback.
- Noise LFSR.
- PCM playback.
- Fixed-point mixer.
- Tracker row player.
- Audio syscalls.

Stop condition:

- APU conformance sample hashes match expected outputs.

## Eighth Milestone: Save and Save-State

Deliverables:

- Save RAM API.
- Save schema validation.
- Save-state writer.
- Save-state reader.
- Deterministic restore tests.

Stop condition:

- Save-state equivalence tests pass.

## Ninth Milestone: AsC Minimum Compiler

Deliverables:

- Lexer/parser.
- Type checker for primitives, structs, pointers, slices.
- A16 code generation.
- ABI-compatible calls.
- Standard library syscall wrappers.

Stop condition:

- A small AsC game compiles and runs.

## Tenth Milestone: Asset Pipeline

Deliverables:

- Palette packer.
- Sprite sheet packer.
- Tile set packer.
- Tile map packer.
- Font packer.
- Instrument/SFX/music packers.
- Asset table generation.

Stop condition:

- Builder packs source assets into runtime-readable chunks.

## Eleventh Milestone: Shade and Mira

Deliverables:

- Shade parser and bounded IR.
- Shade CPU fallback execution in renderer.
- Mira parser.
- Mira type inference for Base features.
- Mira event runtime.

Stop condition:

- A Mira sample cartridge uses sprites, input, sound, and save data.
- A Shade sample cartridge passes shader conformance tests.

## Twelfth Milestone: OS Workbench and Export

Deliverables:

- Launcher.
- Shell.
- Code editor.
- Pixel editor.
- Level editor.
- Sound editor.
- Music tracker.
- Debugger.
- Builder UI.
- Web export.
- Desktop exports.
- Mobile project exports.

Stop condition:

- A user can create, edit, run, debug, pack, and export a cartridge using Asmer OS tools.

## Suggested Runtime API

The reference core should expose a C ABI shaped like:

```text
asmer_runtime_create(config, callbacks) -> runtime
asmer_runtime_destroy(runtime)
asmer_runtime_load_cart(runtime, bytes, size) -> status
asmer_runtime_reset(runtime) -> status
asmer_runtime_set_input(runtime, input_frame) -> status
asmer_runtime_step_frame(runtime) -> status
asmer_runtime_get_video(runtime) -> frame_view
asmer_runtime_read_audio(runtime, buffer, frames) -> frames_read
asmer_runtime_save_state(runtime, writer) -> status
asmer_runtime_load_state(runtime, reader) -> status
```

This is an API shape, not source code. Exact C declarations should be written when implementation begins.

## Folder Layout For First Implementation

Recommended repository layout:

```text
runtime/
  include/
  src/
  tests/
tools/
  aasm/
  packer/
  asc/
  shade/
  mira/
os/
  system-rom/
  workbench/
conformance/
  carts/
  inputs/
  expected/
docs/
```

## Ambiguity Policy For Implementers

If a detail appears unspecified:

1. Check the normative docs first.
2. Prefer deterministic behavior.
3. Prefer smaller Base-profile behavior over adding a feature.
4. Prefer faulting in development mode.
5. Prefer ignoring reserved release-mode writes only where explicitly documented.
6. Record the decision in a new docs patch before coding around it.

Do not add host-specific behavior to resolve a spec gap.

## Current Known Non-Blocking Gaps

These are intentionally non-blocking for a first implementation:

- Final visual branding.
- Rich OS window styling.
- Online sharing or package registry.
- Network APIs.
- Plus profile.
- Hardware-accelerated renderer.
- Full Unicode text rendering.
- Advanced IDE refactoring.

None of these are required to implement Asmer Base v0.2.

