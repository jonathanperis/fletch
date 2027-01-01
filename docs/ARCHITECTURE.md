# Fletch Architecture

Fletch is designed around a strict boundary: **the entire engine simulation, rendering graph, physics, terrain, navigation, typography, UI, and streaming audio stack remain pure Blood (`caps: []`, zero FFI).** Platform backends live in dedicated C/Obj-C and JS runtime packages kept strictly outside the pure DAG.

## 1. Pure Core & Acyclic Package DAG

Instead of bundling everything into a monolithic crate or pulling OS dependencies into core libraries, Fletch splits its pure code into 10 acyclic packages:

```text
fletch_core ──┬── fletch_2d ──┬── fletch_ui
              │               └── fletch_3d ──┬── fletch_physics3d
              │                               ├── fletch_vk         (shared by fletch_linux, fletch_android)
              │                               └── fletch_metal_core (shared by fletch_mac, fletch_ios)
              └── fletch_physics2d
fletch_audio  (independent: depends only on math and flac)
fletch        (thin umbrella re-exporting nothing foreign; adds Headless.Software + 2D bridges)
```

Every pure package declares `caps: []` and `test_caps: []`, carries zero `ffi:` blocks, and avoids leaking `std.*` effect requirements into public signatures. Core packages compose directly on Blood's standard zero-alloc libraries:

| Blood Package | Role |
|---|---|
| `math` | `@repr(C)` `Vec2/3/4`, `Mat4`, `Quat`, `Aabb`, `Ray`, ZO `[0,1]` projections |
| `color` | Color space definitions and conversions |
| `image` | Pure PNG/JPEG/GIF/WebP/BMP/QOI/PPM codecs, resamplers, SIMD `image.diff` |
| `shader` | WGSL parser, base evaluator, MSL 3.x emitter |
| `noise` | Deterministic Perlin, Simplex, and Cellular noise |
| `materials` | OpenPBR 1.0 `MatSpec` material catalog |
| `flac` | RFC 9639 lossless FLAC decoder |
| `abi` | Shared/backend `@derive(abi.C, abi.Metal, abi.Wgsl, abi.Hlsl)` layout verification |

Because `fletch_core` through `fletch_physics3d` have zero OS or GPU bindings, games and servers can lock only the slice they need and run identical logic in headless CI and freestanding Wasm32.

## 2. Typed Effects Replace Mutable Globals

Blood has no ambient mutable globals. Fletch delivers Raylib-style immediate-mode ergonomics through `service`, `layer`, and `provide`, backed by explicit structs (`Framebuffer`, `Batcher`, `Mixer`, `CollisionWorld2D/3D`, `PhysicsWorld2D/3D`) underneath.

| Classic C Pattern | Fletch (Blood `0.0.22`) | Benefit |
|---|---|---|
| Global `CORE` / `RLGL` / `AUDIO` singletons | `service` + `layer` + `provide` | Deterministic `Headless.Software` tests, LIFO teardown |
| Raw pointers / unchecked integer handles | `@derive(Copy)` generational IDs in slotmaps | Ergonomic inside ordinary `Vec`/structs; detects stale reuse |
| Stored capturing callbacks | `service` hooks + static dispatch | Zero captured-closure allocations, zero `dyn` vtables |
| Unchecked release arithmetic | Checked default + `@overflow(wrap)` + `--prove` | Memory and bounds safety without sacrificing hot-loop speed |

Parallel physics stepping keeps `fletch_physics3d` capability-clean through a 3-phase split API (`begin_island_step` → caller-scheduled `pw.island_jobs[i].solve()` → `finish_island_step`) so apps owning `std.tasks.Tasks` can parallelize work while Wasm32 and pure consumers stay `caps: []`.

## 3. Handles & Zero-Allocation Hot Paths

Resource handles (`TextureId`, `RenderTextureId`, `ShaderId`, `Shader3DId`, `GpuMeshId`, `SoundId`, `MusicId`, `Body2DId`, `Body3DId`, `Collider2DId`, `Collider3DId`, `NodeId`) store `(slot: u32, gen: u32)` packed inside `@derive(Copy)` structs. Destroying a slot increments its generation so stale handles fail safely instead of aliasing new resources.

Frame-loop APIs expose reusable scratch buffers and `*_into` variants verified under `@budget(max_heap_allocs: 0)` in tests.

## 4. Platform Backends & Shared Native Cores

All OS, GPU, and audio FFI lives inside thin backend packages:

- **Tier 1:** `pkg/fletch_mac` (AppKit + Metal + CoreAudio + GameController), `pkg/fletch_linux` (Wayland `xdg-shell`/X11 + Vulkan 1.0/`shaderc` + PulseAudio/ALSA + `evdev`), `pkg/fletch_win` (Win32 + D3D11/WARP + WASAPI + XInput), `pkg/fletch_web` (zero-FFI Wasm32 + WebGPU/WebGL2/Canvas2D + `AudioWorklet`).
- **Tier 2 Experimental:** `pkg/fletch_ios` (UIKit + Metal staticlib + `AudioUnit` + `GCController`), `pkg/fletch_android` (`ANativeWindow` + Vulkan 1.0/`shaderc` + `AAudio` + `AInputEvent`). Blood `0.0.22` limits `Ffi` manifest `Link` blocks to `{common, macos, linux, windows}` and `@target` to `"linux" | "macos" | "windows" | "wasm"`, so iOS and Android remain host-embedded bridges rather than standalone CLI targets.

