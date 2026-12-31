---
title: Architecture & Effects
description: Understand Fletch's pure-core boundary, service/layer/provide effects, coordinate systems, generational handles, zero-alloc patterns, and Blood 0.0.22 idioms.
section: Start
order: 3
---

Every Fletch subsystem outside the native platform backends (`c_shared/` + platform C/Obj-C/JS hosts) is pure Blood (`caps: []`, zero FFI). This page covers the core design patterns you will use across every game built on Fletch.

## Composition on Blood Standard Packages

Fletch reuses Blood's zero-alloc first-party packages rather than duplicating math, codecs, or noise:

| Blood Package | Used For |
|---|---|
| `math` | `@repr(C)` `Vec2`/`Vec3`/`Vec4`, `Mat4`, `Quat`, `Aabb`, `Ray`, ZO `[0,1]` projections |
| `color` | Color space definitions and conversions |
| `image` | PNG/JPEG/GIF/WebP/BMP/QOI/PPM codecs, resamplers, SIMD `image.diff` |
| `shader` | WGSL fragment parser, base CPU evaluator, MSL 3.x emitter |
| `noise` | Deterministic Perlin, Simplex, and Cellular generators |
| `materials` | Calibrated OpenPBR 1.0 `MatSpec` catalog |
| `flac` | RFC 9639 lossless FLAC decoding |
| `abi` | Backend-only `@derive(abi.C, abi.Metal, abi.Wgsl, abi.Hlsl)` layout verification |

## Effects Replace Ambient Globals

Blood has no mutable module globals. Fletch preserves Raylib-style immediate-mode ergonomics with `service`, `layer`, and `provide`, backed by explicit structs (`Framebuffer`, `Batcher`, `Mixer`, `CollisionWorld3D`) underneath.

Write simulation and rendering functions against service capabilities:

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
        let _ = fletch_audio.play_sound_3d(hit_sfx, fletch_audio.AudioSource3D.at(tr.point), 1.0f32, false)
    }
}
```

Swap targets solely at the program's composition root:

```blood
// Deterministic CI test — zero window, zero GPU, zero audio hardware
let sum = provide {
    fletch.Headless.Software(128u32, 96u32),
    fletch_physics3d.Collision3D.World(256u64),
    fletch_audio.Headless.Audio(48000u32),
} {
    step_and_draw(mesh, xf, sfx, origin, dir)
    fletch.Headless.checksum()
}

