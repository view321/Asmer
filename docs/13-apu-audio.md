# Pulse8 APU and Audio Formats

Status: normative draft v0.2  
Depends on: [Memory Map and System Calls](11-memory-map-and-system-calls.md)

Pulse8 is the Base profile audio processing unit. It is tracker-friendly, deterministic, and small enough for portable implementation.

## Audio Constants

| Constant | Value |
| --- | ---: |
| Output sample rate | 48,000 Hz |
| Output format | signed 16-bit stereo |
| Internal mix precision | signed 32-bit |
| Voices | 8 |
| Wavetable size | 32 samples per instrument |
| Max instruments | 64 |
| Max active songs | 1 |
| Max sound effects | 128 |
| Audio RAM | 64 KiB |

## Voice Types

| Voice | Type | Purpose |
| ---: | --- | --- |
| 0 | wavetable | melody, bass, leads |
| 1 | wavetable | melody, bass, leads |
| 2 | wavetable | harmony |
| 3 | wavetable | harmony |
| 4 | noise | percussion, effects |
| 5 | noise | percussion, effects |
| 6 | PCM | short samples |
| 7 | flexible | wavetable, noise, or PCM |

Voice 7 exists to keep the base machine flexible without increasing the total voice count.

## APU Registers

APU register base: `0x0D2000`.

| Offset | Name | Access | Meaning |
| ---: | --- | --- | --- |
| `0x000` | `APU_CTRL` | R/W | enable, reset |
| `0x004` | `APU_STATUS` | R | busy, buffer state |
| `0x008` | `APU_MASTER_VOL` | R/W | Q16.16, `0x00010000` is 1.0 |
| `0x00C` | `APU_TEMPO` | R/W | rows per minute for tracker |
| `0x010` | `APU_SONG_ADDR` | R/W | audio RAM offset of loaded song |
| `0x014` | `APU_SONG_CTRL` | R/W | play, stop, pause, loop |
| `0x018` | `APU_ROW` | R | current tracker row |
| `0x01C` | `APU_ORDER` | R | current order index |

Each voice has 32 bytes of registers beginning at `0x100 + voice * 0x20`.

| Voice offset | Name | Access | Meaning |
| ---: | --- | --- | --- |
| `0x00` | `VOICE_CTRL` | R/W | enable, type, key on/off |
| `0x04` | `VOICE_FREQ` | R/W | phase increment Q16.16 |
| `0x08` | `VOICE_VOL` | R/W | Q16.16 |
| `0x0C` | `VOICE_PAN` | R/W | Q16.16, -1 left, 0 center, +1 right |
| `0x10` | `VOICE_PHASE` | R/W | phase Q16.16 |
| `0x14` | `VOICE_INST` | R/W | instrument index |
| `0x18` | `VOICE_ENV` | R/W | envelope state |
| `0x1C` | `VOICE_SAMPLE_ADDR` | R/W | audio RAM offset for PCM |

## Frequency

`VOICE_FREQ` is phase increment per output sample in Q16.16.

For notes, tools use:

```text
freq_hz = 440 * 2^((midi_note - 69) / 12)
phase_increment = freq_hz * wavetable_size / 48000 * 65536
```

The runtime may compute this with deterministic lookup tables.

## Mixing

Per sample:

1. For each enabled voice, produce a signed 16-bit mono sample.
2. Apply voice volume.
3. Apply pan.
4. Accumulate into signed 32-bit left and right mix.
5. Apply master volume.
6. Clamp to signed 16-bit.

Pan rule:

```text
left_gain  = (1.0 - pan) / 2
right_gain = (1.0 + pan) / 2
```

All runtime-visible math is fixed-point. Host floating point may be used only if the output matches the fixed-point reference.

## Wavetable Instrument

Each wavetable instrument has:

| Field | Type | Meaning |
| --- | --- | --- |
| name | 16 bytes | UTF-8, zero-padded |
| waveform | 32 x `i8` | signed samples |
| attack | `u16` | ticks |
| decay | `u16` | ticks |
| sustain | `u16` | Q0.16 level |
| release | `u16` | ticks |
| vibrato_depth | `u16` | Q8.8 semitone depth |
| vibrato_rate | `u16` | ticks per cycle |

## Noise Voice

Noise uses a 15-bit linear feedback shift register.

Seed:

```text
0x4000 | (voice_index + 1)
```

Step:

```text
bit = ((lfsr >> 0) ^ (lfsr >> 1)) & 1
lfsr = (lfsr >> 1) | (bit << 14)
sample = (lfsr & 1) ? 32767 : -32768
```

The seed can be overridden by instrument data for reproducible effects.

## PCM Voice

Base PCM supports:

- 8-bit signed mono samples.
- 16-bit signed mono samples.
- No streaming from host files.
- Samples loaded from cartridge ROM into Audio RAM or played through an asset handle.
- Nearest-neighbor playback.

Looping is supported with loop start and loop end sample indices.

## Tracker Format

Pulse8 music is pattern-based.

Definitions:

- Order: sequence entry pointing to a pattern.
- Pattern: 64 rows by 8 channels.
- Row: one event per channel.
- Tick: tracker timing subdivision.

Pattern event, 8 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | `u8` | note, 0=empty, 1=note off, 2..121 MIDI note + 2 |
| 1 | `u8` | instrument, 0=no change |
| 2 | `u8` | volume, 0=no change, 1..64 |
| 3 | `u8` | effect code |
| 4 | `u16` | effect parameter |
| 6 | `u16` | reserved, must be zero |

Required effects:

| Code | Name | Param |
| ---: | --- | --- |
| 0 | none | ignored |
| 1 | arpeggio | high byte note offset A, low byte offset B |
| 2 | slide up | speed |
| 3 | slide down | speed |
| 4 | vibrato | high byte speed, low byte depth |
| 5 | volume slide | signed low byte |
| 6 | set pan | Q0.8, 0 left, 128 center, 255 right |
| 7 | jump order | order index |
| 8 | break row | row index |
| 9 | set speed | ticks per row |
| 10 | set tempo | rows per minute |

## Sound Effect Format

Sound effects are short command sequences.

SFX command, 4 bytes:

| Byte | Field |
| ---: | --- |
| 0 | command |
| 1 | duration ticks |
| 2 | parameter A |
| 3 | parameter B |

Required commands:

| Command | Meaning |
| ---: | --- |
| 0 | end |
| 1 | set instrument |
| 2 | note on |
| 3 | note off |
| 4 | volume |
| 5 | pitch slide |
| 6 | noise mode |
| 7 | wait |

## Audio Asset Files

Audio assets are serialized through the chunk format in [Asset Formats](15-asset-formats.md):

- `AINST`: instrument bank.
- `ASFX`: sound effect bank.
- `AMUS`: tracker song.
- `APCM`: PCM sample bank.

## Required APU Tests

A conforming runtime must test:

- Wavetable phase stepping.
- Noise LFSR determinism.
- PCM playback.
- Volume and pan.
- Tracker row advancement.
- Required effects.
- Save-state restore during active notes.
- Audio output hash against reference sequences.

