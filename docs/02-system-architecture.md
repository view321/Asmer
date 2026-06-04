# System Architecture

Status: design context. For implementation details, use the Base v0.2 normative documents 9 through 19.

Asmer is a deterministic virtual computer with a small set of devices. The core runtime executes the virtual CPU, advances devices, and presents a logical display and audio stream to the host platform.

The host platform should be treated as an adapter. The cartridge should never depend on whether it is running on Windows, Linux, macOS, Android, iOS, or WebAssembly.

## Layer Model

```
Host platform
  window, input, audio, filesystem, package APIs

Platform adapter
  translates host events into Asmer events
  presents Asmer video/audio output to the host

Asmer runtime core
  CPU, memory, GPU, APU, timers, input, OS services

System ROM
  boot code, shell, standard APIs, built-in tools

Cartridge
  program code, assets, metadata, save schema
```

The runtime core should not contain platform UI code. It should expose a small embedding interface to the platform adapter.

## Portability Requirements

The base runtime must support:

- Windows.
- Linux.
- macOS.
- Android.
- iOS.
- WebAssembly.

This creates several hard constraints:

- No mandatory JIT compiler.
- No required writable executable memory.
- No required host assembly.
- No dependence on POSIX-only or Win32-only behavior in the core.
- No direct cartridge access to host files outside sandboxed APIs.
- No reliance on native pointer size.
- No reliance on host floating-point differences for gameplay logic.

The Base v0.2 reference core is a portable low-level implementation in C11 with a stable C ABI so tools and host frontends can embed the runtime.

## Runtime Responsibilities

The runtime core owns:

- CPU instruction execution.
- Memory map enforcement.
- ROM banking.
- RAM and save RAM.
- GPU command processing.
- Audio generation.
- Input sampling.
- Timers and interrupts.
- System calls.
- Save states.
- Deterministic stepping.
- Debug hooks.

The runtime core does not own:

- Native window creation.
- Native controller APIs.
- Native file picker dialogs.
- App store packaging.
- Network access.
- Cloud saves.
- Editor UI layout.

Those belong to platform adapters or tools.

## Clock And Frame Model

Asmer uses a virtual clock, not host wall-clock execution speed.

Draft values:

| Item | Value |
| --- | --- |
| Video rate | 60 frames per second |
| CPU clock | 18,000,000 virtual cycles per second |
| CPU budget | 300,000 cycles per 60 Hz frame |
| Audio sample rate | 48,000 Hz output |
| Logic tick | One per video frame by default |

The CPU clock is virtual. A host implementation can run faster or slower internally as long as it presents the same device behavior at the same virtual times.

For slow hosts, the runtime may drop rendered frames, but it must not silently change game logic timing. The preferred behavior is:

1. Keep simulation deterministic.
2. Drop presentation frames if needed.
3. Report performance warnings through debug tools.

## Boot Sequence

Draft boot sequence:

1. Runtime initializes memory and devices.
2. System ROM is mapped.
3. Cartridge header is validated.
4. Cartridge manifest is loaded.
5. Save RAM schema is checked.
6. CPU reset vector is read from system ROM.
7. System ROM initializes OS services.
8. Cartridge entry point is called.
9. Main loop begins.

The cartridge does not boot raw at address zero. The system ROM remains responsible for stable startup, compatibility checks, and API initialization.

## Device Summary

| Device | Purpose |
| --- | --- |
| CPU | Runs cartridge and OS code |
| RAM | Mutable program state |
| ROM | Cartridge code, assets, and system ROM |
| GPU | Tile maps, sprites, framebuffers, shaders, display output |
| APU | Sound effects, wavetable voices, samples, tracker music |
| Input | Keyboard, gamepad, touch, pointer abstraction |
| Timers | Frame, sub-frame, profiler, alarms |
| Storage | Cartridge save RAM and project files in the OS |
| Debug | Breakpoints, memory view, traces, profiler events |

## Determinism Contract

A cartridge running on the same Asmer compatibility profile must produce the same results for:

- CPU instructions.
- Integer math.
- Fixed-point math.
- Memory reads and writes.
- GPU draw order.
- Shader output within defined precision.
- Audio synthesis events.
- Input sampled from the same input log.
- Save-state restore.

Host-specific differences are bugs unless a feature is explicitly marked host-dependent.

## System Calls

System calls are the boundary between cartridge code and OS services.

Draft categories:

- `sys.draw`: managed graphics helpers.
- `sys.audio`: sound and music control.
- `sys.input`: input state and rebinding.
- `sys.storage`: save data.
- `sys.time`: frame counters and timers.
- `sys.debug`: logging, breakpoints, profiling.
- `sys.os`: process lifecycle, shell integration.

AASM can invoke system calls directly. AsC and Mira expose typed wrappers around the same services.

## Compatibility Profiles

Compatibility profiles prevent optional features from fragmenting the base machine.

### Base Profile

Required everywhere:

- CPU core.
- 512 KiB work RAM.
- 256 KiB VRAM.
- Base GPU modes.
- Base APU.
- Input abstraction.
- Save RAM.
- System ROM APIs.
- Interpreter execution.
- WebAssembly support.

### Plus Profile

Optional future profile:

- Larger cartridges.
- More sprites.
- More audio channels.
- Larger framebuffers.
- Optional accelerated rendering.
- Optional vector or affine helpers.

Plus profile cartridges must declare themselves as Plus. Base cartridges must not rely on Plus behavior.

## Runtime API Sketch

The future embedding API should be small. This is not implementation code, only a shape for future design:

```text
create runtime with platform callbacks
load system rom
load cartridge
reset
submit input for frame
run until next frame
read video frame
read audio samples
save state
load state
destroy runtime
```

This shape works for native apps, test runners, command-line tools, and WebAssembly.

## Error Handling

The runtime should distinguish:

- Cartridge validation errors.
- Runtime faults.
- OS API errors.
- Debug traps.
- Host adapter errors.

Cartridge validation errors should be clear and actionable. Runtime faults should include CPU state, fault address, instruction bytes, and call stack when available.

## Documentation Boundary

This architecture document defines intent and constraints. The exact Base v0.2 binary ABI, instruction encoding, and file formats are specified in documents 9 through 19.
