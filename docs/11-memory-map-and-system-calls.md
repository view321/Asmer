# Memory Map and System Calls

Status: normative draft v0.2  
Depends on: [Normative Decisions and ABI](09-normative-decisions-and-abi.md), [A16 Instruction Set](10-instruction-set.md)

This document defines the Asmer Base memory map, device register ranges, and system call API.

## Full Memory Map

| Range | Size | Name | Access |
| --- | ---: | --- | --- |
| `0x000000 - 0x07FFFF` | 512 KiB | Work RAM | read/write/execute |
| `0x080000 - 0x0BFFFF` | 256 KiB | VRAM aperture | read/write |
| `0x0C0000 - 0x0CFFFF` | 64 KiB | Audio RAM | read/write |
| `0x0D0000 - 0x0DFFFF` | 64 KiB | MMIO | device-specific |
| `0x0E0000 - 0x0FFFFF` | 128 KiB | System ROM | read/execute |
| `0x100000 - 0x1FFFFF` | 1 MiB | Cartridge RAM / save aperture | read/write |
| `0x200000 - 0x7FFFFF` | 6 MiB | Fixed cartridge ROM | read/execute |
| `0x800000 - 0xFFFFFF` | 8 MiB | Banked cartridge ROM | read/execute |

Writes to ROM fault. Execution from VRAM, Audio RAM, MMIO, and Cartridge RAM faults in Base v0.2. Work RAM execution is allowed to support loaders and generated code inside the virtual machine, but cartridges cannot generate host-native code.

## Work RAM Reserved Regions

| Range | Size | Owner |
| --- | ---: | --- |
| `0x000000 - 0x0003FF` | 1 KiB | zero page and fast globals |
| `0x000400 - 0x003FFF` | 15 KiB | OS runtime workspace |
| `0x004000 - 0x06FFFF` | 432 KiB | cartridge work memory |
| `0x070000 - 0x077FFF` | 32 KiB | default cartridge stack |
| `0x078000 - 0x07EFFF` | 28 KiB | debugger/profiler scratch |
| `0x07F000 - 0x07FFFF` | 4 KiB | guard and fault page |

Cartridges may request a custom memory layout through the manifest, but the default layout above is required for Base tooling.

## MMIO Map

| Range | Device |
| --- | --- |
| `0x0D0000 - 0x0D00FF` | System control |
| `0x0D0100 - 0x0D01FF` | Timers |
| `0x0D1000 - 0x0D1FFF` | G1 GPU registers |
| `0x0D2000 - 0x0D2FFF` | Pulse8 APU registers |
| `0x0D3000 - 0x0D30FF` | Input registers |
| `0x0D4000 - 0x0D40FF` | Cartridge banking registers |
| `0x0D5000 - 0x0D50FF` | Debug registers |
| `0x0D6000 - 0x0D6FFF` | DMA registers |
| `0x0D7000 - 0x0DFFFF` | reserved |

Reserved reads return zero. Reserved writes fault in development mode and are ignored in release mode.

## System Control Registers

All registers are little-endian 32-bit unless noted.

| Address | Name | Access | Meaning |
| --- | --- | --- | --- |
| `0x0D0000` | `SYS_VERSION` | R | machine version packed as `major<<16 | minor<<8 | patch` |
| `0x0D0004` | `SYS_PROFILE` | R | `0` for Base |
| `0x0D0008` | `SYS_FRAME` | R | frame counter |
| `0x0D000C` | `SYS_CYCLE` | R | cycle counter low 32 bits |
| `0x0D0010` | `SYS_STATUS` | R | runtime status flags |
| `0x0D0014` | `SYS_FAULT` | R | last fault code |
| `0x0D0018` | `SYS_RESET` | W | write `0xA55E0001` to request soft reset |

## Timer Registers

| Address | Name | Access | Meaning |
| --- | --- | --- | --- |
| `0x0D0100` | `TIMER0_VALUE` | R/W | countdown cycles |
| `0x0D0104` | `TIMER0_RELOAD` | R/W | reload value |
| `0x0D0108` | `TIMER0_CTRL` | R/W | enable, repeat, interrupt |
| `0x0D0110` | `TIMER1_VALUE` | R/W | countdown cycles |
| `0x0D0114` | `TIMER1_RELOAD` | R/W | reload value |
| `0x0D0118` | `TIMER1_CTRL` | R/W | enable, repeat, interrupt |

## Banking Registers

