---
title: Architecture & Effects
description: Pure caps:[] core boundary, typed service/layer/provide effects instead of mutable globals, generational handles, Blood 0.0.22 idioms, and the universal 400-byte PBR ABI.
section: Start
order: 3
---

Fletch is built around one invariant: **the entire engine simulation, rendering graph, physics, terrain, AI, typography, and audio mixer stay strictly pure (`caps: []`, zero FFI).** Platform backends exist only as thin hardware bridges.

## First-Party Composition

Instead of reimplementing math, codecs, or noise generators, the 8 pure packages compose directly on Blood's zero-alloc standard packages:

| Blood Package | Role in Fletch |
|---|---|
| `math` | `@repr(C)` `Vec2`/`Vec3`/`Vec4`, `Mat4`, `Quat`, `Aabb`, `Ray`, ZO `[0,1]` projections |
| `color` | Color spaces and linear/sRGB conversions |
| `image` | Pure PNG/JPEG/GIF/WebP/BMP/QOI/PPM codecs, resamplers, SIMD `image.diff` |
| `shader` | WGSL parser, CPU evaluator base, MSL 3.x emitter |
| `noise` | Deterministic Perlin, Simplex, and Cellular generators |
| `materials` | Calibrated OpenPBR 1.0 `MatSpec` catalog |
| `flac` | RFC 9639 lossless FLAC decoding |
| `abi` | Backend-only `@derive(abi.C, abi.Metal, abi.Wgsl, abi.Hlsl)` layout verification |

## Effects Replace Ambient Mutable Globals

Blood has no mutable module globals. Fletch preserves Raylib-style immediate-mode ergonomics through `service` + `layer` + `provide`, backed by explicit structs (`Framebuffer`, `Batcher`, `Mixer`, `CollisionWorld3D`) underneath.

Write game logic once against abstract service capabilities:

```blood
namespace my_game

pub fn step_and_draw(
    mesh: fletch_3d.Mesh3D,
    xf: math.Mat4,
    hit_sfx: fletch_audio.SoundId,
    origin: math.Vec3,
    dir: math.Vec3,
) needs { fletch_3d.Draw3D, fletch_physics3d.Collision3D, fletch_audio.Audio } {
    let qf = fletch_physics3d.QueryFilter3D.default()
    let tr = fletch_physics3d.trace_ray_3d(origin, dir, 64.0f32, qf)
    fletch_3d.draw_mesh_3d(mesh, xf, fletch_core.TextureId.NONE, fletch_core.WHITE)
    if tr.hit {
        let _ = fletch_audio.play_sound_3d(hit_sfx, tr.point, math.Vec3.ZERO, 1.0f32)
    }
}
```

Then swap targets strictly at the composition root:

```blood
// Deterministic CI test — zero window, zero GPU, zero OS audio
let sum = provide {
    fletch.Headless.Software(128u32, 96u32),
    fletch_physics3d.Collision3D.World(256u64),
    fletch_audio.Headless.Audio,
} {
    step_and_draw(mesh, xf, sfx, origin, dir)
    fletch.Headless.checksum()
}

// Live macOS Metal + CoreAudio — exact same step_and_draw function
provide {
    fletch_mac.MacSys,
    fletch_mac.Window("My Game", 1280u32, 720u32),
    fletch_physics3d.Collision3D.World(1024u64),
    fletch_mac.CoreAudio(48000u32, false),
} {
    step_and_draw(mesh, xf, sfx, origin, dir)
}
```

| Classic C Engine Pattern | Fletch (Blood `0.0.22`) | Practical Benefit |
|---|---|---|
| Global `CORE` / `RLGL` / `AUDIO` | `service` + `layer` + `provide` | Deterministic headless tests, LIFO teardown |
| Raw pointers / integer handles | `@derive(Copy)` generational IDs in slotmaps | Safe inside `Vec` and game structs; rejects stale reuse |
| Stored callback pointers | `service` hooks + static dispatch | Zero stored capturing closures, zero `dyn` vtables |
| Unchecked release math | Checked default + `@overflow(wrap)` + `--prove` | Bounds safety with zero runtime overhead in hot loops |

## Blood `0.0.22` Conventions in Fletch

- Explicit `pub` / `priv` visibility (`priv fn` for test-only helpers).
- No imports, no `::`, no `let mut`, no `as`, no `usize` — use dot paths (`fletch_2d.clear_background`), mutable `let`, `.to_u64()`/`.to_f32()`, and explicit integer widths (`u32`, `u64`, `i32`, `f32`, `f64`).
- Leading-dot variants (`.Some(x)`, `.None`, `.Ok(x)`) and `is` checks (`if opt is .Some(v) { ... }`).
- Call sites repeat `mut` and `move` (`pw.step_with_collision(mut cw, dt, 8u32)`).
- Return types precede `needs` and `fails`; fallible tail calls still require `?`.
- `@derive(Copy)` on small value handles (`TextureId`, `Body3DId`, `Rgba`, `RectF`); borrow large structs with `view T`.
- Checked arithmetic is enabled even in `--release`. Performance kernels are proven bounds-check-free using standalone `blood profile <fn> --prove`.

## Generational Handles & Zero-Alloc Hot Loops

Resource handles (`TextureId`, `RenderTextureId`, `ShaderId`, `Shader3DId`, `GpuMeshId`, `SoundId`, `MusicId`, `Body2DId`, `Body3DId`, `Collider2DId`, `Collider3DId`, `NodeId`) store `(slot: u32, gen: u32)` packed inside `@derive(Copy)` structs. Destroying a resource increments its slot generation so dangling handles silently fail validation instead of corrupting another asset.

Steady-state engine loops use pre-allocated scratch buffers (`*_into` APIs) and are verified with `@budget(max_heap_allocs: 0)` wrapper tests in CI.

## Universal 400-Byte GPU ABI

Every GPU backend (`fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, `fletch_win`, `fletch_web`) consumes identical `@repr(C)` layouts verified with `abi.C`, `abi.Metal`, `abi.Wgsl`, and `abi.Hlsl`:

| Struct | Size | Purpose |
|---|---:|---|
| `Vertex2D` | 20 B | XY position, UV, packed RGBA8 color |
| `Vertex3D` | 36 B | XYZ position, normal, UV, packed RGBA8 color |
| `DrawCmd` | 16 B | Batcher draw command header |
| `Instance3D` | 80 B | 4×4 model matrix columns + RGBA tint |
| `*SkyboxUniforms` | 80 B | Procedural skybox, horizon bias, aurora/stars |
| `EnvShadowUniforms` | 144 B | Light-space matrix, PCF/CSM flags, IBL sky/ground |
| `*Uniforms3D` | 400 B | MVP, camera + `pbr_flags`, material PBR, 4× `Light3D` (+12 via `ExtraLights3D` = 16 total) |

`PbrMaterialMaps` packs texture-presence flags into unused `.w`/`.z` lanes (`camera_pos[3]`, `mat_emissive[3]`, `l3_cone[2]`), so untextured vertex-lit draws keep their lean fast path when `pbr_flags == 0`.
