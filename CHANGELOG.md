# Changelog

All notable changes to **Fletch** are documented in this file.

## [0.1.0-beta.14] - 2026-12-28

Hardware GPU skeletal skinning release clearing Super Mango Whimsy's remaining Round 11 P1 #4 parity ask across all 6 GPU backends (`Metal`, `iOS Metal`, `Vulkan`, `Android Vulkan`, `D3D11`, `WebGPU`/`WebGL2`) and `Headless.Software`, with zero physics/collision API expansion and zero speculative features.

### Added
- **Hardware GPU skeletal skinning (`MAX_BONES = 64`):** Fixed `20 B/vert` vertex attribute stream (`JOINTS_0: u8x4` + `WEIGHTS_0: f32x4`) paired with a `4 KiB` (`64 * Mat4`) bone-matrix palette across main color/PBR passes, shadow-map passes, and custom tangent-aware `Shader3D` vertex displacement/skinning paths (including instanced draws) on Metal, iOS Metal, Vulkan, Android Vulkan, D3D11, WebGPU, WebGL2, and `Headless.Software`.
  - Pure-Blood API (`pkg/fletch_3d`): `MAX_BONES`, `pack_skin_weights_into` (`70 proved, 0 checked`), `pack_skin_palette_into` (`40 proved, 0 checked`), `skin_packed_mesh_into` (exact LBS + upper-3×3 cofactor normal/tangent + `det < 0` handedness flip), `GpuMeshSlotMap.set_skin`, `load_mesh_gpu_skinned`, `set_mesh_gpu_skin`, `draw_mesh_gpu_skinned`, and `draw_mesh_gpu_skinned_instanced`.
  - Identical per-vertex 4-tuple sanitization and normalization (out-of-range joints `>= 64`, negative/NaN/Inf weights zeroed, remaining weights renormalized to `1.0`) across Blood core, Metal/iOS, Vulkan/Android, D3D11, and WebGPU/WebGL2.
  - All 5 `Shader3D` emitters updated (`emit_msl_3d`: `[[buffer(5)]]`/`[[buffer(6)]]`; `emit_glsl450_3d`: `#ifdef FLETCH_SKINNED` + `set=1,binding=15`; `emit_hlsl50_3d`: `CBSkinBones : register(b4)`; `emit_wgsl_3d`: `@group(3) @binding(0)`; `emit_glsl300_3d`: `#ifdef FLETCH_SKINNED` + `std140` `SkinBones` UBO at slot `2`).
  - Web bridge (`pkg/fletch_web`): `FrameControl.export_skins_3d` (with `compact_3d` binding remap, `GpuPassCanvasLite` returning `0u32`), `readM15SkinMeshDescs`, `readM15SkinBindings`, `syncSkins3D`, plus `fletch_web_build_skin_frame` verification in `verify.mjs` (`skin=ok`) and `verify_browser.mjs` (`skin-webgpu`, `skin-webgl2`).
- **Strict `--prove` coverage:** Expanded CI verification from `93/93` to **`95/95` kernels at `0 checked`** across Linux, macOS, and Windows.

### Fixed
- **Metal `-dealloc` cleanup:** Fixed vertex buffer release loop (`b < 4` -> `b < 5`) and released skinned PSOs/ring buffers on teardown across macOS and iOS Metal cores.
- **D3D11 custom `Shader3D` teardown:** Released `il_tang` and `il_skin_tang` input layouts in `shader3d_destroy`.
- **Vulkan lazy skinned pipelines & WebGPU bridge hardening:** Compiled/created Vulkan skinned shader modules and pipelines lazily on first skinned draw (`vk_ensure_skin_vs`, `vk_ensure_skin_shadow_pipe`, `vk_get_or_create_skin_3d_pipe`, `vk_ensure_c3d_skin_shadow_pipe`, `vk_get_or_create_c3d_skin_pipe`) to eliminate startup pipeline compilation stalls on Lavapipe/Linux CI; hardened `bridge.mjs` with `bglC2d` binding 1 `minBindingSize: 256`, software WebGPU adapter rejection (`swiftshader` / `llvmpipe` / `lavapipe` / `software` / `subzero`), `device.lost` / `uncapturederror` callbacks, and `isLost` guards.

## [0.1.0-beta.13] - 2026-12-27

Real-game-driven parity release clearing Super Mango Whimsy's Round 11–13 rendering, audio, and texture asks across all 6 GPU backends (`Metal`, `iOS Metal`, `Vulkan`, `Android Vulkan`, `D3D11`, `WebGPU`/`WebGL2`) and `Headless.Software`, with zero physics/collision API expansion and zero speculative features.

### Added
- **`BlendMode3D` in `fletch_core.RenderState3D`:** Added `.Inherit` (default, `code() == 0`), `.Alpha` (`1`), `.Additive` (`2`), and `.Opaque` (`3`) (`RenderState3D.opaque()`, `.opaque_backface()` -> `.Opaque`; `.additive()` -> `.Additive`; `.default()`, `.translucent()`, `.overlay_gizmo()` -> `.Inherit`) across all 6 GPU backends and `Headless.Software`. `.Inherit` preserves inner `begin_blend_mode(...)` scopes inside `begin_render_state_3d(...)`.
- **`sample_env_map(dir, roughness)` in `Shader3D`:** Available across the CPU evaluator and all 5 GPU emitters (MSL `texture(11)`/`sampler(9)`, GLSL 450 `set=1,binding=14`, HLSL 5.0 `t12`/`s10`, WGSL `@group(2) @binding(2/3)` `textureSampleLevel`, GLSL ES 300 `u_env_tex`), working with or without `set_skybox_3d` and falling back to sky IBL when no env map is bound.
- **`PostFxPass.fxaa()` / `fxaa_default()`:** Simplified single-step perceptual-luma FXAA edge antialiasing (no edge-endpoint span search; `PostFxKind.Fxaa = 15`, `POSTFX_KIND_COUNT = 16`) across CPU, 5 transpiler targets, WebGPU, and WebGL2.
- **`AudioEffect.LowPassQ` & `AudioEffect.HighShelf`:** Zero-alloc RBJ DF2T stereo biquad filters (`fletch_audio.audio_apply_biquad_stereo`, proved with `0 checked` — **`93/93` CI `--prove` kernels**).
- **KTX2 `KTXorientation` support:** Parses §3.11 KVD `"KTXorientation\0"` (`"ru"`/`"rd"` -> `Ktx2Texture.orientation_y_up`), adds `Ktx2Texture.flip_y()` for `Rgba8*` and `Bc3*` (including single-block partial heights `1..4`, safely returning `false` without mutating for multi-block non-multiple-of-4 `Bc3*`, `Bc7*`, and `Astc4x4*`), and adds `encode_ktx2_with_orientation`.

### Fixed
- **HDR untextured vertex-color linear decode:** Enabled `lin_col = ggx_on || hdr_on` (`l3_cone.w > 0.5`) across Metal, Vulkan, D3D11, WebGPU, WebGL2, and `Headless.Software` (vertex-lit, PBR, and sky-IBL paths) so untextured surfaces no longer wash out on `RGBA16F` targets while avoiding double-linearization with GGX and preserving legacy LDR `RGBA8`.
- **Slope-scaled PCSS + PCF shadow bias parity:** Ported the M88 WebGPU slope-scaled bias (`sh_tan`, `slope_bias`, per-tap `sb = slope_bias + r_off * sh_tan * 1.6`) to Metal, Vulkan, D3D11, and all 5 `Shader3D` `f3d_sample_shadow` emitters, plus fixed cascade-1 bias selection in Vulkan and D3D11 built-in 3D shaders.
- **Metal `draw_skybox_3d` / encoder accounting:** Fixed `draw_skybox_3d` restoring `render_state_3d_active` cleanly, added a Metal regression test proving mid-pass `BlendMode3D` switches add `0` extra encoders (`enc_base == 1 && enc_switched == 1`), and documented that `beta.8` counted only 3D/shadow encoders (`4`) whereas `beta.11` unified 2D/PostFX/MSAA-resolve onto `activeEnc` and counts all passes (`13`).
- **Native `postfx_cache` sizing:** Widened `postfx_cache` from `[ShaderId; 15]` to `[ShaderId; 16]` across all 5 native wrappers to match `POSTFX_KIND_COUNT = 16`.