The banked cartridge ROM window is 8 MiB. It is divided into 16 slots of 512 KiB each.

| Address | Name | Access | Meaning |
| --- | --- | --- | --- |
| `0x0D4000` | `BANK_SLOT0` | R/W | cartridge bank mapped at `0x800000` |
| `0x0D4004` | `BANK_SLOT1` | R/W | cartridge bank mapped at `0x880000` |
| ... | ... | ... | ... |
| `0x0D403C` | `BANK_SLOT15` | R/W | cartridge bank mapped at `0xF80000` |

Invalid bank numbers map the slot to a zero-filled read-only bank.

## System Call ABI

The `sys` instruction uses a 24-bit syscall ID.

Arguments:

- `r0` to `r3`: first four arguments.
- Additional arguments: stack, 4-byte aligned.

Return:

- `r0 >= 0`: success or value.
- `r0 < 0`: error.
- Additional results in `r1` to `r3`.

Common error codes:

| Code | Name | Meaning |
| ---: | --- | --- |
| `-1` | `ERR_INVALID` | invalid argument |
| `-2` | `ERR_UNSUPPORTED` | feature unavailable |
| `-3` | `ERR_DENIED` | permission denied |
| `-4` | `ERR_NOT_FOUND` | resource not found |
| `-5` | `ERR_LIMIT` | profile limit exceeded |
| `-6` | `ERR_BUSY` | device or resource busy |
| `-7` | `ERR_IO` | storage or package error |
| `-8` | `ERR_FAULT` | runtime fault |

## Syscall Groups

| Range | Group |
| --- | --- |
| `0x000000 - 0x0000FF` | lifecycle and time |
| `0x000100 - 0x0001FF` | input |
| `0x000200 - 0x0002FF` | graphics |
| `0x000300 - 0x0003FF` | audio |
| `0x000400 - 0x0004FF` | storage |
| `0x000500 - 0x0005FF` | debug |
| `0x000600 - 0x0006FF` | OS and workbench |
| `0x000700 - 0x0007FF` | build and tool services |

## Lifecycle and Time Syscalls

| ID | Name | Args | Returns |
| ---: | --- | --- | --- |
| `0x000000` | `sys.yield` | none | `0` |
| `0x000001` | `sys.exit` | `r0=code` | does not return |
| `0x000002` | `sys.frame` | none | `r0=frame_index` |
| `0x000003` | `sys.cycles` | none | `r0=cycle_low`, `r1=cycle_high` |
| `0x000004` | `sys.profile` | none | `r0=cpu_cycles_this_frame`, `r1=gpu_commands`, `r2=apu_active_voices` |
| `0x000005` | `sys.sleep_frames` | `r0=count` | `0` |

## Input Syscalls

Input is sampled once per frame before cartridge update.

| ID | Name | Args | Returns |
| ---: | --- | --- | --- |
| `0x000100` | `input.poll` | none | `0` |
| `0x000101` | `input.down` | `r0=action_id` | `r0=0/1` |
| `0x000102` | `input.pressed` | `r0=action_id` | `r0=0/1` |
| `0x000103` | `input.released` | `r0=action_id` | `r0=0/1` |
| `0x000104` | `input.axis` | `r0=axis_id` | `r0=fix16 value` |
| `0x000105` | `input.pointer` | `r0=pointer_id` | `r0=active`, `r1=x`, `r2=y`, `r3=buttons` |
| `0x000106` | `input.text_read` | `r0=buffer`, `r1=max_bytes` | `r0=bytes_written` |

Standard action IDs:

| ID | Action |
| ---: | --- |
| 0 | up |
| 1 | down |
| 2 | left |
| 3 | right |
| 4 | confirm |
| 5 | cancel |
| 6 | menu |
| 7 | pause |
| 8 | action1 |
| 9 | action2 |
| 10 | action3 |
| 11 | action4 |

## Graphics Syscalls

These are convenience wrappers over GPU registers and command buffers.

