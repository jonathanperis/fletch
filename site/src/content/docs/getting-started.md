---
title: Getting Started
description: Install Blood 0.0.22, pick pure Fletch v0.1.0-beta.14 packages, render a deterministic headless frame, and launch a native Metal, Vulkan, or D3D11 window.
section: Start
order: 1
---

Fletch is a modular, pure-core 2D/3D game engine written in **Blood `0.0.22`** (`v0.1.0-beta.14`). Its 8 core packages declare `caps: []` and zero FFI, so you can build, test, and verify deterministic frames on any CI runner without a window server or GPU driver.

## Requirements

- **Blood `0.0.22`** installed under `~/.blood/bin` (`export PATH="$HOME/.blood/bin:$PATH"`).
- **Platform SDKs only when compiling hardware backends:** macOS Xcode/Metal, Linux Vulkan + `shaderc` + Wayland/X11, Windows MSVC/D3D11, or matching Clang/LLD major versions for Wasm32 release ThinLTO.

## Install into a Project (`v0.1.0-beta.14`)

Pin either individual pure packages or the thin `pkg/fletch` umbrella (`2,066` lib LOC, depends on all 7 siblings) plus your target backend:

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood new my_game && cd my_game

# Option A: Full pure engine umbrella (caps: [], zero FFI)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch

# Option B: Granular pure packages (only locks what you use)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_audio
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_physics2d

# Browser target: pure zero-FFI Wasm32 library (0 JS host imports)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_web

# Native desktop target (macOS Metal + CoreAudio example)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_mac --allow-ffi
blood pkg lock && blood pkg fetch
```

> **Native audio pull callback:** When adding `fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, or `fletch_win` from an external `.Git` dependency, add `allow_callbacks: ["fletch_<os>_audio_pull_cb"]` alongside `allow_ffi: true` in your `package.blood` `Dep` entry. Workspace-member dependencies omit `allow_callbacks`. See [Packages & Migration](/fletch/docs/packages/) and [Backends & Wasm32](/fletch/docs/backends/).

## Your First Deterministic Headless Frame

This runnable example mirrors `examples/hello_frame/main.blood`. It renders a `128×96` frame with rounded shapes, a procedural checked sprite texture, `Camera2D`, and bitmap text inside `fletch.Headless.Software`, then encodes a PNG and prints an FNV-1a checksum:

```blood
namespace hello_frame

pub fn main() -> u8 needs { std.sys.Stdio } {
    try {
        let result = provide { fletch.Headless.Software(128u32, 96u32) } {
            fletch_2d.clear_background(fletch_core.SLATE)

            let sprite_img = fletch_2d.gen_image_checked(
                16u32, 16u32, 4u32, 4u32, fletch_core.WHITE, fletch_core.SKYBLUE
            )
            let sprite = fletch_2d.load_texture_from_image(sprite_img)

            let cam = fletch_core.Camera2D {
                offset: math.Vec2.new(64.0f32, 48.0f32),
                target: math.Vec2.new(64.0f32, 48.0f32),
                rotation: 0.0f32,
                zoom: 1.0f32,
            }
            fletch_2d.begin_mode_2d(cam)
            fletch_2d.draw_circle(38, 44, 12.0f32, fletch_core.GOLD)
            fletch_2d.draw_texture_pro(
                sprite,
                fletch_core.RectF { x: 0.0f32, y: 0.0f32, w: 16.0f32, h: 16.0f32 },
                fletch_core.RectF { x: 92.0f32, y: 44.0f32, w: 18.0f32, h: 18.0f32 },
                math.Vec2.new(9.0f32, 9.0f32),
                20.0f32,
                fletch_core.RAYWHITE,
            )
            fletch_2d.end_mode_2d()
            fletch_2d.draw_text("FLETCH", 8, 6, 8, fletch_core.RAYWHITE)

            (
                fletch.Headless.snapshot_image(),
                fletch.Headless.checksum(),
                fletch.Headless.draw_call_count(),
                fletch.Headless.vertex_count(),
            )
        }
        let png = fletch_2d.image_encode_png(result.0)?
        std.sys.Stdio.write_out(
            "fletch hello_frame: ${result.0.w}x${result.0.h} draws=${result.2} verts=${result.3} png=${png.len()}B fnv1a=${result.1}\n",
        )?
        0u8
    } catch {
        image.Error.Malformed | image.Error.Unsupported | image.Error.PixelLimit { .. } => 1u8,
        std.sys.IoError { .. } => 1u8,
    }
}
```

## Switching to a Live Native Window

Swap only the `provide` block. Drawing, input, and audio calls stay unchanged across macOS Metal, Linux Vulkan, and Windows D3D11:

```blood
provide {
    fletch_mac.MacSys,
    fletch_mac.Window("Fletch App", 640u32, 480u32),
    fletch_mac.CoreAudio(48000u32, false),
} {
    let chime = fletch_audio.load_sound_clip(
        fletch_audio.SoundClip.sine(48000u32, 587.33f32, 0.12f32, 0.25f32)
    )
    while !fletch_core.window_should_close() {
        fletch_mac.begin_drawing()
        let dt = fletch_core.get_frame_time()
        if fletch_core.is_key_pressed(.Space) {
            let _ = fletch_audio.play_sound(chime)
        }
        fletch_2d.clear_background(fletch_core.SLATE)
        fletch_2d.draw_text("LIVE METAL dt=${dt}", 16, 16, 16, fletch_core.RAYWHITE)
        fletch_mac.end_drawing()
    }
}
```

## Clone & Verify the Engine Repo

```sh
export PATH="$HOME/.blood/bin:$PATH"
git clone https://github.com/jonathanperis/fletch
cd fletch

blood pkg fetch
blood check
blood lint pkg/ examples/
blood test --skip-tag display
blood run hello_frame.main
```

Expected output:

```text
fletch hello_frame: 128x96 RGBA8 draws=3 verts=760 png=1080B fnv1a=14484642444526898942
```

Run any interactive example directly with `blood run` (note: `hello_mac`, `star_runner`, `nebula_drift`, and `terra_bot` target macOS `fletch_mac`; on Linux/Windows use `terra_bot_linux` or `terra_bot_win`):

```sh
blood run hello_mac.main       # macOS
blood run star_runner.main     # macOS
blood run nebula_drift.main    # macOS
blood run terra_bot.main       # macOS (or terra_bot_linux.main / terra_bot_win.main)
```

> Always pass explicit paths to `blood lint pkg/ examples/` so the linter skips `.blood/pkgs/`.

## Discovering Live Signatures

Query the pinned Blood compiler instead of guessing signatures:

```sh
blood map --sig 'fletch_3d.NavMesh3D.*'
blood show --docs fletch_physics3d.Cloth3D.step
```

You can also browse every public type, service, layer, function, and constant in the auto-generated [API Reference](/fletch/api/).