### Notes
- Charlie microfiber `sheen` was intentionally omitted (already solved downstream in SMW PR #30).
- Hardware GPU skeletal skinning (`MAX_BONES = 64`) ships separately in `v0.1.0-beta.14`.

## [0.1.0-beta.12] - 2026-12-27

Modularizes the former monolithic `pkg/fletch` (`122,700` LOC / `2,852` `pub` symbols) into an **acyclic 8-package pure-Blood DAG** (`caps: []`, `test_caps: []`, zero FFI, zero cross-namespace declarations, zero `needs { std.* }`), slimming `pkg/fletch` down to a `1,872`-LOC thin umbrella/integration package (`Headless.Software`, `debug_draw_2d`, `synergy_bridge`). Physics feature expansion remained strictly frozen throughout this release.

### 8-Package Pure-Blood DAG

| Package | Files | Lib LOC | Test LOC | `pub` Symbols | Direct Tests (Properties) | Direct Dependencies |
|---|---:|---:|---:|---:|---:|---|
| `pkg/fletch_core` | 12 | 6,014 | 822 | 587 | 25 (9) | `math`, `color`, `image` |
| `pkg/fletch_audio` | 8 | 7,656 | 850 | 214 | 18 (7) | `math`, `flac` |
| `pkg/fletch_physics2d` | 8 | 15,522 | 1,746 | 369 | 23 (5) | `fletch_core`, `math` |
| `pkg/fletch_2d` | 21 | 17,561 | 1,009 | 521 | 16 (10) | `fletch_core`, `math`, `color`, `image`, `shader`, `noise` |
| `pkg/fletch_ui` | 3 | 3,556 | 68 | 76 | 2 (1) | `fletch_core`, `fletch_2d`, `math` |
| `pkg/fletch_3d` | 16 | 21,354 | 1,909 | 526 | 33 (20) | `fletch_core`, `fletch_2d`, `math`, `color`, `image`, `shader`, `materials` |
| `pkg/fletch_physics3d` | 13 | 31,224 | 3,790 | 509 | 44 (11) | `fletch_core`, `fletch_3d`, `math` |
| `pkg/fletch` *(umbrella)* | 4 | 1,872 | 8,887 | 83 | 71 (4) | all 7 above + `math`, `color`, `image`, `materials` |

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
# Pick only the pure packages you need (or just pkg/fletch as umbrella):
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.12 --path pkg/fletch_audio
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.12 --path pkg/fletch_physics2d
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.12 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.12 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.12 --path pkg/fletch_mac --allow-ffi
# On external native deps, add allow_callbacks: ["fletch_<os>_audio_pull_cb"] in package.blood.
blood pkg lock && blood pkg fetch
```

### Breaking Changes — Namespace & Free-Function Migration Guide

Blood `0.0.22` forbids external packages from declaring public items or companion methods inside another package's namespace. Every moved symbol now lives under its owning package namespace, and cross-package helpers on foreign types became free functions:

| Former (`v0.1.0-beta.11`) | New (`v0.1.0-beta.12`) |
|---|---|
| `fletch.{Rgba, Rect, RectF, Camera2D, TextureId, RenderTextureId, ShaderId, Input, Time, WindowControl, ReplayFrame, Headless.Replay, TransformGraph3D, TileMap2D, GridAStar, SpatialGrid2D, SurfacePropId, ColliderMotion, DepthTest3D, CullMode3D, RenderState3D}` | `fletch_core.*` |
| `fletch.{Mixer, SoundSlotMap, OggStream, MusicStream, Audio, AudioControl, Headless.Audio, audio_*}` | `fletch_audio.*` |
| `fletch.{DynamicBvh2D, QuadBvh2D, CollisionWorld2D, PhysicsWorld2D, PhysicsSnapshot2D, CharacterState2D, QueryFilter2D, physics2d_*}` | `fletch_physics2d.*` |
| `fletch.{Draw, Framebuffer, RenderTextureSlot, RenderTextureSlotMap, Batcher, TextureSlotMap, ShaderSlotMap, PostFxPass, PostFxKind, Path2D, SpriteAnimator, FlowField2D, ParticleEmitter2D, Trail2D, fb_*, glyph_*, path2d_*}` | `fletch_2d.*` |
| `fletch.{UiContext, UiStyle, UiTextboxState, UiMultilineState, UiColorPickerState, ui_*}` | `fletch_ui.*` |
| `fletch.{Draw3D, Camera3D, Mesh3D, Model3D, LightRig, Material3D, Skybox3D, Bvh3D, Frustum3D, TerrainField, TerrainContact3D, LodGroup3D, DecalPool3D, NavMesh3D, ParticleEmitter3D, RibbonTrail3D, Shader3DSlotMap, skin_mesh_into, eval_pbr_ggx_fog_batch}` | `fletch_3d.*` |
| `fletch.{QuadBvh3D, ConvexHull3D, CollisionWorld3D, PhysicsWorld3D, PhysicsSnapshot3D, CharacterState3D, Ragdoll3D, Cloth3D, Capsule3D, QueryFilter3D, physics3d_*, cloth_*, gjk3d_*}` | `fletch_physics3d.*` |
| `fletch.Collision3D` / `fletch.Collision3D.Control` / `fletch.Collision3D.World` | `fletch_physics3d.Collision3D` / `fletch_physics3d.Collision3D.Control` / `fletch_physics3d.Collision3D.World` |
| `tilemap.draw(...)` | `fletch_2d.draw_tilemap(map, ...)` |
| `cw2d.debug_draw(...)` / `pw2d.debug_draw(...)` | `fletch.debug_draw_collision2d(...)` / `fletch.debug_draw_physics2d(...)` *(pure `collect_debug_draw_into(..., mut out: Vec<DebugDrawCmd2D>)` in `fletch_physics2d`)* |
| `fb.rasterize_triangle_3d(...)` / `fb.rasterize_batch_3d*(...)` / `fb.rasterize_mesh_3d_custom*(...)` / `fb.draw_skybox(...)` | `fletch_3d.rasterize_triangle_3d(mut fb, ...)` / `fletch_3d.rasterize_batch_3d*(mut fb, ...)` / `fletch_3d.rasterize_mesh_3d_custom*(mut fb, ...)` / `fletch_3d.draw_skybox(mut fb, ...)` |
| `terrain.collide_capsule(cap, skin)` / `terrain.collide_sphere(center, r)` | `fletch_physics3d.terrain_collide_capsule(terrain, cap, skin)` / `fletch_physics3d.terrain_collide_sphere(terrain, center, r)` |
| `em3d.update_in_world(...)` | `fletch_physics3d.update_particles_3d_in_world(mut em3d, ...)` |
| `NavMesh3D.from_collision_terrain(...)` | `fletch_physics3d.navmesh3d_from_collision_terrain(...)` |
| `em2d.update_in_world(...)` | `fletch.update_particles_2d_in_world(mut em2d, ...)` |
| `fletch.Headless.Software` / `fletch.Headless.Control` | `fletch.Headless.Software` / `fletch.Headless.Control` *(unchanged)* |

### Verification

- **Strict `--prove`:** **`92/92`** kernels across all namespaces in `.github/workflows/ci.yml` (`0 checked`, 1-to-1 synced with `site/src/data/fletch.ts`).
- **Workspace tests & lint:** `blood check` (`ok: check`), `blood lint pkg/ examples/` (`ok: 0 lint findings`), `blood test --skip-tag display` **`323/323` passed** (`71` skipped, `0` failed, `0` refused), `blood test --seeds 0:64 -k property:` **`69/69` passed**.
- **Lavapipe ASan+LSan:** `fletch_linux` **`26/26`**, `fletch_android` **`12/12`**, `nebula_drift` **`1/1`**, `terra_bot` **`1/1`** (`0` leaks).
- **Determinism & shared shims:** `hello_frame.main` **`fnv1a=14484642444526898942`**, `terra_bot_linux.main --dev` ok, `./scripts/sync_shims.sh --check` **`9/9`** mirrors match.
- **External `.Git` `caps: []` consumers (`BLOOD_PKG_ALLOW_LOCAL=1`):**
  - `audio_only` (`fletch_audio`): locked ONLY `flac`, `fletch_audio`, `math` (`ok: load`, `ok: check`, `1/1` passed).
  - `physics2d_only` (`fletch_physics2d`): locked ONLY `color`, `fletch_core`, `fletch_physics2d`, `image`, `math` (`ok: load`, `ok: check`, `1/1` passed).
  - `pure_2d_ui` (`fletch_core` + `fletch_2d` + `fletch_ui`): locked ONLY `color`, `fletch_2d`, `fletch_core`, `fletch_ui`, `image`, `math`, `noise`, `shader` (`ok: load`, `ok: check`).
  - `umbrella_all` (`fletch`): locked all 15 workspace + stdlib deps (`ok: load`, `ok: check`, zero `.Scheduler` or cross-namespace errors).
- **Wasm32 `--release --opt z` (`clang 18` / `lld 18`, `4/4` `verify.mjs` `ok`, all `0` imports — every binary shrank vs `beta.11`):**
  - `collision_arena_web.wasm`: **`910,401 B`** (`-108 B`, SHA-256 `ce04cd1ac08493c1157f883650d928b0129ac30d9229a3df22b56aadbfb26483`)
  - `fletch_web.wasm`: **`1,356,341 B`** (`-6,316 B`, SHA-256 `a902cdc4fc07fbe2be7bf8425278f124510477ca324d98d8e0d4b151a99aef33`)
  - `nebula_drift_web.wasm`: **`298,757 B`** (`-354 B`, SHA-256 `6c20a60e8695ee928a34ed72058aa00e3515d516b0427b59e3da5eeb6a479bb4`)
  - `terra_bot_web.wasm`: **`761,170 B`** (`-185 B`, SHA-256 `de9f4c156f9700de3933263d3bc4cce0478fca99fe5a7be3611b6ce7498819e7`)

## [0.1.0-beta.11] - 2026-12-27

Ships the narrowed **M92 Feather GPU, Shared Shims & Low-Latency Audio** release plus full **Adversarial Review #27** remediation ([docs/ADVERSARIAL-REVIEW-M92.md](docs/ADVERSARIAL-REVIEW-M92.md), 4 axes / `2` P0, `10` P1, `17` P2, `17` P3 audited and fixed or explicitly documented): canonical C/Obj-C cores under `c_shared/` (`9/9` synced mirrors enforced in CI via `scripts/sync_shims.sh --check`), Vulkan 3-frame-in-flight command ring + linear staging arena, zero-mutex 2D staging rings on Linux/Android/Windows, Metal 2D `activeEnc` coalescing + 3-slot async texture staging blits + iOS `FletchEpoch` mesh ring, true streaming `OggStream` (`32 KiB` fixed PCM buffer), priority voice stealing, lock-free SPSC pull-thread audio with hot-plug recovery across all 5 native OS shims, lower-latency Web `AudioWorklet` (`1024`-frame low-water), and **`92/92` statically proved kernels (`0 checked`)**.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.11 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.11 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.11 --path pkg/fletch_mac --allow-ffi --allow-callbacks fletch_mac_audio_pull_cb
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Breaking Changes

- **Removed `PhysicsWorld3D.step_parallel` (`.Scheduler` leak fix):** `step_parallel` declared `needs { std.tasks.Tasks }`, causing Blood `0.0.22` to reject external `.Git` `caps: []` and Wasm32 consumers even when unused. Replaced with pure `caps: []` 3-phase stepping: `PhysicsWorld3D.begin_island_step(dt, iterations) -> IslandStep3D`, `pub island_jobs: Vec<IslandJob3D>` with `IslandJob3D.solve()`, and `PhysicsWorld3D.finish_island_step(st) -> Physics3DStats` (callers owning `std.tasks.Tasks` run `std.tasks.par_for_chunks_mut` in their own package).
- **External `.Git` consumer `allow_callbacks` requirement (`A4-01`):** Native OS backends now export `@c_fn("fletch_<os>_audio_pull_cb")` for pull-thread audio. Every external `.Git` / `.Blood` consumer depending on `fletch_mac`, `fletch_linux`, `fletch_win`, `fletch_ios`, or `fletch_android` must add `allow_callbacks: ["fletch_<os>_audio_pull_cb"]` alongside `allow_ffi: true` in its `package.blood` (Blood `0.0.22` forbids `allow_callbacks` on workspace members, so in-repo `examples/` omit it).
- **Removed public backend struct fields (`A4-04`):** Removed `pub mixer: fletch.Mixer` on `*AudioState` across all 5 native backends (replaced with private `mixer_box: u64` and `pub pull_active: bool`), and removed `pub batch: fletch.Batcher` / `pub v2_scratch: Vec<*Vertex2D>` on `{Linux,Android,Win}Context`.
- **Additive `pub service Audio` methods (`pkg/fletch/audio.blood`):** Added `play_sound_priority`, `play_sound_3d_priority`, `set_voice_priority`, and `set_voice_stealing` (custom `service Audio` layer implementors must add these 4 methods).

### Changes

- **Shared Canonical C/Obj-C Cores (`c_shared/`, `scripts/sync_shims.sh`):**
  - `c_shared/fletch_vk_core.inc` (mirrored to Linux & Android), `c_shared/fletch_metal_core.inc` (mirrored to macOS & iOS), and `c_shared/fletch_spsc_audio.h` (mirrored to all 5 native OSes), CI-checked via `bash scripts/sync_shims.sh --check` (`9/9` mirrors; fails hard on missing canonical files).
- **GPU Latency & Throughput (M92A–M92B):**
  - Vulkan 3-frame-in-flight command ring & linear staging arena (eliminating mid-frame `vkWaitForFences` stalls on Linux and Android) with hardened `vk_drain_gpu` / `vk_submit_frame_cb` error & device-lost handling, `sem_acq` recreate safety, overflow-safe `vk_align_up` / `uint64_t` pixel-byte checks (GCC `-Werror=type-limits` clean), and zero-mutex 2D staging rings on Linux, Android, and Windows (single-threaded `Draw` contract matching `fletch_mac`).
  - Windows D3D11 CPU-staged 2D arrays + `ring_vb2d`/`ring_ib2d`, `win_clear_2d_geometry` vs `cam2d_active`, `tex_destroy`/`rt_destroy` 2D flush, `push_mesh_2d` parity with Vulkan, and `SIZE_MAX` realloc/ring guards.
  - Metal 2D `activeEnc` coalescing across 2D/shader/3D/skybox/HUD, 3-slot async texture staging blits (`texStagePtr`, `copy_len = 0` growth, `maxBufferLength` clamp, offset rollback), iOS `FletchEpoch` 3-slot dynamic mesh ring, `#if !TARGET_OS_IPHONE` BC/ASTC guards (fixing iOS `-Werror,-Wunused-function`), `submit_batch` `flush_2d`, synchronous one-time `tex_gen_mipmaps` storage swap, `offscreen_readback` ordering/guards, and `frameEncoderCount` parity.
- **Streaming Audio, Voice Stealing & Hot-Plug Pull Threads (M92C):**
  - True streaming `OggStream` (`MusicKind.Ogg`, `OggStream.extract_loop_head`, `seek_frame` packet-start walk, `granule > 0i64` fix, short-buffer guard preserving `pos_frames`, guarded `ogg_overlap_add_stereo` **`39/0` proved**).
  - Priority voice stealing (`audio_select_steal_victim` **`3/0` proved**, `VoiceRamp` side table keeping `fletch.Voice <= 64 B`, `Mixer.insert_music_{qoa,wav}` for out-of-lease decode across all 5 OS audio wrappers).
  - Lock-free `fletch_spsc_audio.h` (`_Atomic uint32_t` / MSVC `ReadAcquire`/`WriteRelease`, `-Wcast-qual` clean, enforced SPSC single-producer/single-consumer guards across all 5 shims) + OS pull worker threads + `had_live`-guarded hot-plug recovery (`PulseAudio`/`ALSA`, `CoreAudio` `AudioUnit`, `AVAudioSession` notifications, event-driven `WASAPI` with `SRWLOCK`-guarded `IMMNotificationClient`, `GetBuffer`-before-pop, and non-MSVC weak fallback, lock-free `AAudio` with atomic `active_stream`/`had_live`).
  - Web `AudioWorklet` `LOW_WATER_FRAMES` & `bridge.mjs` `chunkFrames` reduced `4096 -> 1024`, plus `stateResuming` latch + 3-attempt cap in `onCtxStateChange`.
- **CI, Benchmarks & Total Web Payload (`docs/BENCHMARKS.md` Section 11):**
  - `.github/workflows/ci.yml`: added `bash scripts/sync_shims.sh --check` (`linux`), `nm -g /tmp/libfletch_ios.a | grep -q fletch_ios_audio_pull_cb` (`macos`), and `92/92` `--prove` kernels across all 3 OSes.
  - AMD EPYC `--release` (`BENCH_SINK=6683820`): `OggStream` fixed **`32,768 B`** PCM buffer vs eager **`70,560 B`** (`8,820`-frame fixture; `1.945 ms` stream vs `1.802 ms` eager), `audio_select_steal_victim` **`24.4 ns/call`**, `ogg_overlap_add_stereo` **`117.6 ns/call`**, Lavapipe Vulkan 2D `500` quads/frame **`0.302 ms/frame`** (incl. `offscreen_readback`).
  - Wasm32 `--release --opt z` (`clang 18` / `lld 18`, **`+0 B` byte-exact parity**, all **`0` imports**): `collision_arena_web` **`910,509 B`** (`361,080` gz), `fletch_web` **`1,362,657 B`** (`476,986` gz), `nebula_drift_web` **`299,111 B`** (`114,868` gz), `terra_bot_web` **`761,355 B`** (`298,294` gz); shared JS host `bridge.mjs` **`357,495 B`** (`72,246` gz) + `audio_worklet.js` **`2,742 B`** (`871` gz).

### Verification

- `./scripts/sync_shims.sh --check`: `ok: 9 shared shim mirrors match c_shared/`.
- Clang C23 (`-std=c23 -fno-gnu-inline-asm -Wall -Wextra -Werror`, `-Wcast-qual` on `fletch_spsc_audio.h`), GCC C11 (`-std=c11 -Wall -Wextra -Werror`), and `node --check`: all clean.
- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: Linux **`321/321`** (`71` skipped, `0` failed, `0` refused).
- Lavapipe ASan+LSan: `fletch_linux` **`26/26`**, `fletch_android` **`12/12`**, `nebula_drift` **`1/1`**, `terra_bot` **`1/1`**; X11 + Wayland ASan swapchains: **`1/1`** each.
- Standalone `--prove`: **`92/92`** kernels at `0 checked` (`audio_select_steal_victim` `3/0`, `ogg_overlap_add_stereo` `39/0`).
- `blood test --seeds 0:64 -k 'property:'`: **`69/69` passed**.
- Deterministic `hello_frame.main`: `fnv1a=14484642444526898942`.
- `terra_bot_linux.main --dev`: `vulkan=155675B sw=140887B vis_chunks=10/10 mismatched=66`.
- Super Mango Whimsy real-asset `round4_probe` (read-only temp copy): **`9/9` passed** (`0` lint findings).

## [0.1.0-beta.10] - 2026-12-27

Ships the **M91 2D Collision & Physics King** overhaul plus full **Adversarial Review #26** remediation (`docs/ADVERSARIAL-REVIEW-M91.md`, 4 axes / 83 findings resolved): 3-DOF `PhysicsWorld2D` rigid bodies, 3-tree `DynamicBvh2D` + 4-wide SIMD `QuadBvh2D` per-segment `Chain2D` BVH, 2-point clipped manifolds with persistent `ContactManifoldCache2D` warm-starting, 8-wide SIMD 12-color Box2D-v3 Soft Step TGS (`TgsDispatch2D.Scalar` overflow on color 11), union-find sleep islands (`1,024/1,024` asleep at **`121.48 ns/step`**), anti-ghost `Chain2D` & `TileGrid2D.bake_chains()`, 9 articulated 2D joints + breakables, bilateral bullet CCD, `ContactEventKind.{Begin, End, Hit}`, plane-solving `CharacterState2D`, deterministic `"FPS2"` `PhysicsSnapshot2D`, and **`90/90` statically proved kernels (`0 checked`)**.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.10 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.10 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.10 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Breaking Changes

- **`Body2D` `Copy` Removal (`pkg/fletch/physics2d.blood`, `A4-10`):** Added `pub fn Body2D.duplicate(b: view Body2D) -> Body2D` for explicit duplication (reused inside `PhysicsSnapshot2D`).
- **`PhysicsSnapshot2D.restore` returns `bool` (`pkg/fletch/physics2d_snapshot.blood`):** Pre-validates capacities, freelists, joint endpoints, and registered `ConvexPoly2D`/`CompoundShape2D` handles before mutating the target world (zero heap allocations after warmup).
- **`physics2d_solve_aosoa_block_x8` explicit dispatch (`pkg/fletch/physics2d_tgs.blood`, `A2-02`/`A4-02`):** Added trailing `dispatch: TgsDispatch2D` (`Simd` or `Scalar`) parameter so color-11 overflow executes safely in scalar order.

### Changes

- **3-Tree `DynamicBvh2D`, `QuadBvh2D`, Anti-Ghost `Chain2D`/`TileGrid2D` & Queries (`dyn_bvh2d.blood`, `collision2d.blood`):**
  - Axis-aligned `dx==0`/`dy==0` ray queries (`is_nan` guard, parallel-ray branch for `+/-Inf`), 3-state `moved_marks` truncation compaction in `Broadphase2D.query_awake_pairs`, post-fat-margin finiteness validation, and fat AABB shrink.
  - `closest_convex_witness_2d` with Sutherland-Hodgman face-edge clipping for overlapping parallel faces (fixing far-endpoint lever arms and `shape_distance` witnesses), expanding concentric tile-ring `shape_distance` on `TileGrid2D`, centroid-oriented two-sided `Chain2D` + projected Voronoi anti-ghost checks, normalized segment turn tests, duplicate-vertex stripping in `register_chain`, bounds-safe `TileGrid2D.bake_chains`, and scale-independent overlapping push-out in `move_and_slide_into`.
  - Upgraded `PhysicsWorld2D.step_with_collision` (reusable world scratch, per-body world contact positional scaling, `pw2d_bullet_ccd`, all 9 joints + `pw2d_finalize_joints`, contact events, proxy sync, sleep islands) and `CollisionWorld2D.sync_to_physics2d` (`pw2d_wake_aabb` + `pw2d_sync_body_proxy`).
  - Expanded `service Collision2D` / `Control` with `register_compound`, `unregister_compound`, `shape_distance`, `trace_hull_all_into`, and `collide_mover_2d_with_up` (plus free wrappers); guarded `unregister_poly` against live `w.compounds`.
- **2D TGS Solver, Manifolds, Sleep, Joints, CCD, Character & Rollback (`physics2d_tgs.blood`, `physics2d.blood`, `character2d.blood`, `physics2d_snapshot.blood`):**
  - Dual-axis Capsule-vs-Polygon SAT + swap radius fix, parallel Capsule-vs-Capsule 2-pt manifolds, Poly-Poly hysteresis + fallback, `m2d_clip_seg_plane` `clip_id | 0x04` feature IDs, speculative rigid softness & relaxation skip, NaN/Inf friction guards, sensor-only position integration, Step 5b `active_deep` deepest-point depenetration, `O(1)` `body_no_collide_cnt` guard & sort-dedup `pw2d_emit_contact_events`, and full sleep/wake island propagation.
  - Fixed `.Rope` slack, `.Prismatic`/`.Wheel` rotating-axis Jacobians, `.Spring` incremental PGS, `.Distance` free-range & equal-locked limits, `.Motor` 2×2 effective mass + body A reaction torque + angle wrap, `pw2d_finalize_joints` reaction routing, and bilateral bullet CCD (`ccd_fast_bodies` oncoming targets + `pw2d_apply_ccd_pos_correction`).
  - `solve_planes_2d` push relaxation + degenerate-normal skip + strict `push_limit >= 0`, `clip_vector_2d` acute-wedge clamping, `emit_single_mover_plane_2d` `offset = sep` fix + multi-plane `Chain`/`TileGrid`/`Compound`, `CharacterInput2D.IDLE`, `CharacterState2D.at`, and full `CharacterState2D.step` sweep/platform/crouch/corner/snap remediation.
  - Zero-alloc `PhysicsSnapshot2D.restore -> bool` (`broadphase.clear()` + canonical re-insert, linear-probe `manifold_cache` rehash, recomputed counters, `ccd_adv_frac = 0.0`), strict `"FPS2"` `from_bytes` validation, commutative manifold-cache hashing invariant across `contact_cap`, and symmetric `PhysicsWorld2D.{capture_snapshot, capture_snapshot_into, restore_snapshot, state_checksum}`.
  - Removed unused `recycle_cache`/`pair_{a,b}_scratch` from `PhysicsWorld2D`; switched `examples/showcase/bench_engine.blood` 2D benchmark to `pb_brute.step_brute` vs `pb_grid.step`.
- **Benchmarks (`docs/BENCHMARKS.md` Section 10, AMD EPYC 9355P `--release`, `BENCH_SINK=117799`):**
  - `1_active_512_tgs_vs_brute`: **`0.239 ms/step`** vs `1.486 ms/step` (**`6.23×` faster**, `13,248` contacts parity).
  - `2_sleep_1024`: **`1,024/1,024` asleep** in `34` frames, **`121.48 ns/step`** (`0` contacts).
  - `3_chain_1000_aabb_10k`: **`0.330 ms`** vs `3.260 ms` linear (**`9.88×` faster**, `39,989` hits parity); `10k` rays **`0.361 ms`** (`10,000` hits).
  - `4_char2d_10k`: **`0.859 µs/step`** (`1.16M` steps/s, zero alloc).
  - `5_snap_128_rt100`: **`20.21 µs/roundtrip`**, `"FPS2"` wire **`15,621 B`**, `from_bytes` **`34.41 µs/decode`**.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: Linux **`316/316`** (`70` skipped, `0` failed, `0` refused; incl. `@budget(max_heap_allocs: 0)` tests for `PhysicsWorld2D.step`, `PhysicsSnapshot2D` capture/restore, and `CharacterState2D.step`).
- `blood test --seeds 0:64 -k 'property:'`: **`69/69` passed** (incl. upgraded M91B snapshot fuzz `restore` + `step`).
- Standalone `--prove`: **`90/90`** kernels at `0 checked` (enforced across `linux`, `macos`, and `windows` CI; plus standalone `physics2d_solve_joints` `17/0` and `physics2d_narrowphase_brute` `12/0`).
- Lavapipe ASan (`pkg/fletch_linux/`): **`24/24` passed** (`0` leaks).
- Super Mango Whimsy real-asset `round4_probe` (read-only temp copy): **`9/9` passed** (`236/236` combined workspace, `0` lint findings).
- Deterministic `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z` (`clang 18` / `lld 18`): `collision_arena_web` **`910,509 B`**, `terra_bot_web` **`761,355 B`**, `nebula_drift_web` **`299,111 B`**, `fletch_web` **`1,362,657 B`** (`+0 B` byte-exact isolation, all **`0` imports**).

## [0.1.0-beta.9] - 2026-12-27

Ships the **M90 3D Collision & Physics King** overhaul plus full **Adversarial Review #25** remediation (`51/51` findings closed or documented across Batch A and Batch B): AoSoA 8-wide SIMD TGS Softness, 4-wide SIMD dual-tree `QuadBvh3D`, persistent `ContactManifoldCache3D` warm-starting & contact recycling, full articulated joints (`Fixed`, `Slider`, `SwingTwist`, `Generic6Dof`, breakable events, implicit PD servos, `Ragdoll3D` `80/80` settling), `Cylinder`/`TaperedCapsule`/dynamic `CompoundShape3D` PAT inertia & CCD, SIMD-colored two-way `Cloth3D` with dihedral bend (`2.35×` faster), deterministic `"FPS3"` `PhysicsSnapshot3D`, compact `4 B/tri` `TriMeshNeighbors3D`, and **`77/77` statically proved kernels (`0 checked`)**.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.9 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.9 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.9 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Breaking Changes

- **`TriMeshNeighbors3D` `4 B/tri` Compaction (`pkg/fletch/collision3d.blood`, `A4-07`):** Removed 6 `pub` fields (`face_normals`, `edges`, `welded_verts`, `vert_avg_normals`, `vert_min_dot`, `vert_tri_count`) and replaced them with packed `active_edge_flags: Vec<u8>` (`1 B/tri`) and `edge_dihedral: Vec<u8>` (`3 B/tri`), plus `TriMeshNeighbors3D.memory_bytes()`. Callers reading the removed fields directly should use `filter_trimesh_contact_ghost` / `memory_bytes()`.

### Changes

- **AoSoA 8-Wide SIMD TGS, `QuadBvh3D`, Recycling & Sleep (`physics3d.blood`, `physics3d_tgs.blood`, `physics3d_parallel.blood`, `quad_bvh3d.blood`):**
  - Dual-tree 4-wide SIMD `QuadBvh3D` broadphase with NaN-isolated range bounds, bounded query depth, and `(Kinematic, sleeping Dynamic)` pair wake coverage.
  - Contact recycling pinned to un-drifted reference poses with `pc > 0`, `lin_slop = 0.004`, static-aware midpoint shifting, and `-0.005` OBB face clip tolerance so 10- and 20-box stacks remain flat and upright.
  - `ContactManifoldCache3D` tightened to `6.0 cm` matching radius (`0.0036`) with 8-probe linear lookup (`lookup_point` `32/0`, `store_point` `38/0`).
  - Zero-alloc `prepare_island_jobs` / `step_islands` (hoisted `w.island_*` scratch arrays + reverse-pushed ascending linked lists + stamp-indexed `w2l`, `advance_stamp()` before lookup, kinematic and non-island dynamic integration, relaxation `use_rest = true` / `relax_only = true`).
  - Bounded sphere rolling resistance, quiet awake `sleep_timer` preservation, kinematic `1e-12` sleep guard, half-sleeping jointed pair wake, and symmetric `inv_mb > 0.0` write-back guards (`2_sleep_512` settles `512/512` at **`63.5 ns/step`**).
- **Articulated Joints, `Ragdoll3D`, `Compound3D`, `Cloth3D`, `CharacterState3D` & `PhysicsSnapshot3D`:**
  - Canonical `+X/+Y/+Z` `add_d6_joint` frame, vector reaction force/torque accumulation, `d6_jl0..2`/`d6_ja0..2` accumulated limit clamping, Box2D v3 Softness (`- cfm_frac * j_acc` outside `/ k`, zero slop deadband when `cfm_frac > 0`), once-per-step `apply_all_joint_angular_damping`, implicit PD servos on `Hinge`/`SwingTwist`/`Slider`, per-axis DOF lock masking (`eff_inv_m_along`, `k_point_col_locked`), and non-TGS solver joint breaking + axis locks.
  - `Ragdoll3D` hip limits corrected (`y=0.65, z=1.10`), `joint_damping: 12.0`, scale-invariant `hz = clamp(10 / sqrt(s), 6, 30)` — **`80/80` limbs sleep cleanly by frame 360** (`0.623 ms/step`).
  - `Compound3D` guards `w.compounds` in `unregister_convex_hull`, normalizes/rotates `local_rot` before PAT inertia, preserves off-center hull AABBs, and routes `.Compound` through `ccd_cast_body_pair` / `ccd_cast_prim_vs_body`.
  - `Cloth3D` fixes dihedral rest angle (`PI`), NaN-safe SIMD `c_lam`, sequential color-15 overflow, and scratch reuse (**`0.352 ms/frame`**, `2.35×` faster).
  - `CharacterState3D` restores `@derive(Copy)` (64 B), fixes moving-platform jumps and `stick_to_floor_dist == 0` opt-out; `PhysicsSnapshot3D` validates `contacts_buf`, `free_list`, `joint_free`, `broken_joints`, and `manifold_cache`.
- **Benchmarks (`docs/BENCHMARKS.md` Section 9, AMD EPYC 9355P `--release`):**
  - `1_pile_512_mixed`: **`1.318 ms/step`** (`-30.3%` vs M83 `1.890 ms/step`).
  - `2_sleep_512`: **`512/512` asleep**, **`63.5 ns/step`** (`0` contacts).
  - `3_stack_256_4x4x16`: **`0.438 ms/step`** (`99,661` contacts).
  - `4_ragdoll_8x10`: **`0.623 ms/step`**, **`80/80` asleep by frame 360**.
  - `5_cloth_16x16_4x4`: **`0.352 ms/frame`** (`2.35×` faster than initial M90).
  - `6_snapshot_128`: **`0.050 ms/roundtrip`**.
  - `7_parallel_8x16`: `step` **`0.225 ms/step`** vs inline zero-alloc `step_islands` **`0.334 ms/step`**.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: Linux **`304/304`** (`70` skipped, `0` failed, `0` refused).
- `blood test --seeds 0:64 -k 'property:'`: **`67/67` passed**.
- Standalone `--prove`: **`77/77`** kernels at `0 checked` (enforced across `linux`, `macos`, and `windows` CI).
- Super Mango Whimsy real-asset `round4_probe` (read-only temp copy): **`9/9` passed** (`224/224` combined workspace, `0` lint findings).
- Deterministic `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z` (`clang 18` / `lld 18`): `collision_arena_web` **`910,509 B`** (`sleepAfter30=4/21`, `audio_peak=0.238`), `terra_bot_web` **`761,355 B`** (`audio_peak=0.170`, `v2=6rt/7pfx`), `nebula_drift_web` **`299,111 B`** (`audio_peak=0.200`), `fletch_web` **`1,362,657 B`** (`m85=ok`, `showcase=ok`, `helpers=ok`) — all **`0` imports**, `stable30=ok`.

## [0.1.0-beta.8] - 2026-12-27

Adds `Skybox3D.elevation_bias` across CPU and all 6 GPU backends (zero ABI break), engine-level zero-redundant-upload GPU texture caching for WebGPU/WebGL2, `WebGpuRecorder.env_map_slot` retention across `unload_texture` before `export_m15_ext`, hardware-instanced rendering across all 4 `1280×720` flagship zero-import Wasm32 demos (**3.5×–15.0× faster steady-state CPU frame times, `0 B/frame` GPU texture uploads**), and polished horizon-matched ocean fade, smooth snow-capped alpine peaks, and stipple-free terrain PBR.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.8 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.8 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.8 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Cross-Backend Skybox Horizon Bias (`pkg/fletch/render3d.blood`, all 6 GPU backends / 7 shaders):**
  - Adds `Skybox3D.elevation_bias` packed into existing `fx_params.w` (zero ABI break) across CPU `eval_sky_rgb_hdr`, Metal (`fletch_mac.m`), iOS Metal (`fletch_ios.m`), Linux Vulkan (`fletch_linux.c`), Android Vulkan (`fletch_android.c`), Windows D3D11 (`fletch_win.c`), and WebGPU/WebGL2 (`WGSL_M15_SKYBOX` + `GLSL_M15_FS_SKY`).
- **WebGPU/WebGL2 Zero-Upload Texture Caching & Env-Map Retention (`pkg/fletch_web/`):**
  - Adds `FrameControl.reuse_cached_texture(width, height, srgb)` exporting bit-30 zero-byte reuse descriptors (preserving wrap/filter/anisotropy/sRGB flags and allowing clean `unload_texture` on cached placeholder slots across `GpuPassCanvasLite`, `GpuPassCanvas`, and `GpuCanvas`), paired with dual 32-bit FNV-1a word hashing (`hashRgbaWords`) in `bridge.mjs` to skip redundant `writeTexture`/`texSubImage2D` + mipmap generation and report smoothed `wasmMs` via `onFrame`.
  - Adds `WebGpuRecorder.env_map_slot` tracking across `set_env_map_3d`, `is_tex_slot_referenced`, `reset_frame`, `export_m15_ext`, and `unload_texture` so environment maps unloaded after binding remain exported for the active frame with deferred slot recycling.
- **Hardware-Instanced `1280×720` Flagship Wasm32 Demos (`examples/`, `site/`):**
  - Converts repeated draw loops across **Collision Arena**, **Nebula Drift**, **Terra Bot**, and **Celestial Observatory** to `fletch.draw_mesh_instanced_3d` and reuses cached GPU textures on warm frames (`0 B/frame` uploads):
    - `nebula_drift_web`: `11.26 ms/f` → **`0.75 ms/f` (`1,333 FPS CPU`, `15.0×` faster)**, `v3` `16,768 → 4,309` (`-74%`), `d3x` `74 → 21` (`-72%`), `inst=153`.
    - `collision_arena_web`: `11.92 ms/f` → **`1.55 ms/f` (`643 FPS CPU`, `7.7×` faster)**, `v3` `23,881 → 9,162` (`-62%`), `d3x` `68 → 34` (`-50%`), `inst=151`.
    - `terra_bot_web`: `10.58 ms/f` → **`3.03 ms/f` (`330 FPS CPU`, `3.5×` faster)**, `inst=76`.
    - `fletch_web_showcase`: **`3.10 ms/f` (`323 FPS CPU`, 3 live WGSL Shader3D shaders)**, `v3=13,883`, `d3x=31`, `inst=90`.
  - Matches Observatory's `water_sh` far horizon fade + `sun_glow` + `volumetric_mist` directly to `Skybox3D.horizon` (eliminating the sunset horizon seam on both WebGPU and WebGL2), upgrades Terra Bot's mountain ring to `96×6` smooth shared-vertex alpine peaks (`576` verts, no stretched rock texture), and softens terrain PBR normal scale (`0.48 → 0.18`) to eliminate steep-slope stippling.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `clang -std=gnu23 -Wall -Wextra -fsyntax-only pkg/fletch_linux/linux/fletch_linux.c`: clean; `node --check` on `bridge.mjs`, `verify.mjs`, `verify_browser.mjs`: clean.
- `blood test --skip-tag display`: Linux **`291/291`** (`70` skipped, `0` failed after rerunning transient parallel timeout on `fletch_linux.M10`; CI gates `linux`, `macos`, `windows` + CodeQL).
- `blood test --seeds 0:64 -k 'property:'`: **`66/66` passed**.
- Linux Lavapipe ASan (`collision_arena_web`, `terra_bot_web`, `fletch_linux`, `fletch_android`): **`39/39` passed** (`0` failed, `0` refused).
- Standalone `--prove`: **`67/67`** kernels at `0 checked`.
- Super Mango Whimsy real-asset `round4_probe`: **`9/9` passed** (`0` lint findings).
- Deterministic `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `collision_arena_web` **`695,351 B`**, `terra_bot_web` **`607,435 B`**, `nebula_drift_web` **`299,111 B`**, `fletch_web` **`1,359,776 B`** (`0` imports, `sleepAfter30=4/21`, `texBytes=0` & `env_slot>0` cached check, `stable30=ok`, `helpers=ok`).
- Mac Mini hardware Metal Chrome 159 CDP (`1280×720`): **`24/24` passed** (`0` console/WebGPU/AudioWorklet errors).

## [0.1.0-beta.7] - 2026-12-27

Elevates all 4 flagship zero-import Wasm32 demos (**Collision Arena**, **Celestial Observatory**, **Nebula Drift**, and **Terra Bot**) to crisp `1280×720` 16:9 HD showcase quality on hardware Metal Chrome 159 CDP, replaces directional sine procedural heightmaps with isotropic periodic hash-interpolated FBM PBR maps, fixes cross-API slope-scaled PCSS shadow bias across WebGPU and WebGL2, adds `Cloth3D.set_particle_state` and `image_height_to_normal`, and lands two Super Mango Whimsy Round 8/9 upstream polish items: stall-free triple-buffered `fletch_mac_mesh_update` / `fletch_mac_mesh_set_tangents` and `PostFxPass.agx` white-point documentation.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.7 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.7 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.7 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Core Helpers & Documentation (`pkg/fletch/cloth.blood`, `pkg/fletch/textures.blood`, `pkg/fletch/postfx.blood`):**
  - Adds `Cloth3D.set_particle_state` for persistent cross-frame cloth initialization/perturbation and `image_height_to_normal` for procedural tangent-space normal maps.
  - Documents `PostFxPass.agx`'s 16.5-stop `[-12.47393, +4.026069]` EV mapping (linear `1.0`–`2.5` maps to `~209`–`214/255` before post-gain) and recommended `exposure`/`punch`/`vignette_grade` pairing for crisp `240`–`252/255` whites.
- **Metal Dynamic Mesh Ring (`pkg/fletch_mac/mac/fletch_mac.m`):**
  - Adds epoch-tracked triple-buffered `vbufRing`/`ibufRing` storage on `FletchMeshSlot` (`FletchEpoch` completion handler + atomic max advance) so per-frame `fletch_mac_mesh_update` cycles through idle buffers with zero `sync_gpu_before_tex_mutate` stalls and removes the redundant GPU wait in `fletch_mac_mesh_set_tangents` (which already replaces `tbuf` immutably).
- **WebGPU/WebGL2 Shadow Parity & `1280×720` Flagship Demos (`pkg/fletch_web/web/bridge.mjs`, `examples/`, `site/`):**
  - Adds identical slope-scaled + disk-radius PCSS shadow bias in both WebGPU WGSL `fs_3d` and WebGL2 GLSL ES 3.00 `GLSL_M15_FS_3D`, upgrades `DemoStage.astro` to `1280×720` 16:9 HD with refreshed Round 4 posters, and expands `COMPACT_DEMO_LIMITS`.
  - Upgrades **Collision Arena** (`680,066 B`, `sleepAfter30=5/21`), **Terra Bot** (`602,923 B`, `v2=6rt/7pfx`), **Nebula Drift** (`284,689 B`, `-60.4%` vs M18), and **Celestial Observatory / PBR & Shader Diorama** (`1,357,824 B`, `m85=ok`, `showcase=ok`) with isotropic 4-octave periodic value-noise FBM PBR textures, obsidian-slate ziggurat & aurora sky, persistent cloth banner, Swiss Alps cobalt sky + pointed Matterhorn mountain ring + 5-tier alpine pines, tectonic basalt strata + ruby-crimson hazard orbs, veined Roman marble architraves, astrolabe lanterns, unified sun direction, and Gerstner solar-glint ocean shaders.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: Linux **`289/289`** (`70` skipped, `0` failed, `0` refused; CI gates `linux`, `macos`, `windows` + CodeQL).
- `blood test --seeds 0:64 -k 'property:'`: **`66/66` passed**.
- Standalone `--prove`: **`67/67`** kernels at `0 checked`.
- Deterministic `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `collision_arena_web` **`680,066 B`**, `terra_bot_web` **`602,923 B`**, `nebula_drift_web` **`284,689 B`**, `fletch_web` **`1,357,824 B`** (`0` imports, `stable30=ok`, `helpers=ok`).
- Mac Mini hardware Metal Chrome 159 CDP (`1280×720`): **`24/24` passed** (`0` console/WebGPU/AudioWorklet errors).

## [0.1.0-beta.6] - 2026-12-26

Delivers Metal/iOS TBDR `MTLRenderCommandEncoder` pass coalescing, linearized AgX tonemapping (eliminating double-sRGB shadow lift at `gamma = 2.2`), Lagarde F0-tinted sky IBL + equirectangular environment maps, per-vertex `vec4` tangents (`TBN`) across CPU and all 6 GPU backends, procedural `Skybox3D` starfield/aurora + `sky_shader` hooks, Web `R5-03` custom 2D/PostFX (`draw_shader_texture_depth`), Web HDR RT skybox rendering, Physics3D sleep/Baumgarte/TGS fixes, Adversarial Review #24 remediation (`docs/ADVERSARIAL-REVIEW-M86.md`), and 4 flagship zero-import Wasm32 demos led by **Collision Arena**.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.6 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.6 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.6 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Metal/iOS TBDR Pass Coalescing, Linearized AgX & Sky IBL / Equirect Env Maps (`fletch_mac.m`, `fletch_ios.m`, `postfx.blood`, `render3d.blood`, `physics3d.blood`):**
  - Coalesces consecutive compatible 3D draws sharing the active render target/pass into a single `MTLRenderCommandEncoder` (`activeEnc`), cutting TBDR `Load`/`Store` DRAM bandwidth on 4× MSAA `RGBA16F` + `Depth32F` targets. Pre-uploads dynamic tangents before encoder acquisition and resets `tbuf3dOff` cleanly per frame.
  - Linearizes `AgxTonemap` polynomial output before `pow(1/gamma)` (using scalar `safe_pow1` across GLSL 450 / GLSL ES 3.00 / WGSL / HLSL / MSL / CPU) so callers using `gamma = 2.2` / `PostFxPass.agx_default` no longer double-encode shadows.
  - Adds Lagarde F0-tinted Fresnel sky IBL specular reflections and equirectangular environment maps (`gen_env_equirect_from_skybox`, `set_env_map_3d`) with self-attachment fallback safety on WebGPU/WebGL2.
  - Excludes static/kinematic bodies from `physics3d_solve_contacts` Baumgarte contact-count divisor and skips sleeping-vs-static pairs during narrowphase emission.
- **Per-Vertex `vec4` Tangents (`TBN`), `Skybox3D` Starfield/Aurora/`sky_shader` & Web `R5-03` (`shader3d.blood`, `anim.blood`, `model.blood`, `runtime_web.blood`, `bridge.mjs`):**
  - Adds per-vertex `vec4` tangents (`xyz` + handedness `w`) through glTF `TANGENT` import, `skin_tangents_into`, CPU eval, and all 5 GPU emitters (MSL, GLSL 450, HLSL 50, WGSL, GLSL ES 300).
  - Extends `Skybox3D` with procedural starfield, dual-curtain aurora layers, and custom `sky_shader` support across native and Web backends, plus offscreen/HDR RT skybox rendering on WebGPU/WebGL2 (encoding target `rtSlot` in `WebM15ExtHeader.has_skybox` upper bits with zero ABI break).
  - Wires `R5-03` custom 2D `ShaderId` / `draw_shader_texture_depth` PostFX into `GpuPassCanvas` + `bridge.mjs` WebGPU/WebGL2.
- **Adversarial Review #24 (`docs/ADVERSARIAL-REVIEW-M86.md`):**
  - Remediated all `6` P0, `13` P1, and targeted P2/P3 findings across Metal/iOS `activeEnc`, linearized AgX GLSL emitters, `fletch_win_shader_destroy`, tangent buffers, CSM/RT transitions, equirect fallback, and Web `R5-03`.
- **Flagship Zero-Import Wasm32 Demos (`examples/collision_arena_web/`, `terra_core`, `nebula_core`, `fletch_web_demo`):**
  - Added **Collision Arena** (`collision_arena_web.wasm`, `621,850 B`, `0` imports, `caps: []`) as the default showcase tab: supersonic bullet CCD waking sleeping stone towers (`sleepAfter30=2/15`), ghost-edge `TriMesh` ramp + capsule mover, 8-wide SIMD convex hull SAT avalanche, 10-limb humanoid ragdoll + pendulum + XPBD cloth banner, `V` collision inspector, and HDR SSAO + volumetric mist + Dual-Kawase bloom + linearized AgX.
  - Upgraded **Terra Bot** (`terra_web_frame_v2`, `548,615 B`), **Nebula Drift** (`nebula_web_frame_v2`, `264,267 B`), and **PBR & Shader Diorama** (`fletch_web_build_showcase_frame`, `1,338,899 B`) with HDR `RGBA16F`, skybox starfield/aurora, clearcoat astrolabe + equirect IBL, tangent-mapped monoliths, animated `Shader3D` water, 2-cascade CSM, orbit controls, and contextual action bars.
- **Upgrade note (Super Mango Whimsy / consumers):** Remove any temporary `PostFxPass.agx` `gamma: 1.0` workaround and use `gamma: 2.2` / `PostFxPass.agx_default`.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: Linux **`288/288`** (`70` skipped, `0` failed, `0` refused; CI gates `linux`, `macos`, `windows` + CodeQL).
- `blood test --seeds 0:64 -k 'property:'`: **`66/66` passed** (`0` failed, `0` refused).
- Standalone `--prove`: **`67/67`** kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`).
- Linux Lavapipe ASan: `collision_arena_web` `2/2`, `terra_bot_web` `1/1`, `fletch_linux` `23/23`, `fletch_android` `12/12` (`0` failed).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z` (`clang 18` / `lld 18`): `collision_arena_web` **`621,850 B`**, `terra_bot_web` **`548,615 B`**, `nebula_drift_web` **`264,267 B`**, `fletch_web` **`1,338,899 B`** — all `0` imports, `m85=ok`, `showcase=ok`, `v2=5rt/6pfx`, `sleepAfter30=2/15`, `stable30=ok`, `helpers=ok`.
- Hardware Metal Chrome 159 CDP (`verify_browser.mjs`, Mac Mini): **`24/24` passed** (`0` console/WebGPU/AudioWorklet errors, `4/4` `800×600` WebGPU posters committed in `site/public/posters/`).

## [0.1.0-beta.5] - 2026-12-26

Upgrades pure-Blood 3D collision & rigid-body physics with `TriMesh`/`Heightfield` ghost-edge elimination, flicker-free 4-point max-area contact manifold clustering, paired-child dynamic BVH, portable 8-wide `std.simd` SoA hull support/SAT + Gauss-map culling, opt-in fast-body bullet CCD, sleep islands, 8-wide dirty-pose contact recycling, and static-last graph-colored wide SIMD TGS `Softness` solving — backed by 4 new strict `--prove` kernels (`67/67` total at `0 checked`) and full Adversarial Review #23 remediation (`docs/ADVERSARIAL-REVIEW-M83.md`).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.5 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.5 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.5 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **3D Ghost-Edge Elimination, 4-Point Manifold Clustering & Paired-Child Dynamic BVH (`collision3d.blood`, `physics3d.blood`, `world_synergy.blood`):**
  - Precomputed directed half-edge adjacency and dihedral Voronoi planes (`TriMeshNeighbors3D`, `GhostVerdict`, `NEIGHBOR_TOLERANCE = sin(1°)`), plus analytical heightfield neighbor lookup (`filter_heightfield_contact_ghost`, single-sided upward normals, `field.origin().y` respected across sweeps). Eliminates snagging across flat/convex/concave/cliff triangle seams (`100.00%` velocity retention over 20 coplanar triangles).
  - Implemented `cluster_manifold_points_4` / `reduce_spread_candidates_4` with tangent-plane projection, canonical sort for permutation stability, `0.25 * MANIFOLD_LINEAR_SLOP` depth tie-breaking, full convex-hull exterior gain sum, collinear unique-index guards, `is_finite` filtering, and `> 64` extreme-point retention.
  - Added `DynamicBvh3D` paired-child dynamic BVH (`36 B` `Copy` nodes, fat-AABB hysteresis, larger-half-first balanced rebuilds, height auto-rebalance above depth `40`) and strict proved kernel #64 `fletch.collision3d_dyn_bvh_aabb_candidates` (`13 proved, 0 checked`, `1.79×` faster than linear scan on `512` boxes).
- **8-Wide Portable `std.simd` SoA Hull Support/SAT & Opt-In Bullet CCD (`gjk3d.blood`, `physics3d.blood`, `world_synergy.blood`):**
  - Added `ConvexHull3D.{soa_vx, soa_vy, soa_vz, inscribed_radius}`, `CollideScratch`, `wide_support_x8` (proved kernel #65, `13 proved, 0 checked`, `5.82×` faster than scalar on 64-vertex hull), `sphere_clears_hull_x8` (8-wide finiteness bitmask, `f64` shifted `perp` check with relative tolerance), `gauss_map_edges_build_minkowski`, `gjk_collide_box_hull_sat`, and `gjk_collide_hulls_sat` (`20.41×` faster than raw GJK+EPA on separated near-pairs).
  - Added opt-in `Body3DDef.with_bullet` / `set_body_bullet` / `is_body_bullet` continuous collision detection using `f64` GJK-Raycast with relative-motion head-on sweeping, `pair_blocked_by_joint` checks, order-independent `ccd_pos_scratch` pullbacks, `step_on_terrain` `th.t <= d_len` + downward-normal guard, and `step_with_collision` mirror-filter + `ignore_body` handling (`100/100` thin-wall stops at `240 m/s`).
- **Sleep Islands, Dirty-Pose Recycling & Static-Last Colored Wide SIMD TGS (`physics3d.blood`):**
  - Added union-find sleep islands (`set_sleep_enabled`, `island_count`, `is_body_sleeping`, `wake_body`, `wake_all`) checking all dynamic bodies on velocity/finiteness, with wake hooks on gravity changes, `set_gravity_scale`, `set_body_kind` (clearing sleep & bullet flags when leaving `.Dynamic`), and static/kinematic `despawn`/`set_position`/`set_rotation`.
  - Added `physics3d_recycle_contacts_x8` (proved kernel #66, `43 proved, 0 checked`), `Softness3D.new` (with overflow guards), `SolverColorScratch3D`, `physics3d_color_constraints` (dead/stale/self guards, static-last color `10`), `WideTgsScratch3D` (with `packed_ci` eliminating scatter drift), `physics3d_solve_contacts_wide_tgs` (proved kernel #67, `51 proved, 0 checked`, `NaN`/negative/Coulomb-tail hardening), and `physics3d_solve_colored_tgs_impl` (`rest_bias`, interleaved joint solves, sequential overflow color `11` before static-last `10`, post-normal sequential `t1`/`t2` Coulomb friction eliminating resting-box yaw pinwheels, bias-free relax pass, and static-excluded Baumgarte divisor).
- **Adversarial Review #23 & Benchmarks (`docs/ADVERSARIAL-REVIEW-M83.md`, `docs/BENCHMARKS.md`):**
  - Remediated all verified P0/P1 and targeted P2/P3 findings across 4 axes (`1 P0`, `11 P1`, `15 P2`, `10+ P3`), removed dead allocated fields (`BodyPose3D`, `ContactCacheEntry3D`, `cached_poses`, `pair_cache`, `cache_contacts`, `soa_nx/ny/nz`, `edge_mask` — saving ~3.2 MiB per max-sized world), added regression tests, and recorded AMD EPYC `--release` benchmarks in `docs/BENCHMARKS.md` Section 7.
- **Pre-alpha API note:** `ConvexHull3D` adds 4 public fields (`soa_vx`, `soa_vy`, `soa_vz`, `inscribed_radius`) without defaults; use `ConvexHull3D.from_points` / constructors instead of raw struct literals. `set_tgs_solver_enabled` applies to `step`/`step_on_terrain` (`step_with_collision` continues to use `physics3d_solve_unified`).

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: Linux **`278/278`** (`68` skipped, `0` failed, `0` refused; CI verifies `linux`, `macos`, `windows` + CodeQL).
- `blood test --seeds 0:64 -k 'property:'`: **`66/66` passed** (`0` failed, `0` refused).
- Standalone `--prove`: **`67/67`** kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`).
- Linux ASan (`ASAN_OPTIONS=detect_leaks=0`): `fletch_linux` `21/21`, X11 Xvfb `1/1`, Weston Wayland `1/1`, `fletch_android` `12/12`, `terra_bot_web` `1/1`; C23 `-std=c23 -fno-gnu-inline-asm -Wall -Wextra -Werror -fsyntax-only` clean on `fletch_linux.c` & `fletch_android.c`.
- Real-asset probe (`round4_probe` temp copy): **`206/206` passed** (`9/9` probes + `197` fletch tests, `ok: check`, `0` lint findings).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z` (`clang 18` / `lld 18`): `fletch_web` **`691,591 B`**, `nebula_drift_web` **`194,702 B`**, `terra_bot_web` **`471,528 B`** — all `0` imports, `gpumesh=ok`, `hdr_diorama=ok`, `m57_diorama=ok`, `stable30=ok`, `helpers=ok`.

## [0.1.0-beta.4] - 2026-12-26

Adopts high-leverage pure-Blood `0.0.22` techniques (portable `std.simd` framebuffer/audio kernels, reusable triple-box blur & `PngEncoder`, analytic scanline glyph rasterizer, GPOS PairPos Format 2 + ExtensionPos, composite point anchors, TTC extraction, pure-Blood CFF1/Type 2 `.otf`, and pure-Blood `Path2D` with affine-invariant arcs, analytical bounds, dashing, joined strokes, and analytic AA), closes all Super Mango Whimsy Round 5 findings (`R5-01`, `R5-02`, `R5-03` `GpuCanvas`, `R4-06` `DXGI_STATUS_OCCLUDED`, Linux/macOS focus-loss rumble stops, and Web host polish), and resolves all P1 plus targeted P2/P3 findings from Adversarial Review #22 (`docs/ADVERSARIAL-REVIEW-M78.md`).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.4 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.4 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.4 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Round 5 Web & Native Fixes (`R5-01`, `R5-02`, `R5-03`, `R4-06`):**
  - Remapped W3C Standard Gamepad button indices strictly on `gp.mapping === "standard"` and mapped `gp.buttons[6..7].value` to `axes[4..5]` (`LeftTrigger`/`RightTrigger`) without double-binding non-standard devices (`pkg/fletch_web/web/bridge.mjs`, `R5-01`).
  - Fixed fallback DOM `ev.button` Right/Middle swap (`[0, 2, 1, 3, 4]`) and ignored invalid button indices instead of fabricating Left-click events (`R5-02`).
  - Wired `draw_shader_texture_depth` on CPU-hybrid `GpuCanvas` with non-finite `dst` and placeholder-texture guards (`sample_depth_f32` returns `1.0` absent-depth sentinel; `R5-03`). Hardware `GpuPassCanvas` custom 2D `ShaderId` PostFX remains tracked for a follow-up (fullscreen `Shader3D` raymarch runs natively across all 5 GPU targets).
  - Preserved `gamepads[0..3]` slot indices in `mountFletchWeb`, added `touchEmulatesMouse` option in `attachWebInputListeners`, hardened `verify_browser.mjs` root containment (`fileURLToPath`, `statSync().isFile()`, `realpathSync`), stopped active rumble/haptics on focus loss in `fletch_linux.c` (`FocusOut`, `wl_kb_leave`, with `EAGAIN`/`EINTR` retry) and `fletch_mac.m` (`windowDidResignKey`), removed GNU file-scope `.deplibs` `__asm__` macros from `fletch_linux.c` and `fletch_android.c` and changed `optional=<lib>` entries in `package.blood` to direct `libs:` entries so external `.Git` FFI consumer builds (`-fno-gnu-inline-asm`) compile and link cleanly, and added `DXGI_PRESENT_TEST` + `Sleep(1)` pacing for `DXGI_STATUS_OCCLUDED` in `fletch_win.c` (`R4-06`).
- **Portable `std.simd` Software Rendering, Blur, `PngEncoder` & Audio Mixer:**
  - Added portable `std.simd` (`u8x16`/`u32x4`/`f32x4`) fast paths in `software.blood` (`Framebuffer.clear`, `fill_rect`, horizontal span alpha/premultiplied/additive/multiply blending, `blit_image`, straight-alpha Porter-Duff translucent blending, `i64` clip math) and `audio.blood` (`audio_mix_accumulate_simd` with finite/denormal flush matching `dsp_flush`, `audio_clamp_stereo_simd`, single-frame non-finite gain-ramp guard). Proved kernels #60 (`fb_blend_span_alpha_simd`, `45/0`) and #61 (`audio_mix_accumulate_simd`, `9/0`).
  - Added reusable `BlurScratch` + single-pass 3rd-order wrapping prefix-sum triple-box blur (`sigma >= 2.0`, 56-bit ceil reciprocal; separable Gaussian for `0 < sigma < 2.0` with tiny-sigma copy guard) and reusable `PngEncoder` composing Blood's `image.png.*` SIMD filters + `CompressScratch` (`32 MiB` trim cap, `u64` row-filter totals).
- **Typography Leap (`ttf.blood`, `text_layout.blood`, `cff.blood`):**
  - Replaced the `4×4` raycast glyph loop with an exact closed-form `f64` analytic trapezoidal scanline integrator (`glyph_edge_left_area`, proved kernel #62 `glyph_scanline_accumulate_band`, `4/0`) backed by reusable `GlyphRasterScratch` and Shell-sorted edge spans.
  - Replaced linear `cmap`/kerning scans with binary search (`O(P+C)` `gid_to_cp` + deterministic duplicate-pair summing), added GPOS PairPos Format 2 + Lookup Type 9 `ExtensionPos` (`'DFLT'`/`'latn'`, `MAX_OT_STEPS`-bounded), unsigned `!is_xy` TrueType composite point-anchor matching + `SCALED_COMPONENT_OFFSET` + nested compounds, and bounded `.ttc` extraction.
  - Added pure-Blood CFF1/Type 2 `.otf` decoder (`pkg/fletch/cff.blood`, `caps: []`) supporting non-CID and CID-keyed `FDArray`/`FDSelect` formats 0 & 3 (incl. `[0.001 ...]` `FontMatrix`), division-free Wang flatness metric, hardened BCD real parsing, and full wiring through `load_font_bytes`, paged/SDF atlases, `FontStack`, and `layout_text_boxed`.
- **Pure-Blood `Path2D` Analytic Vector Paths & Joined Strokes (`path2d.blood`, `shapes.blood`, `software.blood`):**
  - Added `Path2D` (`caps: []`) with exact affine-invariant elliptical `Arc` diagonalization (`f64` `M^T M`), Citardauq `tight_bounds`, negative `round_rect` normalization, atomic `transform`, `PathScratch` (`@budget(max_heap_allocs: 0)`), `flatten_into` (loop-safe `need_new_contour` + control-polygon scale), piecewise 12-chord `.Arc` dashing (`+Inf` period guard), `LineCap`/`LineJoin` joined strokes (incl. narrow corners & 180° `.Round` hairpins; proved kernel #63 `path2d_tessellate_stroke_quads`, `25/0`), `NonZero`/`EvenOdd` slab fills (AABB pruning up to 2048 edges), GPU `draw_path_fill`/`draw_path_stroke`, CPU analytic AA (`Framebuffer.fill_path_aa`/`stroke_path_aa` with coverage-scaled `.Premultiplied`/`.Multiply` and HDR support), and `shapes.blood` joined polyline/rounded-rect stroke helpers.
- **Adversarial Review #22 & Benchmarks (`docs/ADVERSARIAL-REVIEW-M78.md`, `docs/BENCHMARKS.md`):**
  - Audited `b8516ec..HEAD` across 4 axes (`0 P0`, `12 P1`, `20 P2`, `26 P3/nits`), remediated all P1 and targeted P2/P3 defects with regression tests, and recorded real `--release` SIMD/blur/PNG/audio/glyph/`Path2D` timings in `docs/BENCHMARKS.md` Section 6.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: Linux **`267/267`** (`68` skipped, `0` failed, `0` refused); CI covers `linux`, `macos`, `windows`, CodeQL, and Pages build.
- `blood test --seeds 0:64 -k 'property:'`: **`65/65` passed** (`0` failed, `0` refused).
- Standalone `--prove`: **`63/63`** kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`).
- Linux ASan (`ASAN_OPTIONS=detect_leaks=0`): headless **`34/34`** + X11 Xvfb **`1/1`** + Weston Wayland **`1/1`**; C23 `-std=c23 -Wall -Wextra -Werror -fsyntax-only` clean on `fletch_linux.c` & `fletch_android.c`.
- Real-asset probe (`round4_probe`): **`9/9` passed** (`48/48` GLBs, `72/72` KTX2s, `50/50` MP3s, `4/4` Shader3D across `20/20` targets, streaming MP3 `49.1×` RAM reduction & `0.0` parity/drift).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z` (`clang 18` / `lld 18`): `fletch_web` **`691,591 B`**, `nebula_drift_web` **`194,702 B`**, `terra_bot_web` **`420,881 B`** — all `0` imports, `gpumesh=ok`, `hdr_diorama=ok`, `m57_diorama=ok`, `stable30=ok`, `helpers=ok` (expanded R5 gamepad/mouse/touch/`M15_DEFAULT_LIMITS` assertions).

## [0.1.0-beta.3] - 2026-12-26

Resolves all Source Audit Round 4 items (`R4-P2`, `R4-01`, `R4-02`, `R4-03`, `R4-04`, `R4-05b`), verifies `6/6` real-asset probes (`48/48` `EXT_meshopt_compression` GLBs, `50/50` MP3 stems, `72/72` 2K BC7 KTX2 textures), and fixes all **33/33** findings from Adversarial Review #21 (`docs/ADVERSARIAL-REVIEW-M73.md`: `0 P0`, `11 P1`, `22 P2`).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **P0 `EXT_meshopt_compression` Multi-Primitive Reset & Diagnostics (`R4-P2`, `R4-05b`):**
  - Fixed `meshopt_decode_index_buffer` (`pkg/fletch/meshopt.blood`) so both `codetri == 0xFE` and `0xFF` reset `next = 0` when `codeaux == 0x00`, fixing all multi-primitive `EXT_meshopt_compression` GLBs (`48/48` real GLBs parsed cleanly with `0` non-finite vertices/skin weights).
  - Mapped `MeshoptError` variants semantically into `ModelError` (`model.blood`) instead of collapsing errors to `InvalidGlb`, split `Truncated` vs `TrailingData` cursor checks, rejected post-decompression filters on `TRIANGLES`/`INDICES`, added strict `bufferView.byteStride`/`buffer`/`filter` validation, and added `meshopt_encode_index_sequence_checked`.
- **Streaming MP3 Music Decoder & Sample-Locked Multi-Stem Start (`R4-04`):**
  - Added pure-Blood streaming `Mp3Stream` (`mp3.blood`) with frame-by-frame bit-reservoir/MDCT/QMF state, Xing/LAME priming/padding trim, `open_pretrimmed`, full-frame `synth_pcm = false` open probe, and dynamic `min_reserv` (`511`/`255`) backward seek pre-roll. Cuts World 1 3-stem BGM RAM from `18.43 MB` eager PCM down to `~0.37 MB` compressed + `~105 KB` scratch (`~37×` reduction; all 50 stems `1.97 MB` compressed vs `96.83 MB` PCM).
  - Added `Mixer.insert_music_mp3` (keeping `Mp3Stream.open` outside mixer mutexes across all 6 audio layers) and atomic frame-0 aligned `play_music_sync(ids: [MusicId])` across `Mixer`, `service Audio`, and all 7 backends.
- **Cross-OS Gamepad Rumble / Haptics (`R4-01`):**
  - Added `set_gamepad_vibration(pad: u32, left_motor: f32, right_motor: f32, duration_sec: f32) -> bool` on `service Input` and `InputState` across all 7 backends: Windows `XInputSetState`, Linux `evdev` `FF_RUMBLE` (`EVIOCSFF`/`EV_FF`), macOS & iOS `CoreHaptics` (`hapticPlayersL/R[4]`, identity reconciliation across index compaction, warm engines, `GCHapticsLocalityDefault` fallback), Android NDK-safe stub, and Web `Gamepad.vibrationActuator` (`playGamepadRumble`).
- **Web Multi-Touch, 4 Gamepads, Host Helpers & Default Ceilings (`R4-02`):**
  - Added full DOM touch listeners forwarding up to 10 touch points and expanded `WebInputPacketEx` to `308 B` forwarding all 4 gamepads (`gp_connected_mask`, buttons, axes), 5-bit mouse button masks, same-frame key-repeat preservation, and modifier folding into `fletch_web.Input`.
  - Extended `createWebHostHelpers()` with `urlHash()`, `setUrlHash(hash)`, hardened `replaceUrl(url)`, duplicate-preserving hash-aware `urlParams()`, and validated `playGamepadRumble(...)`.
  - Raised `M15_DEFAULT_LIMITS` (`maxTp=4,194,304`, `maxInst=512`, `maxD3x=256`, `maxU3=256`, `maxD3=256`, `maxTd=64`, `maxSd3=128`) while scoping `mountNebulaWeb`/`mountTerraWeb` to compact `COMPACT_DEMO_LIMITS`.
- **Custom PostFX `sample_shadow(uv)` (`R4-03`):**
  - Exposed `sample_shadow(uv)` and `draw_shader_texture_depth` alongside `sample_depth(uv)` across CPU (`Headless.Software`), Metal (macOS/iOS `texture(2)`/`sampler(2)`), Vulkan (Linux/Android `binding=4`), and D3D11 (`t2`/`s2`) with `!shadowActive` / shadow-off `1.0` fallback and collision-safe sentinel rewriting (`shader_transpile.blood`). On Web (`pkg/fletch_web`), removed unused PostFX shadow bindings from preset shaders; custom shadow+depth raymarch uses fullscreen `Shader3D` directly on WebGPU/WebGL2.
- **Adversarial Review #21 (`docs/ADVERSARIAL-REVIEW-M73.md`):**
  - Resolved `33/33` verified findings (`0 P0`, `11 P1`, `22 P2`) across `meshopt`/`model`, streaming MP3/`play_music_sync`, cross-OS rumble/`sample_shadow` shims, and Web input/helpers/limits/PostFX, with targeted regression tests across `pkg/fletch`, `pkg/fletch_web`, and `verify.mjs`.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- Cross-OS CI (`3/3` green on `c15d082`): macOS **`281/281`** (`50` skipped), Linux **`261/261`** (`68` skipped), Windows **`249/249`** (`82` skipped), `0` failed, `0` refused.
- `blood test --seeds 0:64 -k 'property:'`: **`63/63`** passed across Linux, macOS, and Windows.
- Standalone `--prove`: **`59/59`** kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`) across Linux, macOS, and Windows.
- Sanitizers (`--asan`): macOS **`64`** tests (`fletch_mac` `35`, `fletch_ios` `7`, `showcase` `14`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`) + Linux Lavapipe/Xvfb/Weston **`43`** tests (`fletch_linux` `21`, `fletch_android` `12`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`, X11 `1`, Wayland `1`).
- Real-asset probe (`round4_probe`): **`6/6` passed** (`48/48` GLBs, `99` parts, `69,810` verts, `333,462` idxs, `0` non-finite, `45` clearcoat, `27` emissive, `14` anim, `7` skins, `44` clips, `0` skin_nf; `72/72` KTX2s; `50/50` MP3s; `20/20` Shader3D targets; `4/4` resizes; `8/8` RT unloads).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z` (`clang 18` / `lld 18`): `fletch_web` `691,360 B`, `nebula_drift_web` `194,702 B`, `terra_bot_web` `420,881 B` — all `0` imports, `gpumesh=ok`, `hdr_diorama=ok`, `m57_diorama=ok`, `stable30=ok`, `helpers=ok` (raised `M15_DEFAULT_LIMITS` verified).
- Hardware Metal Chrome 159 CDP (`verify_browser.mjs`, Mac Mini, SHA-256-verified Pages Wasm32): **`16/16`** passed (`0` console/WebGPU/AudioWorklet errors, `15/15` PNGs visually audited and pixel-diffed vs baseline with zero regressions).

## [0.1.0-beta.2] - 2026-12-26

Completes all 18/18 Round-3 Studio audit items (`R3-01`–`R3-18`) across desktop OS backends, `Shader3D`/PostFX, WebGPU/WebGL2, glTF PBR/meshopt, dynamic Huffman codecs, KTX2/BC7, native audio rings/WASAPI/DSP/MP3, and immediate-mode Studio UI, plus resolves all **47/47** findings from Adversarial Review #20 (`docs/ADVERSARIAL-REVIEW-M69.md`). Also unifies `fletch.WindowControl`, adds GA4 Consent Mode v2 to the docs site, and passes `16/16` live Metal Chrome 159 CDP checks (15/15 PNGs visually audited).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.2 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.2 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.2 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Desktop OS, Windowing, Input, DPI, Portal, File Drop & Vulkan Culling (`R3-01`–`R3-05`, `R3-15`, `R3-16.3`/`R3-16.4`):**
  - Fixed Linux and Android Vulkan CCW backface culling (`R3-01`).
  - Fixed macOS `performKeyEquivalent:`, `Cmd` key-up synthesis, left/right modifiers, `NSTrackingArea`, and backing-scale delegate (`R3-02`, `R3-16.3`).
  - Upgraded Windows to Unicode `W` window APIs, Per-Monitor V2 DPI, `Alt+F4`, `SetCapture`, and Win32 `FileDialog` (`R3-03`, `R3-05`).
  - Hardened Wayland `prepare_read`, cursors, HiDPI, key repeat, X11 UTF-8/XIM, `dlopen` `libdbus-1` / private XDG Portal dialogs, and drag-and-drop (`R3-04`, `R3-05`).
  - Added Linux `xpad`/Steam Deck D-Pad HAT + axis remapping and `pad.name` (`R3-15`).
  - Unified window lifecycle controls under `fletch.WindowControl` (`R3-16.4`).
- **`Shader3D`, Depth Copy, PBR Lights/Fog & SSR (`R3-06`–`R3-08`, `R3-13`):**
  - Added `Shader3D` world-space vertex displacement `displace_world` (`R3-06`), `copy_render_texture_depth` across all 7 backends (`R3-07`), and expanded `Shader3D` transpiler/CPU execution to `1024 B` Params, `8` auxiliary texture slots, arrays, `mat3x3f`, varyings, and `discard;` (`R3-08`).
  - Unified `rig_lights[1..3]` and `Fog3D` parity in `Shader3D` and fixed SSR ray-depth march + self-intersection bias (`R3-10.3`, `R3-13`).
- **WebGPU/WebGL2, glTF PBR, Dynamic Huffman Codecs & KTX2 (`R3-10`, `R3-12`, `R3-17`, `R3-18`):**
  - Fixed WebGPU/WebGL2 mipmaps & anisotropy, compressed-texture slot reuse, `aux` wrap modes, multi-RT `screen_uv()`, `Shader3D` draws above 255, and added `fletch_web/web_host.blood` (`R3-10`).
  - Enabled glTF 2.0 PBR defaults, `SkinnedPart.material_ext`, and `EXT_meshopt` v1 stride decoding (`R3-12`).
  - Added `BTYPE=10` dynamic Huffman inflate golden verification, pre-decode Base64 caps, and lenient Base64url decoding in `codec.blood` (`R3-17`).
  - Fixed KTX2 DFD alignment and reverse mip layout plus CPU BC7 decode fallback (`R3-18`).
- **Audio Rings, WASAPI, Bus DSP, QOA Loops, MP3 Trim & Studio UI (`R3-09`, `R3-11`, `R3-14`, `R3-16.1`/`R3-16.2`):**
  - Hardened macOS/iOS/Android native audio carryover rings and enabled Windows WASAPI `AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM` on an MTA worker (`R3-09`).
  - Wired proved kernel #59 gain ramping into `Mixer.render_interleaved`, expanded concurrent music streams to `16`, added gapless QOA looping with linear interpolation, per-bus `set_bus_effect` / `get_bus_duck_gain`, and MP3 Xing/LAME priming/padding trim (`R3-14`).
  - Fixed UI modal/popup z-order, nested modal stack, stationary-mouse & gamepad popup navigation, macOS/Linux/Win32 IME preedit, `ui_multiline_textbox` caret auto-scroll/PageUp/PageDown/wrap-end/Tab/Undo repeat, and `ui_color_picker` external sync & full hex editing (`R3-11`, `R3-16.1`, `R3-16.2`).
- **Adversarial Review #20 (`docs/ADVERSARIAL-REVIEW-M69.md`):**
  - Resolved `47/47` findings (`5 P0`, `23 P1`, `19 P2`) across native shims & cross-backend MSAA/Vulkan depth copy (`fletch_linux`, `fletch_android`, `fletch_mac`, `fletch_ios`, `fletch_win`), `Shader3D`/PostFX/WebGPU/WebGL2/glTF/KTX2, audio declick/initial-volume snap, MP3 short-padding flush, and UI popup/hex/wrap-delete edge cases, with targeted regression tests.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- Cross-OS CI (`3/3` green on `d2dfe8d`): macOS `275/275` (`49` skipped), Linux `254/254` (`68` skipped), Windows `243/243` (`81` skipped), `0` failed, `0` refused.
- `blood test --seeds 0:64 -k 'property:'`: `63/63` passed across Linux, macOS, and Windows.
- Standalone `--prove`: `59/59` kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`) across Linux, macOS, and Windows.
- Sanitizers (`--asan`): macOS (`fletch_mac` `35/35`, `fletch_ios` `7/7`, `showcase` `14/14`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`); Linux Lavapipe + Xvfb X11 + Weston Wayland (`fletch_linux` `20/20`, `fletch_android` `12/12`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`, X11 `1/1`, Wayland `1/1`).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z`: Linux `clang 18` `fletch_web` `691,360 B`, `nebula_drift_web` `194,702 B`, `terra_bot_web` `420,881 B` (macOS `clang 23`: `677,767 B`, `190,392 B`, `410,341 B`) — all `0` imports, `gpumesh=ok`, `hdr_diorama=ok`, `m57_diorama=ok`, `stable30=ok`, `helpers=ok`.
- Hardware Metal Chrome 159 CDP (`verify_browser.mjs`, Mac Mini): `16/16` passed (`0` console/WebGPU/AudioWorklet errors, `15/15` PNGs visually audited).

## [0.1.0-beta.1] - 2026-12-26

Completes all 15/15 Round-2 Studio parity items (`R2-01`–`R2-15`), adds pure-Blood RFC 1951 deflate/inflate + Base64url + SHA-256 codecs, `EXT_meshopt_compression`, and KTX2 v2 / GPU compressed textures across all 7 backends, adds opt-in `fletch_web.GpuPassCanvasLite` (cutting non-Shader3D Wasm32 builds by 18%–32%), and resolves all 47 findings from Adversarial Review #19 (`docs/ADVERSARIAL-REVIEW-M63.md`).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.1 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.1 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.1 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood Codecs & GPU Compressed Textures (`codec.blood`, `meshopt.blood`, `ktx2.blood`, `caps: []`):**
  - Added pure-Blood RFC 1951 raw deflate/inflate, Base64url, and SHA-256 (`codec.blood`), `EXT_meshopt_compression` decoding (`meshopt.blood` + proved kernel #57 `fletch.meshopt_reconstruct_vertex_plane` `8/0`), and KTX2 v2 + BC3/BC7/ASTC4x4 GPU compressed texture upload across all 7 backends (with CPU BC3 fallback and strict `mip_count <= max_mips` + block-alignment validation).
- **Linear/sRGB Color, Cross-OS PBR Parity, Render State, Anisotropy & PostFX (`R2-01`–`R2-03`, `R2-06`, `R2-07`, `R2-09`):**
  - Added `TextureColorSpace` (`.Srgb`/`.Linear` + `load_texture_srgb` + proved kernel #58 `fletch.srgb_rgba8_to_linear_batch` `18/0`) across all 7 backends to eliminate double-gamma washout.
  - Unified Cook-Torrance GGX diffuse energy conservation `(1 - F) * (1 - metal) / PI` across all 7 backends.
  - Added `RenderState3D` (`begin_render_state_3d`/`end_render_state_3d`: `depth_test`, `depth_write`, `cull_mode`, plus consistent 3D/`Shader3D` `BlendMode`).
  - Added configurable `1x`–`16x` anisotropic texture sampling (`set_texture_anisotropy`).
  - Added `PostFxKind.CasSharpen` (AMD FidelityFX CAS) and `PostFxKind.Ssr` (depth-aware Screen-Space Reflections) -> **15** built-in PostFX passes.
  - Parsed `KHR_materials_emissive_strength` in `model.blood` and added in-place `update_mesh_gpu(id, mesh)` across all 7 backends (`D3D11_USAGE_DEFAULT` on Windows, atomic VB/IB replacement on Metal/D3D11).
- **82-Key Input, Deferred Popups, OS Desktop UX & Pro Text Editing (`R2-04`, `R2-05`, `R2-10`–`R2-13`):**
  - Expanded `Key` to 82 keys (+16 navigation/punctuation keys), wired `Home`/`End`, and switched Studio editing shortcuts (`Ctrl/Cmd+A/C/X/V/Z/Y`) to physical keys with `AltGr` excluded from `KeyModifiers.primary_shortcut()`.
  - Deferred open `ui_dropdown_ex` and `ui_context_menu` rendering/hit-testing/scrolling into an end-of-frame overlay pass with prev-frame click blocking, modal guards, and viewport flip/clamp.
  - Added 11-shape `MouseCursor` + `set_mouse_cursor` across desktop/web, non-blocking async `FileDialog` (Linux XDG Desktop Portal worker thread with `optional=dbus-1`, `kdialog`/`zenity`/`yad` fallback via `fork`/`execvp`, X11 `Xdnd` file drop, Win32 `CoInitializeEx`), and portable `backing_scale`/`is_window_resized`/`is_close_requested`/`cancel_window_close`.
  - Upgraded `ui_textbox_ex`/`ui_multiline_textbox` (click-to-place caret, Shift/drag selection, Up/Down line navigation, word wrap, UTF-8 boundary snapping, pre-draw Cut) and smooth interpolated SV/Hue + `#RRGGBBAA` hex `ui_color_picker`.
- **`Shader3D` Expressiveness, Audio Sub-Buses & `GpuPassCanvasLite` (`R2-08`, `R2-14`, `R2-15`):**
  - Added `Shader3D` readable scene `Depth32F` (`sample_scene_depth`, `screen_uv()` with viewport dims via `ext3d.extra_meta.zw`), 4 auxiliary texture slots + vertex `sample_aux_lod`, `dFdx`/`dFdy`/`fwidth`, 2-cascade CSM+PCSS, `eval_extra_lights`, `sample_sky_ibl`, and shadow-pass vertex displacement across all 5 GPU emitters + CPU.
  - Added `Music`/`Sfx`/`Ambience` sub-bus gains, `AudioDuckMode { Off, Manual, AutoOnSfx }`, loop points with persisted QOA crossfade state, equal-power BGM crossfade, and proved kernel #59 `fletch.audio_apply_bus_gain_ramp_stereo` (`9/0`).
  - Split `Shader3DSlotMap` out of `fletch_web.GpuPassCanvasLite` (`nebula_drift_web`: `189,466 B`, `terra_bot_web`: `409,457 B`, `fletch_web_demo`: `550,532 B`, all `0` Wasm32 imports).
- **Adversarial Review #19 (`docs/ADVERSARIAL-REVIEW-M63.md`):**
  - Resolved `47/47` findings (`11 P0`, `22 P1`, `14 P2`) across core rendering/`Shader3D`/audio/codecs, UI/input/platform, all 5 native C/Obj-C shims (incl. Linux/Android Vulkan `vk_create_depth_resolve_pipe`/`vk_create_shader_pipe_rp`, Windows `ID3DBlob`/`D3D11_USAGE_DEFAULT`/`CheckFormatSupport`, slice ABI `size_t len` on `file_dialog_poll`/`get_ime_preedit`, missing `.h` prototypes), and Wasm32/`bridge.mjs` (WebGPU `lastCasc = -1`, WebGL2 depth-only shadow programs `progSh`/`progShInst`, `depthMapGl` lookup, deferred compressed texture retirement).

### API Notes

- `Mixer.set_bus_ducking` takes `AudioDuckMode { Off, Manual, AutoOnSfx }`.
- `fletch_web.GpuPassCanvasLite` is the opt-in layer for Wasm32 apps that do not use custom 3D shaders.
- `Shader3D` rejects `bool` in `struct Params` and packs `vec3*` at 16B stride. `sample_sky_ibl(dir, roughness)` scales by `ibl_strength` when `has_ibl` is true, else `1.0`.
- `KeyModifiers.primary_shortcut()` returns `(ctrl && !alt) || super_key` (excluding `AltGr`).

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: `256/256` passed (`0` failed, `40` cross-OS skipped, `0` refused).
- `blood test --seeds 0:64 -k 'property:'`: `63/63` passed.
- Standalone `--prove`: `59/59` kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`).
- macOS ASan: `53/53` (`fletch_mac`/`ios`/`showcase`/`terra_bot_web`), `1/1` (`nebula_core` deterministic), `4/4` (`terra_core` M3).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z`: `fletch_web` `550,532 B`, `nebula_drift_web` `189,466 B`, `terra_bot_web` `409,457 B` (`0` imports, `stable30=ok`, `helpers=ok`).
- Chrome 159 CDP (`verify_browser.mjs`): `16/16` passed.

## [0.1.0-alpha.7] - 2026-12-25

Adds native desktop/editor OS platform services (`Clipboard`, `FileDialog`, `Shell`, drag-and-drop files, UTF-8/IME composition, and modifier/shortcut helpers across all 7 backends) and an expanded immediate-mode Studio UI widget kit (`ttf.blood`/SDF font binding, 9 new widgets, modal focus trap, and Gamepad D-pad/Stick navigation).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.7 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.7 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.7 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood Core Platform & Input (`pkg/fletch/platform.blood`, `core.blood`, `replay.blood`, `caps: []`):**
  - Added `KeyModifiers` (`.any()`, `.primary_shortcut()`, `.to_bits()`, `.from_bits()`), `ImeComposition` (`.empty()`, `.is_active()`, `.duplicate()`), `FileFilter`, `format_file_filter_spec`, `is_safe_open_url` (`http://`, `https://`, `mailto:` allowlist), `is_safe_app_name`, and `is_valid_input_scalar`.
  - Added `service Clipboard` (`get_text`/`set_text`), `service FileDialog` (`open_file`/`save_file`), `service Shell` (`open_url`/`app_data_dir`), free wrappers, and deterministic `fletch.Headless.Platform` + `fletch.Headless.PlatformControl`.
  - Extended `InputState`, `service Input`, `fletch.Input.Test`, and `fletch.Headless.Replay` with `dropped_files()`, `text_input()`, `ime_composition()`, full valid Unicode scalar queuing, and `get_key_modifiers` / `is_{shift,ctrl,alt,super}_down` / `is_shortcut_pressed` (keeping `"FRPL"` v1 unchanged).
- **All 6 Hardware Backends (`fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, `fletch_win`, `fletch_web`):**
  - **macOS:** `NSPasteboard`, `NSOpenPanel`/`NSSavePanel`, `NSWorkspace` (scheme-allowlisted), `NSApplicationSupportDirectory`, `NSDraggingDestination` file-drop ring, UTF-16 surrogate pair decoding, IME preedit polling, and `fletch_mac.Platform`.
  - **Linux:** Safe `fork`/`execvp` (`wl-copy`/`wl-paste`, `xclip`/`xsel`, `zenity`, double-fork `xdg-open` — zero `system()`/`popen()`) with in-process headless clipboard fallback, `XDG_DATA_HOME`/`~/.local/share`, and `fletch_linux.Platform`. *(X11 `Xdnd` client message hook deferred to a follow-up.)*
  - **Windows:** `CF_UNICODETEXT` clipboard, `GetOpenFileNameW`/`GetSaveFileNameW`, `ShellExecuteW`, `%APPDATA%`, `DragAcceptFiles`/`WM_DROPFILES`, `WM_CHAR` surrogate pairs, `ImmGetCompositionStringW` IME preedit, `#else` stubs, and `fletch_win.Platform` (`shell32`, `comdlg32`, `imm32` linked).
  - **iOS & Android:** `fletch_ios.Platform` (`UIPasteboard`/`NSPasteboard`, `openURL`, `NSApplicationSupportDirectory`) and `fletch_android.Platform` (safe app-data fallback) + `Input` wiring.
  - **Web (`bridge.mjs`):** Added `openUrl(url)` (strict scheme/control validation + `noopener,noreferrer`) and `attachFileDrop(element, onFiles)` to `createWebHostHelpers()` (asserted in `verify.mjs`).
- **Studio Immediate-Mode UI Kit (`pkg/fletch/ui.blood`, `ui_studio.blood`, `caps: []`):**
  - Added `UiFontMode` (`Bitmap`, `Ttf`, `Sdf`, `SdfGpu`) with `Option<FontAtlas>` binding (`set_font_{bitmap,ttf,sdf,sdf_gpu}`), full UTF-8 `ui_textbox`, Gamepad 0 stick hysteresis + D-pad/`A`/`B`/`LB`/`RB` navigation, 2D spatial focus stepping + `Tab`/`Shift+Tab`, and modal focus trap (`ui_begin_modal`/`ui_end_modal`).
  - Added `ui_dropdown`, `ui_tabs`, `ui_split_pane` (`UiSplitAxis`, `UiSplitResult`), `ui_context_menu_trigger` / `ui_context_menu`, `ui_tooltip` / `ui_draw_pending_tooltip`, `rgb_to_hsv` / `ui_color_picker`, `ui_multiline_textbox` / `ui_multiline_textbox_clipboard` (`Ctrl/Cmd+C/X/V/A`), `ui_virtual_list_range`, `ui_virtual_list`, `ui_outline_row` (`UiOutlineRowState`), and proved zero-alloc kernel **#56** `ui_compute_virtual_row_rects` (`5 proved, 0 checked (100.0% loop-proved)`).

### Verified Snapshot (`v0.1.0-alpha.7`)

- Native/JS syntax: 5/5 C/ObjC `-std=c23 -Wall -Wextra` + 3/3 Node `--check` clean.
- `blood check`: `ok: check`, `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `232/232` passed, `0` failed, `34` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `59/59` passed.
- Standalone `--prove`: `56/56` kernels at `0 checked` (incl. `fletch.ui_compute_virtual_row_rects` `5/0`).
- macOS ASan: `8/8` suites green (`fletch_mac` `29`, `fletch_ios` `10`, `showcase` `7`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Engine Bench #43: `ui_studio_virtual_list_100k_1000=0.01475 ms` (`14.8 ns`/pass, `built=25,000`).
- Wasm32 `--release --opt z`: `fletch_web` `484,174 B`, `nebula_drift_web` `277,729 B`, `terra_bot_web` `499,894 B` (all `0` imports, `stable30=ok`, `helpers=ok`).
- Chrome 159 CDP: `16/16` green.

## [0.1.0-alpha.6] - 2026-12-25

Adds custom 3D vertex/fragment WGSL shaders bound on `Draw3D` (`Shader3DId`), upgraded 3D PBR (`Cook-Torrance GGX`, clearcoat, wrap-SSS, and glTF `KHR_materials_clearcoat`/`KHR_materials_specular`), distance + height fog, 2-cascade CSM + PCSS soft shadows, and 16 local lights (`4 + 12`) across all 7 backends.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.6 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.6 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.6 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Custom 3D WGSL Shaders (`pkg/fletch/shader3d.blood`, `core.blood`, `render3d.blood`, `software.blood`):**
  - Added generational `@derive(Copy)` `Shader3DId`, `Shader3DSceneUniforms` (`288 B`), `Shader3DProg`, `Shader3DSlotMap` (`pack_params_256`), parser/checker (`parse_shader_3d_wgsl`), CPU evaluator, and 3 built-in WGSL presets (`SHADER_3D_WATER_WGSL`, `SHADER_3D_FOLIAGE_WIND_WGSL`, `SHADER_3D_CLAY_STRATA_WGSL`).
  - Added 5 lazy backend emitters (`emit_msl_3d`, `emit_glsl450_3d`, `emit_hlsl50_3d`, `emit_wgsl_3d`, `emit_glsl300_3d`) with cross-API Y-flip, Z-remap, shadow-V mapping, and 2:1 CSM atlas left-half clamping.
  - Added `Draw3D` methods and free wrappers: `load_shader_3d_wgsl`, `unload_shader_3d`, `is_shader_3d_valid`, `set_shader_3d_{f32,vec2,vec3,vec4,color,texture}`, `begin_shader_mode_3d`, and `end_shader_mode_3d`.
- **Upgraded 3D PBR, Fog, CSM/PCSS & 16 Local Lights (`render3d.blood`, `model.blood`):**
  - Added `ShadingModel3D` (`.BlinnPhong`, `.PbrGgx`, `.ClaySss`), `Material3DExt`, `FogMode3D`, `Fog3D`, `CsmShadowConfig`, `ExtraLights3D` (12 extra lights for 16 total), and `Ext3DUniforms` (`944 B`), plus `set_material_ext_3d`, `set_fog_3d`, `set_extra_lights_3d`, and `begin_shadow_cascade_3d`.
  - Added `eval_pbr_ggx_light`, `eval_vogel_sample`, `sample_shadow_csm_pcss`, `rasterize_shadow_batch_3d_atlas`, `rasterize_env_screen_tri_ext`, `rasterize_batch_3d_env_ext`, and `rasterize_batch_3d_custom`.
  - Fixed pre-texture lighting clamp in the legacy `!has_pbr` branch of `rasterize_env_screen_tri_ext` to preserve exact Metal vs. `Headless.Software` parity.
  - Added proved zero-panic batch kernel `eval_pbr_ggx_fog_batch` (**kernel #55**, `12 proved, 0 checked (100.0% loop-proved)`, `@budget(max_heap_allocs: 0)` verified).
  - Parsed glTF 2.0 `KHR_materials_clearcoat` and `KHR_materials_specular` extensions in `model.blood`.
- **All 6 Hardware Backends (`fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, `fletch_win`, `fletch_web`):**
  - Added `Ext3DUniforms` (`944 B`), `Shader3DSceneUniforms` (`288 B`), 2-cascade CSM shadow atlas + PCSS sampling, 16-light evaluation, fog, and custom 3D shader pipelines across Metal, iOS, Vulkan, Android (`#if FLETCH_HAVE_VK_RENDER` guarded), D3D11, WebGPU, and WebGL2 with ABI size assertions on every backend.
  - Extended `pkg/fletch_web` (`caps: []`, zero `ffi:`) with `WebExt3DUniforms` (`944 B`), `WebShader3DScene` (`288 B`), `WebShader3DDesc` (`40 B`), `WebShader3DDraw` (`560 B`), `export_ext_3d`, `export_custom_shaders_3d`, and updated `bridge.mjs` (replacing invalid WGSL matrix `select()` with `if` branch).
  - Added `fletch_web_build_m57_diorama_frame` in `examples/fletch_web_demo/main.blood`, `m57_diorama=ok` in `verify.mjs`, and WebGPU/WebGL2 diorama checks in `verify_browser.mjs` (`16/16` Chrome 159 CDP cases green, PNGs visually inspected).
- **Wasm32 Size Note:** Referencing `Shader3DSlotMap` (WGSL 3D parser + WGSL/GLSL ES 3.00 emitters) inside `GpuPassCanvas`/`GpuCanvas` raised `--opt z` sizes to `fletch_web` `484,174 B`, `nebula_drift_web` `277,729 B`, and `terra_bot_web` `499,894 B` (all `0` imports). Splitting `Shader3DSlotMap` behind an optional layer/flag is planned as a follow-up to reclaim ~100 KB for non-custom-3D-shader builds.

### Verified Snapshot (`v0.1.0-alpha.6`)

- `blood check`: `ok: check`, `blood lint pkg/ examples/`: `0` findings.
- Native/JS syntax: 5/5 C/ObjC `-Wall -Wextra` + 3/3 Node `--check` clean.
- `blood test --skip-tag display`: `225/225` passed, `0` failed, `32` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `58/58` passed.
- Standalone `--prove`: `55/55` kernels at `0 checked` (incl. `fletch.eval_pbr_ggx_fog_batch` `12/0`).
- macOS ASan: `8/8` suites green (`fletch_mac` `28`, `fletch_ios` `9`, `showcase` `7`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Engine Bench #42: `pbr_ggx_fog_4096_100=20.432 ms` (`204.3 µs`/pass, `4,096` verts × `100`).
- Wasm32 `--release --opt z`: `fletch_web` `484,174 B`, `nebula_drift_web` `277,729 B`, `terra_bot_web` `499,894 B` (all `0` imports, `stable30=ok`).
- Chrome 159 CDP: `16/16` green (incl. `m57-diorama-webgpu` `244` and `m57-diorama-webgl2` `242`, `ext3d=true csm=true c3d=2/2`).

## [0.1.0-alpha.5] - 2026-12-25

Adds linear HDR `RGBA16F` render targets, readable `Depth32F` textures, and a cross-backend diorama Post-FX stack (AgX filmic tonemapping, multi-mip Dual-Kawase bloom, depth-aware Tilt-Shift / Split DoF, SSAO + screen-space contact shadows, and depth-aware volumetric mist) across all 7 backends.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood Core & HDR/Depth Targets (`pkg/fletch`):**
  - Extended `RenderTextureId` with `depth_texture` and `hdr`, added `load_render_texture_hdr(width, height, samples)`, `render_texture_depth(rt)`, `render_texture_is_hdr(rt)`, and `draw_postfx_depth(pass, color_tex, depth_tex, dst, time)` on `service Draw`.
  - Added linear HDR `Framebuffer.new_hdr` / `set_pixel_hdr`, `TextureSlotMap.{insert_hdr,insert_depth,update_hdr,update_depth,sample_rgba_f32,sample_depth_f32}` (honoring `.Repeat`/`.Clamp` wrap and `.Point`/`.Bilinear` filtering), and `RenderTextureSlotMap.{insert_ex,insert_gpu_only_ex,remove_pair}`.
  - Fixed `TextureSlotMap.sample_rgba_f32` UV wrapping for non-HDR LDR textures (preserving exact Metal vs. Software parity on `.Repeat` PBR maps).
  - Unclamped HDR 3D vertex/fragment shading and procedural skyboxes (`eval_sky_rgb_hdr`) up to `65504.0` when rendering to HDR targets.
- **Diorama Post-FX Stack (`postfx.blood`, `shader_transpile.blood`, `shader_cpu.blood`):**
  - Added 6 new `PostFxKind` presets (`POSTFX_KIND_COUNT = 13`): `AgxTonemap`, `DualKawaseDown`, `DualKawaseUp`, `TiltShiftDof`, `SsaoContactShadow`, and `VolumetricMist`, plus `DualKawaseBloomChain` (`create`/`render`/`composite`/`unload`) and `apply_postfx_cpu_depth`.
  - Added proved zero-panic batch kernel `agx_tonemap_buffer` (**kernel #54**, `18 proved, 0 checked`, `@budget(max_heap_allocs: 0)` verified).
  - Rewrote `pkg/shader` transpilation to bind `sample_depth` (`depth2d<float> _depth_tex` MSL, `sampler2D _depth_tex` GLSL 450, `Texture2D<float> _depth_tex` HLSL 5.0) and widen fragment output clamps to `65504.0` RGB for HDR targets.
- **All 6 Hardware Backends (`fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, `fletch_win`, `fletch_web`):**
  - Added `RGBA16F` (`RGBA16Float` / `R16G16B16A16_SFLOAT` / `R16G16B16A16_FLOAT` / `rgba16float`) 1× and 4× MSAA render targets, readable `Depth32F` textures with MSAA depth resolve (native Metal resolve, Vulkan `gl_FragDepth`, D3D11 `SV_Depth`), HDR shader pipelines, and `shader_draw_tex_depth` across Metal, iOS, Vulkan, Android (`#if FLETCH_HAVE_VK_RENDER` guarded), D3D11, WebGPU (`texture_depth_2d` + `textureLoad`, `pipeCache` keyed by `${fmt}:${depthFmt}`), and WebGL2 (`EXT_color_buffer_float`/`RGBA16F` fallback + `colorFbo` anti-feedback guard).
  - Raised `pkg/fletch_web` RT limit `8 → 16`, tracked both color and depth slots through deferred mid-frame retirement, exported `fletch_web_build_hdr_diorama_frame` (6-RT ping-pong chain), and verified pixel-identical WebGPU/WebGL2 diorama rendering in headless Chrome 159 (`14/14` CDP cases).

### Verified Snapshot (`v0.1.0-alpha.5`)

- `blood check`: `ok: check`, `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `215/215` passed, `0` failed, `32` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `57/57` passed.
- Standalone `--prove`: `54/54` kernels at `0 checked`.
- macOS ASan: `8/8` suites green (`fletch_mac` `27`, `fletch_ios` `8`, `showcase` `7`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `260,752 B`, `nebula_drift_web` `181,158 B`, `terra_bot_web` `401,024 B` (all `0` imports, `stable30=ok`).
- Chrome 159 CDP: `14/14` green (incl. `hdr-diorama-webgpu` and `hdr-diorama-webgl2`).

## [0.1.0-alpha.4] - 2026-12-25

Resolves all **17 Review #18 findings** across `GpuMeshId`, `pkg/fletch_web/web/bridge.mjs`, all 6 hardware backends, and `pkg/fletch` manifests, and adds end-to-end WebGPU/WebGL2 retained-mesh browser verification.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.4 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.4 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.4 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood Core & Package Hygiene (`pkg/fletch`, `examples/fletch_web_demo`):**
  - Added `test_caps: []` to `pkg/fletch/package.blood` (all 7 `pkg/*` manifests bumped to `0.1.0-alpha.4`) and normalized `examples/fletch_web_demo/package.blood` to `0.1.0`.
  - Privatized `GpuMeshSlot`, `GpuMeshSlotMap` internals, and `SoftwareRenderer.gpu_meshes` with read-only/view accessors (`slot_count`, `slot_is_alive`, `slot_gen`, `slot_counts`, `slot_vertex`, `slot_index`, `push_to_batch`), guarded free-list reuse with `!alive`, and eliminated `std.mem.replace` in `software.blood`.
  - Added index overflow guard in `Batcher3D.push_mesh` and widened/bounded `fletch_web_build_m15_scene` + `fletch_web_measure_ascii` against untrusted Wasm inputs.
- **Native Hardware Backends (Metal, Vulkan, D3D11):**
  - Guarded stale/unloaded `GpuMeshId` draws with `mesh_valid` / `is_mesh_gpu_valid` across macOS, iOS, Linux, Android, and Windows (after device-loss checks on Vulkan/D3D11) and returned `1` (no-op) in C/ObjC `*_submit_mesh_3d` so stale handles never poison `frame_failed`.
  - Reordered empty `(NULL, 0)` instance-slice validation across all 5 C/ObjC `*_submit_mesh_3d` entrypoints plus `fletch_{mac,ios}_submit_batch_3d_inst`.
  - Hardened Vulkan `*_mesh_destroy` (`vk_ready = 0` on `VK_ERROR_DEVICE_LOST`, return `0` on any `vkDeviceWaitIdle` error) and `*_vk_is_active`, added headless `GpuMeshSlotMap` fallback on Linux/Android when `!ctx.vk_active`, and guarded `UINT32_MAX`/`SIZE_MAX` before `realloc` on Linux/Android/Windows.
- **Wasm32 Runtime & `bridge.mjs`:**
  - Masked `target_rt & 0xFFu32` across all 5 clear/retire loops and rewrote `compact_v3_after_clear` to preserve retained `GpuMeshId` draws (`first_index = 0`) and compact uniforms/instances on retained-only and mixed frames.
  - Added `PendingRetireWebMesh` deferred retirement for mid-frame `unload_mesh_gpu`, guarded camera before staging, added `touch_active_rt_if_resumed()` to `GpuCanvas.clear`, and removed dead `WebGpuRecorder.export_gpu_meshes`.
  - Exported `readM15MeshDescs`, `allocM15Scratch`, `freeM15Scratch`, and `createM15WebRenderer` (plus `syncMeshes` / `onBeforeRender` on `mountM15Web`), made `syncMeshes` bounds-validated and exception-safe on WebGPU & WebGL2, sanitized `resolveM15Limits` + `maxRtd` + `ub2` bind-group rebuild, and hardened `createWebHostHelpers()` (`localStorage` absent check, `downloadBlob` `try/finally` + `15s` revoke).
- **Tests, Benchmark & Docs:**
  - Fixed `FLETCH_BENCH_GPUMESH=1` warmup bias (both streaming and retained paths 3-slot warmed, `stream_ck == ret_ck` asserted): `256,000` static + `51,200` shadow = **`307,200` tris/frame** in `stream=1.367 ms` vs **`retained=1.176 ms` (`850 fps`, `1.16×` faster)**.
  - Added `fletch_web_build_gpumesh_frame`, `verify.mjs` (`gpumesh=ok, helpers=ok`), Chrome 159 CDP `12/12` (incl. `gpumesh-webgpu` & `gpumesh-webgl2`), stale-handle draw checks on macOS/iOS/Linux/Windows, `fletch_android` `GpuMeshId` test, and `fletch_web` `size=32` ABI + `GpuCanvas` tests.
- **License:** Relicense Fletch under dual `MIT OR Apache-2.0` (`LICENSE`, `LICENSE-MIT`, `LICENSE-APACHE`), replacing the legacy Bend 2 zlib notice.

### Verified Snapshot (`v0.1.0-alpha.4`)

- `NODE_OK=4`, `C_OK=6`, `blood check`: `ok: check`, `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `209/209` passed, `0` failed, `29` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `56/56` passed.
- Standalone `--prove`: `53/53` heavy kernels at `0 checked`.
- macOS `--asan`: `8/8` suites clean (`fletch_mac` `26/26`, `fletch_ios` `7/7`, `showcase` `7/7`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`).
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `235,278 B` (incl. `fletch_web_build_gpumesh_frame`), `nebula_drift_web` `179,388 B`, `terra_bot_web` `400,419 B` — all `0` imports, `stable30=ok`, Chrome 159 CDP `12/12` green.

## [0.1.0-alpha.3] - 2026-12-25

Adds **retained GPU static meshes (`GpuMeshId`)** across all 7 rendering backends plus **dynamic growable WebGPU/WebGL2 buffers, retained `meshCache`, and browser host helpers** in `pkg/fletch_web/web/bridge.mjs`.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood `GpuMeshId` API (`pkg/fletch`, `caps: []`):**
  - Added `@derive(Copy, Eq, Show) GpuMeshId` (`id`, `gen`, `vertex_count`, `index_count`), `GpuMeshSlotMap`, and proved kernel #53 `validate_gpu_mesh_indices` (`3 proved, 0 checked`).
  - Extended `service Draw3D` and free functions with `load_mesh_gpu`, `unload_mesh_gpu`, `is_mesh_gpu_valid`, `draw_mesh_gpu`, and `draw_mesh_gpu_instanced`.
  - Implemented zero-clone `Headless.Software` parity (`0`-pixel `image.diff` vs `draw_mesh_3d`/`draw_mesh_instanced_3d`).
- **Retained static VBO+IBO across all 6 hardware backends:**
  - `fletch_mac` & `fletch_ios`: Obj-C ARC `FletchMeshSlot` (`calloc` element-by-element grow + `-dealloc` cleanup), `mesh_{create,destroy,valid}`, `submit_mesh_3d`, static buffers bound in both shadow & color passes (zero-mutex 2D ring fast path preserved).
  - `fletch_linux` & `fletch_android`: Vulkan static VBO/IBOs guarded under `#if FLETCH_HAVE_VK_RENDER` with clean `#else` stubs for Android NDK.
  - `fletch_win`: Direct3D 11 `D3D11_USAGE_IMMUTABLE` VBO/IBOs with non-Windows `#else` stubs.
  - `fletch_web` + `bridge.mjs`: `WebMeshDesc` (32B), `FrameControl.{enable_gpu_meshes, export_gpu_meshes}` (upload-once with `0`-byte subsequent frames & legacy fallback when disabled), retained `meshCache` + `syncMeshes`, dynamic growable GPU buffers with `opts.limits` overrides, and `createWebHostHelpers()` (`fetchBytes`, `storage*`, `urlParams`, `clipboard*`, `downloadBlob`).
- **Tests, Benchmark & CI:**
  - Added `GpuMeshId` parity/unit tests across `fletch`, `fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_win`, and `fletch_web` plus VM `std.Tape` Property #56 (`GpuMeshSlotMap`).
  - Added `FLETCH_BENCH_GPUMESH=1` (`256,000` static + `51,200` shadow = `307,200` tris/frame on `800×600` Apple M1 Metal `--release`: `stream=1.406 ms` vs **`retained=1.182 ms` / `845 fps` / `1.19×` faster**).
  - Added `fletch.validate_gpu_mesh_indices` to all 3 OS `--prove` lists in `.github/workflows/ci.yml` (`53/53` strict `0 checked`).
  - Bumped all 7 `pkg/*/package.blood` manifests to `0.1.0-alpha.3`.

### Verified Snapshot (`v0.1.0-alpha.3`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `208/208` passed, `0` failed, `28` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `56/56` passed.
- Standalone `--prove`: `53/53` heavy kernels at `0 checked`.
- macOS `--asan`: `8/8` suites clean (`fletch_mac` `26/26`, `fletch_ios` `7/7`, `showcase` `7/7`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`).
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `198,672 B` (`+82 B`), `nebula_drift_web` `177,578 B` (`+160 B`), `terra_bot_web` `398,320 B` (`+98 B`) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

## [0.1.0-alpha.2] - 2026-12-25

Splits demo exports out of `pkg/fletch_web` (`PKG-04`), making all 7 published `pkg/*` manifests zero-capability (`caps: []`, `test_caps: []`) with `pkg/fletch_web` requiring zero `--allow-ffi`.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **`pkg/fletch_web` library/demo split (`PKG-04`):** Moved the 7 `@export("fletch_web_*")` demo entrypoints and `ffi:` block out of `pkg/fletch_web` into `examples/fletch_web_demo/`. External pure-Blood Wasm32 consumers can now add `pkg/fletch_web` without `--allow-ffi`.
- **Clean Modern GPU canvas label:** Removed internal milestone numbering from the demo canvas overlay (`"FLETCH WEBGPU/GL2"`).
- **Wasm32 CI & site build:** Updated `.github/workflows/ci.yml` and `scripts/build-site-wasm.sh` to build `fletch_web_demo.root`.
- **Version bump:** Bumped all 7 `pkg/*/package.blood` manifests to `0.1.0-alpha.2`.

### Verified Snapshot (`v0.1.0-alpha.2`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `203/203` passed, `0` failed, `26` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `55/55` passed.
- Standalone `--prove`: `52/52` heavy kernels at `0 checked`.
- macOS `--asan`: `8/8` suites clean.
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` (`fletch_web_demo.root`) `198,590 B` (`+812 B`), `nebula_drift_web` `177,418 B` (`+0 B`), `terra_bot_web` `398,222 B` (`+0 B`) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

## [0.1.0-alpha.1] - 2026-12-25

First SemVer prerelease of **Fletch** on **Blood `0.0.22`** (milestones M0–M51).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.1 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.1 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Highlights

- **Pure-Blood Core (`pkg/fletch`, `caps: []`, `test_caps: []`, zero FFI):**
  - Immediate-mode 2D/3D drawing batchers, shapes, textures, mipmaps, render targets, and deterministic `Headless.Software` RGBA8 + ZO depth + `2×2` MSAA rasterizer.
  - Universal 400-byte PBR uniform ABI (`pkg/materials` OpenPBR 1.0, `PbrMaterialMaps`, dedicated per-map samplers, `3×3` PCF shadows, procedural skybox IBL, GPU instancing, 7 `PostFxKind` presets, WGSL→MSL/GLSL/HLSL transpiler).
  - `.obj` and binary glTF 2.0 `.glb` loaders, skeletal animation/blending/morph targets, `TwoBone`/`FABRIK`/`Aim` IK, Garland-Heckbert QEM mesh simplification & `LodGroup3D`.
  - Pure-Blood TrueType/SDF/multi-page fonts, `FontStack`, OpenType `GSUB`/`GPOS` shaping & bidi layout, immediate-mode `ui.blood`, easing/springs/splines, `ParticleEmitter2D`/`3D`, `Trail2D`/`RibbonTrail3D`, `SpriteAnimator`, `FixedStepLoop`, and `TransformGraph3D`.
  - Pure-Blood streaming audio (`WAV`, `QOA`, `FLAC`, `Ogg Vorbis I`, `MP3`), 3D spatial voices, procedural `sfx.blood`, zero-alloc master DSP (`Reverb`, `Chorus`, `SoftClip`), and binary `"FRPL"` `InputReplay` / `Headless.Replay`.
  - World & AI: chunked DDA-raycast `TerrainField`, `gen_prop_scatter`, `DecalPool3D` (terrain + `draw_oriented`), `TileMap2D`, `GridAStar`, `FlowField2D`, flocking/boids, `Bvh3D`, and zero-alloc 3D convex `NavMesh3D` + A*/SSFA funnel pathfinding.
- **Source-Engine-Inspired Embedded Collision & Unified Physics (`caps: []`):**
  - Shared `SurfacePropTable` (12 presets + `SurfaceProp.default()`), `SURF_*` flags, `CONTENTS_*`/`MASK_*`, `CGROUP_*`, and 3-tier `CollisionFilter` (`collision_common.blood`).
  - `CollisionWorld3D` (7 shapes incl. `TriMesh`/`Heightfield`/`Compound`, split BVH + SAP, exact `f64` GJK-Raycast `trace_hull`, 5-plane `move_and_slide_capsule` with `on_wall`/`on_ceiling`/`stepped_up`, `point_contents_filtered`, inside-priority `point_project`, `service Collision3D`).
  - `CollisionWorld2D` (6 shapes incl. rounded `ConvexPoly2D`, anti-ghost `Chain2D`, rotated `TileGrid2D`, conservative-advancement `trace_hull`, `bump`-style `move_and_slide`, `service Collision2D`, `PhysicsWorld2D.step_with_collision`, `sync_to_physics2d`).
  - `PhysicsWorld3D` + `gjk3d.blood` (Sphere/OBB/Capsule/ConvexHull, exact `f64` GJK+EPA, SAP, coupled `Distance`/`Spring`/`BallSocket`/`Hinge` joints, `Ragdoll3D`, XPBD `Cloth3D`).
  - Full synergy layer (`world_synergy.blood`): `PhysicsWorld3D.step_with_collision` (dynamic-only Baumgarte, body-body `SurfaceProp` combining, multi-contact front-face `TriMesh`, `owned_hull` auto-reclaim, `O(M)` mirror scratch, `world_contacts_truncated`), `sync_to_physics3d_with_dt`, `TransformGraph3D` root/child sync, `CharacterState3D.step_in_world`, surface-aware decals, world-colliding 2D/3D particles, substep-integrated `Cloth3D.step_in_world`, atomic solid `Ragdoll3D` binding + pre-validated hitscan impulses, world-translated `NavMesh3D.from_collision_terrain`, and `CollisionWorld2D.spawn_tilemap`.
- **Seven Hardware Targets (all `pkg/*` manifests `caps: []` and `test_caps: []`, zero `pkg/audio` dep):**
  - `Headless.Software`, `fletch_mac` (Metal + CoreAudio), `fletch_ios` (Metal + UIKit + AudioQueue), `fletch_linux` (Vulkan 1.0 + shaderc + Wayland/X11 + Pulse/ALSA), `fletch_android` (Vulkan 1.0/1.1 + NDK + AAudio), `fletch_win` (D3D11 + HLSL 5.0 + WASAPI + XInput), and `fletch_web` (zero-import Wasm32 WebGPU/WebGL2/Canvas2D + AudioWorklet).
- **Review #17 Remediation (M51):**
  - Resolved `WS1-01..14`, `WS2-01..16`, `TQ17-01..12`, and `PKG-01`/`PKG-03`/`PKG-05`/`PKG-06`/`PKG-08`/`PKG-09`/`PKG-10`/`PKG-11`/`PKG-12`/`PKG-13` (see [docs/ADVERSARIAL-REVIEW-M50.md](docs/ADVERSARIAL-REVIEW-M50.md)).
  - Removed uncalled `load_texture_from_file` from `pkg/fletch/textures.blood`, removed `pkg/audio` completely from `pkg/fletch_mac`, dropped `"-Werror"` from published `c_flags` (enforced strictly in CI), added `math`/`image` direct deps to `examples/hello_frame`, and upgraded M50 unit tests, Property #55, and Bench #36.

### Verified Snapshot (`M51` / `v0.1.0-alpha.1`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `203/203` passed, `0` failed, `26` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `55/55` passed.
- Standalone `--prove`: `52/52` heavy kernels at `0 checked` (strictly anchored across Linux, macOS, Windows CI).
- macOS `--asan`: `8/8` suites clean.
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `197,778 B`, `nebula_drift_web` `177,418 B`, `terra_bot_web` `398,222 B` (`+51 B` from `WS2-09` decal tangent fallback) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

### Pre-Alpha Notes

- `pkg/fletch_web` currently bundles the 7 `@export("fletch_web_*")` demo entrypoints and `ffi:` in the library package (`PKG-04`); splitting demo exports into `examples/` is planned for a follow-up prerelease.
- `pkg/fletch_ios` and `pkg/fletch_android` manifests carry desktop-host CI `Link` blocks; compile the C/Obj-C shim on the host Xcode/NDK side (see `site/src/content/docs/backends.md`).
- Blood `0.0.22` itself is pre-alpha with no backward-compatibility guarantees before `1.0`.