| ID | Name | Args | Returns |
| ---: | --- | --- | --- |
| `0x000200` | `gfx.set_mode` | `r0=mode_id` | `0` |
| `0x000201` | `gfx.clear` | `r0=palette_index` | `0` |
| `0x000202` | `gfx.present` | none | `0` |
| `0x000203` | `gfx.sprite` | `r0=sprite_id`, `r1=x_fix16`, `r2=y_fix16`, `r3=flags` | `0` |
| `0x000204` | `gfx.tilemap_set` | `r0=layer`, `r1=map_asset_id` | `0` |
| `0x000205` | `gfx.tilemap_scroll` | `r0=layer`, `r1=x_fix16`, `r2=y_fix16` | `0` |
| `0x000206` | `gfx.palette_set` | `r0=index`, `r1=rgb555` | `0` |
| `0x000207` | `gfx.command_submit` | `r0=address`, `r1=byte_count` | `0` |
| `0x000208` | `gfx.shader_set` | `r0=pass`, `r1=shader_asset_id` | `0` |
| `0x000209` | `gfx.shader_uniform` | `r0=pass`, `r1=uniform_id`, `r2=value0`, `r3=value1` | `0` |

## Audio Syscalls

| ID | Name | Args | Returns |
| ---: | --- | --- | --- |
| `0x000300` | `audio.sfx_play` | `r0=sound_id`, `r1=channel_or_minus1`, `r2=volume_fix16`, `r3=pan_fix16` | `r0=voice_id` |
| `0x000301` | `audio.sfx_stop` | `r0=voice_id` | `0` |
| `0x000302` | `audio.music_play` | `r0=song_id`, `r1=loop` | `0` |
| `0x000303` | `audio.music_stop` | none | `0` |
| `0x000304` | `audio.music_pause` | `r0=paused` | `0` |
| `0x000305` | `audio.set_master` | `r0=volume_fix16` | `0` |
| `0x000306` | `audio.voice_state` | `r0=voice_id` | `r0=active`, `r1=phase`, `r2=volume` |

## Storage Syscalls

Storage APIs access only the cartridge's declared save area.

| ID | Name | Args | Returns |
| ---: | --- | --- | --- |
| `0x000400` | `save.info` | none | `r0=size`, `r1=schema_version` |
| `0x000401` | `save.read` | `r0=offset`, `r1=buffer`, `r2=byte_count` | `r0=bytes_read` |
| `0x000402` | `save.write` | `r0=offset`, `r1=buffer`, `r2=byte_count` | `r0=bytes_written` |
| `0x000403` | `save.flush` | none | `0` |
| `0x000404` | `save.clear` | none | `0` |

## Debug Syscalls

Debug syscalls must be available in development builds. Release behavior is controlled by runtime settings.

| ID | Name | Args | Returns |
| ---: | --- | --- | --- |
| `0x000500` | `debug.log` | `r0=utf8_ptr`, `r1=byte_len` | `0` |
| `0x000501` | `debug.marker_begin` | `r0=name_ptr`, `r1=name_len` | `0` |
| `0x000502` | `debug.marker_end` | none | `0` |
| `0x000503` | `debug.assert` | `r0=condition`, `r1=message_ptr`, `r2=message_len` | `0` or trap |
| `0x000504` | `debug.break` | none | trap |

## OS and Tool Syscalls

These are available to OS tools and cartridges running with tool permissions.

| ID | Name | Args | Returns |
| ---: | --- | --- | --- |
| `0x000600` | `os.open_panel` | `r0=panel_id` | `0` |
| `0x000601` | `os.message` | `r0=text_ptr`, `r1=text_len`, `r2=level` | `0` |
| `0x000602` | `os.project_path` | `r0=buffer`, `r1=max_bytes` | `r0=bytes_written` |
| `0x000603` | `os.launch_cart` | `r0=cart_path_ptr`, `r1=cart_path_len` | `0` |

Normal game cartridges should not need OS tool syscalls except `os.message` for development diagnostics.

## Build and Tool Syscalls

Build syscalls are for Asmer OS tools. They may be unimplemented in player-only runtimes.

| ID | Name | Args | Returns |
| ---: | --- | --- | --- |
| `0x000700` | `build.compile_file` | `r0=path_ptr`, `r1=path_len` | `r0=job_id` |
| `0x000701` | `build.job_status` | `r0=job_id` | `r0=status`, `r1=diagnostic_count` |
| `0x000702` | `build.pack_project` | `r0=project_ptr`, `r1=project_len` | `r0=job_id` |
| `0x000703` | `build.export_project` | `r0=target_id`, `r1=project_ptr`, `r2=project_len` | `r0=job_id` |

## Syscall Versioning

Syscalls may only be added at unused IDs. Existing syscall semantics must not change inside a compatible Base profile.

If a future version must change behavior, it must define a new syscall ID or a new compatibility profile.

