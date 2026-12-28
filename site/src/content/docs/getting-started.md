---
title: Quick Start
description: Install Blood 0.0.22 and Fletch, render a deterministic headless frame, switch to a live native window, and explore the API reference.
section: Start
order: 1
---

Fletch is a modular 2D/3D game and graphics engine written in **Blood `0.0.22`**. All eight engine packages declare zero capabilities (`caps: []`) and zero FFI, so game logic compiles and tests identically in headless CI, native desktop windows, and zero-import Wasm32 browsers.

## Prerequisites

- **Blood `0.0.22`** installed under `~/.blood/bin` (`export PATH="$HOME/.blood/bin:$PATH"`).
- **Platform SDKs** only when building hardware targets: Xcode/Metal (macOS/iOS), Vulkan + `shaderc` + Wayland/X11 (Linux), MSVC/D3D11 (Windows), or matching Clang/LLD major versions for Wasm32 ThinLTO.

## Install Fletch into a Project

Add either the thin `fletch` umbrella or only the pure packages you need, plus a backend for your target platform:

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood new my_game && cd my_game

# Option A: Full pure engine umbrella (caps: [], zero FFI)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch

# Option B: Individual pure packages
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_core
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_2d
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_audio

# Web target (zero FFI, zero callbacks, zero JS imports)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_web

# Native desktop target (macOS Metal + CoreAudio example)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_mac --allow-ffi
blood pkg lock && blood pkg fetch
```

External `.Git` consumers of native OS backends must also declare `allow_callbacks: ["fletch_<os>_audio_pull_cb"]` on the backend dependency in `package.blood`. See [Packages & Project Setup](/fletch/docs/packages/) for copy-paste manifests.

## Render a Deterministic Headless Frame

Because rendering is modeled as typed Blood effects, you can draw sprites, shapes, and text inside `fletch.Headless.Software` with no window or GPU driver, then encode a PNG or assert a checksum:

```blood
namespace hello_frame

pub fn main() -> u8 needs { std.sys.Stdio } {
    try {
        let out = provide { fletch.Headless.Software(128u32, 96u32) } {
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
        let png = fletch_2d.image_encode_png(out.0)?
        std.sys.Stdio.write_out(
            "hello_frame: ${out.0.w}x${out.0.h} draws=${out.2} verts=${out.3} png=${png.len()}B fnv1a=${out.1}\n",
        )?
        0u8
    } catch {
        image.Error.Malformed | image.Error.Unsupported | image.Error.PixelLimit { .. } => 1u8,
        std.sys.IoError { .. } => 1u8,
    }
}
```

## Run a Live Native Window

Keep your drawing, input, and audio calls identical and swap only the `provide` block at the composition root:

```blood
provide {
    fletch_mac.MacSys,
    fletch_mac.Window("My Game", 1280u32, 720u32),
    fletch_mac.CoreAudio(48000u32, false),
} {
    let chime = fletch_audio.load_sound_clip(
        fletch_audio.SoundClip.sfx(48000u32, .Coin)
    )
    while !fletch_core.window_should_close() {
        fletch_mac.begin_drawing()
        let dt = fletch_core.get_frame_time()
        if fletch_core.is_key_pressed(.Space) {
            let _ = fletch_audio.play_sound(chime)
        }
        fletch_2d.clear_background(fletch_core.SLATE)
        fletch_2d.draw_text("LIVE dt=${dt}", 16, 16, 16, fletch_core.RAYWHITE)
        fletch_mac.end_drawing()
    }
}
```

Replace `fletch_mac` with `fletch_linux` (Vulkan + Wayland/X11 + PulseAudio/ALSA) or `fletch_win` (Direct3D 11 + WASAPI) to run the same loop on Linux or Windows.

## Build the Engine Repository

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

Always pass explicit paths (`pkg/ examples/`) to `blood lint` so it skips third-party packages inside `.blood/pkgs/`.

## Finding APIs

- Browse every public struct, enum, service, layer, function, and constant — complete with fields, variants, effects, and GitHub source links — in the [API Reference](/fletch/api/).
- Query the pinned Blood compiler directly from your terminal:

```sh
blood map --sig 'fletch_3d.NavMesh3D.*'
blood show --docs fletch_physics3d.Cloth3D.step
```

## Next Steps

- Understand the package graph in [Packages & Project Setup](/fletch/docs/packages/).
- Learn how typed effects replace global state in [Architecture & Effects](/fletch/docs/architecture/).
- Jump straight into [2D Rendering & PostFX](/fletch/docs/rendering-2d/) or [3D Rendering, PBR & Shaders](/fletch/docs/rendering/).