// Live macOS window — identical step_and_draw call
provide {
    fletch_mac.MacSys,
    fletch_mac.Window("My Game", 1280u32, 720u32),
    fletch_physics3d.Collision3D.World(1024u64),
    fletch_mac.CoreAudio(48000u32, false),
} {
    step_and_draw(mesh, xf, sfx, origin, dir)
}
```

Because `provide` scopes resources lexically, teardown runs deterministically in LIFO order when the block exits.

## Coordinate Systems & Units

- **2D screen space:** Origin `(0, 0)` at top-left, `+X` right, `+Y` down, measured in pixels.
- **3D world space:** Right-handed (`+Y` up), using zero-to-one (`ZO [0, 1]`) clip depth matching Metal, Vulkan, D3D11, and WebGPU natively.
- **Angles:** Most camera/rotation helpers accept degrees on high-level `draw_*` calls (`draw_texture_pro`) and radians in `math` / physics types — check the exact parameter doc in the [API Reference](/fletch/api/).
- **Fixed-timestep simulation:** Drive physics and gameplay with `fletch_core.FixedStepLoop` to clamp frame spikes, prevent spiral-of-death accumulation, and read interpolation `alpha` for smooth rendering.

## Generational Handles & Zero-Allocation Loops

Resource handles (`TextureId`, `RenderTextureId`, `ShaderId`, `Shader3DId`, `GpuMeshId`, `SoundId`, `MusicId`, `Body2DId`, `Body3DId`, `Collider2DId`, `Collider3DId`, `NodeId`) are `@derive(Copy)` structs pairing a slot index with a generation counter. Store them freely inside ordinary `Vec`s and game structs; destroying a slot bumps its generation so dangling handles fail validation cleanly.

Hot-loop APIs expose reusable scratch buffers and `*_into` variants that perform zero heap allocations once warmed. You can enforce this in your own tests with `@budget(max_heap_allocs: 0)`.

## Blood `0.0.22` Idioms

- Explicit `pub` / `priv` visibility (`priv fn` for test-only helpers).
- Dot paths only — no imports, no `::`, no `let mut`, no `as`, no `usize`. Use mutable `let`, `.to_u64()`/`.to_f32()`, and explicit widths (`u32`, `u64`, `i32`, `f32`, `f64`).
- Leading-dot enum variants (`.Some(x)`, `.None`, `.Ok(v)`) and `is` checks (`if opt is .Some(v) { ... }`).
- Repeat `mut` and `move` at call sites (`pw.step_with_collision(mut cw, dt, 8u32)`).
- Return types precede `needs` and `fails`; fallible tail calls still require `?`.
- Borrow large structs with `view T`; mark small value handles `@derive(Copy)`.
- Checked arithmetic is enabled in `--release`. Use standalone `blood profile <fn> --prove` to verify bounds-check elimination on hot kernels.

## 4-Backend Shared-Core Architecture

Platform packages stay thin by sharing three canonical native/host cores instead of duplicating renderer or ring-buffer code per OS:

| Backend Family | Shared Core | Target Packages | Graphics & Audio Stack |
|---|---|---|---|
| **Apple Metal** | `c_shared/fletch_metal_core.inc` + `fletch_metal_core` | `fletch_mac` (Tier 1), `fletch_ios` (Tier 2) | Metal (MSL 3.x via `pkg/shader`), CoreAudio / AudioToolbox, SPSC ring |
| **Vulkan** | `c_shared/fletch_vk_core.inc` + `fletch_vk` | `fletch_linux` (Tier 1), `fletch_android` (Tier 2) | Vulkan 1.0 + `shaderc`, PulseAudio/ALSA or AAudio, SPSC ring |
| **Windows Direct3D** | `pkg/fletch_win/win/fletch_win.c` | `fletch_win` (Tier 1) | Direct3D 11 / HLSL, WASAPI, XInput, SPSC ring |
| **Web (Wasm32)** | `pkg/fletch_web/web/{bridge,host,wgsl,webgl2,demos}.mjs` + `audio_worklet.js` | `fletch_web` (Tier 1) | WebGPU (`wgsl.mjs`), WebGL2 (`webgl2.mjs`), Canvas2D, `AudioWorklet` |

All native OS targets share `c_shared/fletch_spsc_audio.h` (verified `9/9` synced by `scripts/sync_shims.sh --check`). Core pure packages remain strictly separate from the optional frozen physics stack and the deduplicated C/Obj-C (including headers) and JS runtime backends; `site/scripts/gen-api-docs.mjs` tracks Blood `.blood` LOC and JS web-host byte budgets, while exact deduplicated native/JS runtime totals live in `docs/ARCHITECTURE.md`.

## Universal GPU ABI

All six hardware backends consume identical `@repr(C)` layouts checked at compile time with `abi.C`, `abi.Metal`, `abi.Wgsl`, and `abi.Hlsl`:

| Struct | Size | Purpose |
|---|---:|---|
| `Vertex2D` | 20 B | XY position, UV, packed RGBA8 color |
| `Vertex3D` | 36 B | XYZ position, normal, UV, packed RGBA8 color |
| `DrawCmd` | 16 B | Batcher draw command header |
| `Instance3D` | 80 B | 4×4 model matrix columns + RGBA tint |
| `SkyboxUniforms` | 128 B | Inverse VP unprojection, procedural skybox, horizon bias, aurora, starfield |
| `EnvShadowUniforms` | 144 B | Light-space matrix, PCF/CSM flags, IBL sky/ground |
| `Uniforms3D` | 400 B | MVP, camera + PBR flags, material PBR, 4 core `Light3D` entries |
| `Shader3DSceneUniforms` | 480 B | Custom 3D WGSL scene block (VP, model, light VP, camera, fog, rig lights) |
| `Ext3DUniforms` | 960 B | Extended PBR (clearcoat, SSS, Charlie sheen), fog, 2-cascade CSM/PCSS, 12 extra lights |

See [Backends & Web Deployment](/fletch/docs/backends/) for target support tiers and Wasm32 layout details.

## Structural Constraints & Ceilings

- **Physics scope freeze & pure-Blood trade-off:** Fletch retains its pure-Blood (`caps: []`, zero-import Wasm32) split-world `CollisionWorld`/`PhysicsWorld` stack rather than wrapping Box2D or Jolt in C++. Active rigid-body pile throughput trails mature C/C++ solvers, so new physics shapes, joints, and soft-body features remain frozen in favor of modular splits, reproducible benchmarking, and solver polish.
- **Blood `0.0.22` pre-alpha toolchain & mobile manifests:** The pinned `toolchain: "0.0.22"` carries no pre-`1.0` backwards-compatibility guarantee and currently lacks standalone `ios:`/`android:` FFI manifest targets; `fletch_ios` and `fletch_android` remain host-embedded bridges compiled and link-checked with strict C23/Objective-C shims (see [Backends & Web Deployment](/fletch/docs/backends/) and [Verification](/fletch/docs/verification/)).
- **Single-maintainer scope discipline:** Maintenance rests primarily on one author, so FFI shims stay minimal, shared through `c_shared/`, and guarded by automated CI (`--asan`, `--prove`, pixel parity, and API-doc drift checks).
