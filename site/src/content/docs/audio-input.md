---
title: Audio, Input & Replays
description: Standalone fletch_audio codecs (WAV/FLAC/QOA/streaming Ogg/MP3), priority voice stealing, OS pull-thread hot-plug recovery, zero-alloc DSP, 82-key Input, Clipboard/FileDialog/Shell, gestures, and FRPL replays.
section: Audio, Platform & Proof
order: 9
---

Decoding, mixing, spatialization, DSP effects, input gestures, OS utility services, and binary replay recording all live in pure Blood (`caps: []`, zero FFI). OS backends only drain stereo `f32` rings and forward raw platform events.

## Standalone Audio Engine (`fletch_audio`)

`fletch_audio` depends only on `math` and `flac` — you can embed it in headless tools, editors, or servers without pulling graphics or physics packages.

- **5 Pure-Blood Codecs:** `WAV` (PCM/IEEE-float), `FLAC` (RFC 9639 `pkg/flac`), `QOA` encoder + streaming decoder, **streaming `OggStream`** (`MusicKind.Ogg`, fixed **`32 KiB`** PCM ring, `seek_frame`, `extract_loop_head`, `ogg_overlap_add_stereo` `39/0` proved), and **streaming `Mp3Stream`** (MPEG-1/2/2.5 Layer III with Xing/LAME priming/padding trim and ID3 skip).
- **Procedural Arcade SFX:** `fletch_audio.SoundClip.sfx(sr, preset)` synthesizes 8 deterministic presets (`Laser`, `Jump`, `Coin`, `Explosion`, `Powerup`, `Hit`, `Blip`, `Alarm`) with ADSR, pitch sweep, vibrato, and xorshift64* noise.
- **Priority Voice Stealing & Pull-Thread Audio:** `play_sound_priority`, `play_sound_3d_priority`, `set_voice_priority`, `set_voice_stealing`, and proved `audio_select_steal_victim` (`3/0`, keeping `Voice <= 64 B`). All 5 native OS backends stream over the lock-free `c_shared/fletch_spsc_audio.h` ring via `@c_fn("fletch_<os>_audio_pull_cb")` with automatic output hot-plug recovery (`CoreAudio` `AudioUnit`, `AVAudioSession`, `PulseAudio`/`ALSA`, event-driven `WASAPI` + `IMMNotificationClient`, `AAudio`). Web `AudioWorklet` runs at a `1024`-frame low-water mark.
- **Sub-Buses, Ducking & Synced Stems:** `Music`/`Sfx`/`Ambience` sub-buses, `AudioDuckMode` (`Off`, `Manual`, `AutoOnSfx`), portable `std.simd.f32x4` mix-accumulate (`audio_mix_accumulate_simd` `9/0`, `audio_apply_bus_gain_ramp_stereo` `9/0`), sample-accurate looping, equal-power BGM crossfade, and atomic frame-0 `play_music_sync(ids: [MusicId])`.
- **3D Spatial & Master DSP:** `AttenuationModel` (`None`/`Linear`/`Inverse`/`Exponential`), `AudioListener3D`, `AudioSource3D`, equal-power pan, Doppler, occlusion LPF, `Gain`, `LowPass`, `HighPass`, **`LowPassQ`** & **`HighShelf`** (zero-alloc DF2T stereo biquad, `audio_apply_biquad_stereo` proved `0 checked`), `Delay`, stereo Freeverb `Reverb`, quadrature `Chorus`, and Padé `SoftClip`.
- **Measured (Apple M1 `--release`, `48,128` frames):** 8×3D voices + QOA stream **`1.972 ms` (`508.5×` realtime)**; `Reverb` + `Chorus` + `SoftClip` **`4.023 ms` (`249.3×` realtime)**.

```blood
// Works identically on Headless.Audio, CoreAudio, PulseAudio, WASAPI, AAudio, and AudioWorklet:
let laser = fletch_audio.load_sound_clip(fletch_audio.SoundClip.sfx(48000u32, .Laser))
fletch_audio.set_voice_stealing(true)
let _ = fletch_audio.play_sound_priority(laser, .Sfx, 0.8f32, 0.0f32, 1.0f32, false, 10)

let music_id = fletch_audio.load_music_ogg(ogg_bytes)?
let _ = fletch_audio.play_music_sync([music_id])
```

## Input, OS Services & Multi-Touch Gestures (`fletch_core`)

`service fletch_core.Input` plus `Clipboard`, `FileDialog`, and `Shell` unify desktop, mobile, and browser integration with deterministic `fletch_core.Headless.Platform` layers for CI tests:

- **Keyboard & IME:** 82 keys incl. navigation & punctuation, repeat tracking, full Unicode scalar ring (`text_input()`), `ImeComposition`, and `AltGr`-safe `KeyModifiers.primary_shortcut()`.
- **Mouse & Drag-and-Drop:** position, delta, wheel, hide/lock, 11 `MouseCursor` shapes, and `dropped_files()` (macOS `NSDraggingDestination`, Linux X11 `Xdnd`, Windows `WM_DROPFILES`, Web `attachFileDrop`).
- **Desktop Services:** UTF-8 `Clipboard`, non-blocking async `FileDialog` (XDG Desktop Portal / `kdialog` / `zenity`, `NSOpenPanel`/`NSSavePanel`, `GetOpenFileNameW`/`GetSaveFileNameW`), and scheme-allowlisted `Shell.open_url` / `app_data_dir`.
- **Gamepads & Multi-Touch:** `GameController` (macOS/iOS), `evdev` (Linux), `XInput` (Windows), 4-pad Gamepad API (Web) with rumble via `set_gamepad_vibration`; up to `MAX_TOUCH_POINTS` (10) plus pure-Blood `GestureDetector` (`Tap`, `DoubleTap`, `Hold`, `Drag`, `Swipe*`, `PinchIn`, `PinchOut`).

## Deterministic Binary Replays (`"FRPL"` v1)

Record and replay exact input streams using little-endian `"FRPL"` v1 (`20 + 44 × N` bytes, `MAX_REPLAY_FRAMES = 65536`, strict length/NaN/version validation, **`0.012 ms` / `0.013 ms`** per 1,000 frames):

```blood
// Record frames during a playtest or soak run:
let rec = fletch_core.InputRecorder.new()
rec.record_frame(frame_input)
let replay = rec.finish()
let wire = replay.to_bytes()

// Replay deterministically inside headless CI with zero GPU or window:
let decoded = fletch_core.InputReplay.from_bytes(wire)?
let checksum = provide {
    fletch.Headless.Software(128u32, 96u32),
    fletch_core.Headless.Replay(decoded),
} {
    // step simulation until replay finishes
    fletch.Headless.checksum()
}
```
