---
title: Audio, Input & Replays
description: Decode and stream audio codecs, configure buses, ducking, DSP, and 3D spatial voices, handle keyboard/IME/gamepad/touch input and OS dialogs, and record deterministic FRPL replays.
section: Audio, Platform & Proof
order: 9
---

Audio decoding, mixing, spatialization, DSP effects, input state, desktop utility services, and binary replay recording all live in pure Blood (`caps: []`, zero FFI).

## Standalone Audio (`fletch_audio`)

[`pkg/fletch_audio`](/fletch/api/fletch_audio/) depends only on `math` and `flac`, so you can embed it in headless tools or servers without graphics or physics.

- **Five codecs:** `WAV` (PCM / IEEE-float), `FLAC` (via `pkg/flac`), `QOA` encoder + streaming decoder, streaming `OggStream` (fixed `32 KiB` PCM buffer with seeking and loop-head extraction), and streaming `Mp3Stream` (MPEG-1/2/2.5 Layer III with Xing/LAME priming/padding trim and ID3 skip).
- **Procedural arcade SFX:** `SoundClip.sfx(sr, preset)` generates 8 deterministic presets (`Laser`, `Jump`, `Coin`, `Explosion`, `Powerup`, `Hit`, `Blip`, `Alarm`) with ADSR envelopes, pitch sweep, vibrato, and noise.
- **Voice stealing & pull threads:** `play_sound_priority`, `play_sound_3d_priority`, `set_voice_priority`, and `set_voice_stealing`. All five native OS backends drain stereo `f32` rings on dedicated OS pull threads with automatic hot-plug recovery; the web `AudioWorklet` runs at a `1024`-frame low-water mark.
- **Sub-buses, ducking & synced stems:** `Music`, `Sfx`, and `Ambience` buses, `AudioDuckMode` (`Off`, `Manual`, `AutoOnSfx`), sample-accurate loop points, equal-power BGM crossfades, and frame-0 aligned `play_music_sync(ids)`.
- **3D spatial & master DSP:** `AttenuationModel` (`None`, `Linear`, `Inverse`, `Exponential`), `AudioListener3D`, `AudioSource3D`, equal-power pan, Doppler pitch shift, occlusion LPF, `Gain`, `LowPass`, `HighPass`, `LowPassQ`, `HighShelf`, `Delay`, stereo Freeverb `Reverb`, quadrature `Chorus`, and Padé `SoftClip`.

```blood
let laser = fletch_audio.load_sound_clip(fletch_audio.SoundClip.sfx(48000u32, .Laser))
fletch_audio.set_voice_stealing(true)
let _ = fletch_audio.play_sound_priority(laser, .Sfx, 0.8f32, 0.0f32, 1.0f32, false, 10)

let music_id = fletch_audio.load_music_ogg(ogg_bytes)?
let _ = fletch_audio.play_music_sync([music_id])
```

## Input, OS Services & Gestures (`fletch_core`)

[`Input`](/fletch/api/fletch_core/#input), `Clipboard`, `FileDialog`, and `Shell` unify desktop, mobile, and browser integration with deterministic `Headless.Platform` layers for tests:

- **Keyboard & IME:** 82 keys including navigation and punctuation, key-repeat tracking, Unicode scalar ring (`text_input()`), `ImeComposition` preedit state, and `AltGr`-safe `KeyModifiers.primary_shortcut()`.
- **Mouse & drag-and-drop:** position, delta, scroll wheel, hide/lock, 11 `MouseCursor` shapes, and `dropped_files()`.
- **Desktop utilities:** UTF-8 `Clipboard`, non-blocking async `FileDialog` (XDG Portal / `kdialog` / `zenity` on Linux, `NSOpenPanel`/`NSSavePanel` on macOS, `GetOpenFileNameW`/`GetSaveFileNameW` on Windows), and scheme-allowlisted `Shell.open_url` / `app_data_dir`.
- **Gamepads & multi-touch:** `GameController` (macOS/iOS), `evdev` (Linux), `XInput` (Windows), and 4-pad Gamepad API (Web) with rumble via `set_gamepad_vibration`; up to `MAX_TOUCH_POINTS` (10) plus `GestureDetector` (`Tap`, `DoubleTap`, `Hold`, `Drag`, `Swipe*`, `PinchIn`, `PinchOut`).

## Deterministic Binary Replays (`"FRPL"` v1)

Record input streams during playtests and replay them identically inside headless CI (`20 + 44 × N` little-endian bytes, strict bounds/NaN/version checks):

```blood
let rec = fletch_core.InputRecorder.new(0u64)
rec.record_frame(frame_input)
let wire = rec.finish().to_bytes()

let decoded = fletch_core.InputReplay.from_bytes(wire)?
let checksum = provide {
    fletch.Headless.Software(128u32, 96u32),
    fletch_core.Headless.Replay(decoded),
} {
    // Advance simulation until replay finishes
    fletch.Headless.checksum()
}
```