Core pure packages (`fletch_core`, `fletch_audio`, `fletch_2d`, `fletch_ui`, `42,727` lib LOC, plus `fletch_3d` at `24,814` lib LOC) stay distinct from the optional, frozen physics stack (`fletch_physics2d`, `fletch_physics3d`, `54,846` lib LOC) and the non-Blood platform runtime backends (`38,629` C/Obj-C LOC including headers in `c_shared/` + desktop/mobile hosts, plus `9,997` JS LOC in `pkg/fletch_web/web/`, `48,626` total).

To prevent drift across platform shims, canonical C and Objective-C implementations live in `c_shared/`:
- `c_shared/fletch_metal_core.inc` — shared Metal renderer core for macOS and iOS.
- `c_shared/fletch_vk_core.inc` — shared Vulkan renderer core for Linux and Android.
- `c_shared/fletch_spsc_audio.h` — lock-free single-producer/single-consumer ring buffer for OS audio pull threads.

`scripts/sync_shims.sh --check` runs in CI to guarantee all 9 mirrored shim files remain byte-identical to `c_shared/`.

### Dual Rendering Path

- **Headless Software (`fletch.Headless.Software`):** Pure-Blood RGBA8 `Framebuffer` with ZO `[0,1]` depth buffer, `2×2` supersampled MSAA resolve, portable `std.simd` spans, and CPU WGSL fragment/3D evaluation.
- **Hardware GPU Backends:** Consume identical `@repr(C)` layouts checked with `abi.C`, `abi.Metal`, `abi.Wgsl`, `abi.Hlsl`, and C `_Static_assert`:

| Struct | Size | Purpose |
|---|---:|---|
| `Vertex2D` | 20 B | XY position, UV, packed RGBA8 color |
| `Vertex3D` | 36 B | XYZ position, normal, UV, packed RGBA8 color |
| `DrawCmd` | 16 B | Batcher draw command header |
| `Instance3D` | 80 B | 4×4 model matrix columns + RGBA tint |
| `SkyboxUniforms` | 128 B | Inverse VP unprojection, procedural skybox, horizon bias, starfield, aurora |
| `EnvShadowUniforms` | 144 B | Light-space matrix, PCF/CSM flags, IBL sky/ground |
| `Uniforms3D` | 400 B | MVP, camera + PBR flags, material PBR, 4 core `Light3D` entries |
| `Shader3DSceneUniforms` | 480 B | Custom 3D WGSL scene block (VP, model, light VP, camera, fog, rig lights) |
| `Ext3DUniforms` | 960 B | Extended PBR (clearcoat, SSS, Charlie sheen), fog, 2-cascade CSM/PCSS, 12 extra lights |

`PbrMaterialMaps` packs texture presence flags into existing `.w`/`.z` vector lanes so untextured vertex-lit draws avoid unnecessary sampler work. Dedicated per-map samplers bind across all 6 hardware GPU backends (Tier-1 CI + Tier-2 Experimental). Hardware skeletal skinning streams `20 B/vert` (`JOINTS_0: u8x4`, `WEIGHTS_0: f32x4`) with a `64`-bone (`4 KiB`) palette across main, shadow, and custom `Shader3D` passes.

## 5. Single-Source WGSL Shader Pipeline

2D post-FX (`PostFxPass`) and 3D custom shaders (`Shader3DId`) are authored once in WGSL via `pkg/shader`. Codegen runs lazily per backend so LLVM ThinLTO strips unused emitters from freestanding Wasm32 builds:

- **Metal (macOS / iOS):** MSL 3.x
- **Vulkan (Linux / Android):** GLSL 450 compiled via `shaderc`
- **Direct3D 11 (Windows):** HLSL SM 5.0 compiled via `D3DCompile`
- **WebGPU:** Native WGSL
- **WebGL2:** GLSL ES 3.00
- **Headless Software:** Pure-Blood CPU evaluator

## 6. Verification Model

- **Static bounds proofs:** `ci/prove_kernels.txt` lists `105` hot-loop kernels verified standalone via `blood profile <fn> --prove` against `[1-9][0-9]* proved` and `0 checked` on Linux CI.
- **Deterministic replays & property fuzzing:** Binary `"FRPL"` v1 input streams replay identically via `Headless.Replay`, and `std.Tape` property tests fuzz parsers, physics, audio codecs, and invariants (`--seeds 0:64`).
- **Sanitizer & parity checks:** Native Vulkan (Lavapipe + Weston/X11) and Metal (macOS/iOS) suites run under ASan+LSan, comparing hardware offscreen output against `Headless.Software` via `image.diff`.
- **Zero-import web verification:** `pkg/fletch_web/web/verify.mjs` asserts zero Wasm imports, ABI integrity, and deterministic output; CI/Pages runs `verify_browser.mjs --ci-software` (WebGL2 + Canvas2D + AudioWorklet + resilience), while hardware WebGPU and `parity-*` gates run on Metal/GPU hosts.
- **API & docs drift guard:** `site/src/content/docs/` and `pkg/*/*.blood` `///` doc comments feed `site/scripts/gen-api-docs.mjs --check`, ensuring documentation and the generated `/api/` reference never drift from `HEAD`.
