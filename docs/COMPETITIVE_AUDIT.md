# Fletch Competitive Audit & M90–M95 Roadmap

**Audited Baseline:** Fletch `v0.1.0-beta.8` (`35e8199c888cb9e49df6a784a68763e195cea5f5`) · Blood `0.0.22` · `pkg/fletch` (`caps: []`, zero FFI) · `67/67` strict `--prove` kernels (`0 checked`) · `291` Linux tests · `66` VM `std.Tape` properties · `0`-import Wasm32 (`299–1,360 KB`, `0.75–3.10 ms/f` CPU)

**Competitors Benchmarked:**
- **7 Game Engines:** SDL3 (`SDL_GPU` + `SDL_Renderer`), raylib 5.5/6.0, LÖVE 12, MonoGame/FNA, Godot 4 (4.4–4.5), Bevy 0.16, and Unity 2D (URP 2D — the actual engine behind *Ori*, *Hollow Knight*, and *Cuphead*), plus Defold/Spine workflow notes.
- **6 Collision & Physics Systems:** Box2D v3.1, Chipmunk2D, Rapier 2D/3D, Jolt Physics 5.x, BepuPhysics v2, and NVIDIA PhysX 5 (+ Bullet 3, Godot Physics 2D, and Cute_C2 notes).

---

## Executive Summary

Fletch already owns a rare combination of structural advantages no single C, C++, C#, Lua, or Rust engine matches:

- **Zero-FFI Pure Core (`caps: []`) & Deterministic Golden-Frame CI:** Bit-exact `Headless.Software` SIMD rasterizer (`0.036 ms` `800×600` clear / `53.1 GB/s`, `0.051 ms` alpha fill / `6.02 Gpx/s`), `Headless.Audio`, `Headless.Platform`, binary `"FRPL"` input replays (`0.012 ms`/1k frames), and `std.Tape` property shrinking.
- **Compile-Time Bounds-Free Proofs & Cross-ABI Safety:** `67/67` heavy engine kernels statically proved at `0 checked` via `blood profile --prove` across Linux/macOS/Windows CI, plus `@derive(abi.C, abi.Metal, abi.Wgsl, abi.Hlsl)` and C `_Static_assert` verification across 6 GPU backends.
- **Single-Source WGSL Transpilation:** One WGSL shader compiles/runs on CPU (`shader_cpu.blood`), Metal (MSL 3.x), Vulkan (GLSL 450 + `shaderc`), D3D11 (HLSL 5.0 + `D3DCompile`), WebGPU (WGSL), and WebGL2 (GLSL ES 3.00) with zero external shader toolchains.
- **Zero-Import Sub-MB Wasm32 + Triple Browser Fallback:** Self-contained `299 KB` (`nebula_drift_web`, `0.75 ms/f`) to `695 KB` (`collision_arena_web`, `1.55 ms/f`) builds with `0` JS host imports, `0 B/f` steady-state GPU texture uploads, and WebGPU → WebGL2 → Canvas2D fallback.
- **Direct-to-Metal 2D Ring, Pure-Blood Codecs, Typography & Vector Stack:** `250k` sprites / `1M` verts in `9.933 ms` (`100 FPS`, `1.70×` Raylib `v6.2` OpenGL); 5 pure-Blood audio codecs (WAV/QOA/FLAC/Ogg/MP3) + 3-bus DSP/ducking/multi-stem sync (`508.5×` RT); native KTX2 BC3/BC7/ASTC across all 6 GPU backends; pure-Blood TTF/CFF/TTC + GSUB/GPOS/Bidi + analytic AA `Path2D` + `ui_studio`.

At the same time, line-by-line inspection uncovered **5 structural bottlenecks** holding Fletch back from being both the undisputed best Blood game engine (*Ori* / *Hollow Knight* / *Cuphead* caliber at `9.5/10`) and the best collision/physics engine in the market:

1. **3D Physics "Unwired M80–M82" Disconnect:** `PhysicsWorld3D` (`physics3d.blood`, 5,970 LOC) has zero `DynamicBvh3D` (flat SAP scans every body every step, costing `81.63 µs` for 512 sleeping boxes, plus `O(N)` linear scans in `raycast`/`sphere_cast`/`query_aabb`/`apply_bullet_ccd_bodies`). Meanwhile `gjk_collide_hulls_sat` (`20.41×`), `gjk_collide_box_hull_sat`, `gauss_map_edges_build_minkowski`, and `physics3d_recycle_contacts_x8` have **0 runtime callers**. Wide SIMD TGS is `1.22×–1.36×` slower than scalar SI (`1.890 ms` vs `1.388 ms` on 512 bodies) because `Softness3D` is hardcoded OFF (`physics3d.blood:2186-2187`), friction is zeroed in SIMD and run scalar, 12+ quaternion inertia transforms run per contact per iteration, warm-starting is zero, and `step_with_collision` ignores both TGS and sleep-skipping while syncing broadphase 2–3×/frame. `Ragdoll3D` settles `0/80` (6/9 unconstrained `.BallSocket` joints); `Cloth3D` is scalar, 1-way only, and can fire `2,048` full-world `point_project` calls/frame.
2. **2D Physics Is a 2-DOF Toy:** `PhysicsWorld2D` (`physics2d.blood`, 1,523 LOC) has no rotation/angular inertia, **zero `std.simd`** (0 occurrences across the entire 2D stack vs 63 in 3D), a non-accumulated Gauss-Seidel impulse-clamping bug with collapsing static friction, zero 2-point clipped manifolds/warm-starting, zero sleep islands, zero speculative contacts/CCD, only 2 shapes (`Circle`/AABB), only 2 center-to-center joints, and a fixed-bounds `SpatialGrid2D` overflow cliff. Even `CollisionWorld2D` (4,966 LOC) has 4 anti-ghost defects (`seg_t <= 1e-4` scale-dependent trigger, no convex-corner Voronoi cone clamping, single-contact winner-take-all on `Chain2D`/`TileGrid2D`, gravity-broken swept ghost skip), linear `Chain2D` segment scans, a scale-broken `0.05` `start_solid` push, an `O(N_bodies × N_slots)` mirror scan, and zero `CharacterState2D`.
3. **2D Renderer Is a Flat Single-Texture Blitter (Blocking Ori / HK / Cuphead):** `Vertex2D.color` is `u8` `[0,1]` (cannot emit HDR `>1.0` to `DualKawaseBloomChain`); `begin_shader_mode` (`core.blood:1687-1688`) fires a fullscreen triangle instead of shading batched 2D sprites (`draw_text_sdf_gpu` issues 1 draw call/glyph; white hit-flash is impossible in batch); only 4 blend modes exist (no `Screen`, `Subtract`, `Min`, `Max`); zero stencil buffer; zero `copy_render_texture_color`/`sample_screen`; zero 2D lighting/normal maps/shadow occluders/Radiance Cascades GI; `Draw3D` 2.5D cards lack `alpha_cutoff`, alpha-cutout shadows, and per-instance UV/HDR tint.
4. **Cross-Backend GPU & Audio Latency Traps:** Vulkan `vk_end_once` (`fletch_linux.c:3048-3086, 5581`, `fletch_android.c:2083, 4603`) calls **`vkWaitForFences(..., UINT64_MAX)` on every single batch, upload, shader draw, and clear** (zero frames-in-flight ring). Linux/Windows/Android lock `Shared.with_mutex` per quad (`window_linux.blood:1646`, `window_win.blood:1370`, `window_android.blood:1613`). Metal recreates 2D `MTLRenderCommandEncoder` per flush (`fletch_mac.m:4546`) and drains the entire GPU (`sync_gpu_before_tex_mutate`, `fletch_mac.m:2960`) on every dynamic texture update. Audio relies on manual `pump_audio` polling with 50–100 ms buffers, no voice stealing past `MAX_VOICES = 32`, full-RAM Ogg decoding (`audio.blood:1493`), and no device hot-plug recovery.
5. **Missing 2D Production & Feel Layer:** Single-page untrimmed `SpriteSheet`, zero 2D skeletal/FFD (`skin_mesh_2d_into`), untextured `Path2D` (no `SpriteShape2D`), no 3D LUT / Film Grain / Radial CA (`ShaderId` has 1 texture slot), no `Character2D`/`Camera2DRig`/`HitstopClock`/`InputMap`/`SfxPool`/`ReverbZone2D`/beat-quantized music, no `Scancode`/`Keycode` split or GameControllerDB/HID/IME caret rect, and no compute shaders/SSBO/MRT.

---

## 1. Head-to-Head Matrix: 7 Game Engines vs Fletch

| Capability | **Fletch (`v0.1.0-beta.8`)** | **SDL3 (`SDL_GPU`)** | **raylib 5.5 / 6.0** | **LÖVE 12** | **MonoGame / FNA** | **Godot 4 (4.4–4.5)** | **Bevy 0.16** | **Unity 2D (URP 2D)** |
|---|---|---|---|---|---|---|---|---|
| **Pure Core / GC / Proofs** | **WINS:** `caps: []`, zero GC, `67/67` `--prove` (`0 checked`), deterministic SW rasterizer + `"FRPL"` | C lib, manual safety, no software parity/prover | C lib, raylib 6.0 adds SW backend, no prover | LuaJIT GC pauses if careless | C# GC (alloc discipline required) | C++/GDScript (GDScript ~10–30× slower) | Rust zero GC, no bounds prover | C# incremental GC (needs Burst/pooling) |
| **Wasm32 Size & Imports** | **WINS:** `299–695 KB`, **`0` imports**, WebGPU→WebGL2→Canvas2D | Emscripten ~1–2+ MB w/ glue | Emscripten ~1–2+ MB | `love.js` ~10+ MB | .NET Wasm ~10–25 MB | 20–35 MB (COOP/COEP) | 3–12 MB (`wasm-bindgen`) | 15–40+ MB WebGL |
| **2D Sprite Throughput** | **Metal:** `9.93 ms` / 250k (`1.70×` Raylib `v6.2`); **Vulkan/Win:** mutex+fence-stalled | Explicit transfer buffers + SSBO instancing | Zero-mutex thread-local `rlgl` | Retained GPU `SpriteBatch` + `ArrayImage` | `SpriteBatch` texture/depth sort | `CanvasItem` node overhead | GPU-instanced `SpritePipeline` | SRP Batcher + Burst |
| **Batched 2D Custom Shaders** | **LOSES:** `begin_shader_mode` is fullscreen-only (`core.blood:1687`); `tex * color` only | `SDL_SetGPURenderState` + arbitrary pipelines | `BeginShaderMode` shades all batched draws | Custom vertex+pixel `setShader` + uniform tex | `SpriteBatch.Begin(effect:)` | `ShaderMaterial` per `CanvasItem` | `Material2d` WGSL per mesh/sprite | Shader Graph 2D + `MaterialPropertyBlock` |
| **2D Lighting / Shadows / GI** | **LOSES:** 3D only (`LightRig` + `ExtraLights3D`) | DIY on `SDL_GPU` | DIY | DIY (custom shaders/canvases) | DIY | `PointLight2D`, `LightOccluder2D`, 2D SDF | Ecosystem (`bevy_light_2d`) | URP 2D `Light2D` + `ShadowCaster2D` + normal maps |
| **Blend Modes & Stencil** | **LOSES:** 4 blends (`Alpha`/`Add`/`Mul`/`Premul`), **0 stencil**, **0 color-grab** | Full blend/stencil/MRT | 8 blends + custom sep factors + stencil | Full blends + `stencil` + `setCanvas` MRT | Full `BlendState` + `DepthStencilState` + MRT | Mix/Add/Sub/Mul + Godot 4.5 stencil + `hint_screen_texture` | Full `wgpu` `BlendState` + stencil + render graph | Full blend + stencil + `_CameraOpaqueTexture` |
| **Compute Shaders / SSBO / MRT** | **LOSES:** None today | **Native** (`SDL_GPUComputePipeline`, SSBO, indirect) | None | **Native in LÖVE 12** (compute + storage/texel bufs + MRT) | Limited (FNA3D/MonoGame compute varies) | **Native** (`RenderingDevice` compute + SSBO) | **Native** (`wgpu` compute + storage buffers) | **Native** compute + RTHandle MRT |
| **Audio Latency & Streaming** | **MIXED:** 5 pure codecs + 3-bus DSP (`508.5×` RT) **WINS**; manual `pump_audio`, 50–100 ms bufs, no voice stealing, full-RAM Ogg **LOSES** | Auto pull callbacks (~5–10 ms), hot-plug, `SDL_AudioStream`, capture | Auto bg thread, `AudioStream` callback, `AttachAudioMixedProcessor` | OpenAL EFX + disk `Decoder` + `QueueableSource` | FAudio submix graphs, low-latency pull, `DynamicSoundEffectInstance` | Full bus/send graph, async streams, low latency | Ecosystem (`bevy_kira_audio` / `cpal`) | FMOD-style Mixer groups, snapshots, async streams |
| **Input, Gamepad, Pen & IME** | **MIXED:** 82 keys, 4 pads, rumble, 10-pt touch, gestures; **LOSES** on XInput-only Win, joydev Linux, no Scancode/Keycode split, no pen, no IME caret rect (`fletch_mac.m:1676`) | **Gold standard:** `GameControllerDB`, HID/evdev, gyro, touchpad, raw mouse, pen, IME rect | Good desktop/gamepad ergonomics | SDL3-backed in LÖVE 12 | Good desktop/XInput/SDL2-3 via FNA | Full input map, rebinding, IME, joypad DB | Action plugins (`leafwing-input-manager`) | New Input System, rebinding, full HID |
| **Windowing & Multi-Window** | Single-window (`g_win_main_hwnd`), no monitor enum, no present-mode toggle | **Gold standard:** multi-window, display enum, HDR/10-bit/scRGB, `MAILBOX`/`IMMEDIATE` | `SetConfigFlags`, monitor enum, icons, borderless | SDL3-backed windows/display | `GraphicsDeviceManager`, adapter/mode enum | Multi-window, display server, editor | Multi-window `Window` entities | Multi-display, HDR swapchain |
| **Typography, Vector & UI** | **WINS (zero C deps):** Pure TTF/CFF/TTC + GSUB/GPOS/Bidi + analytic AA `Path2D` + `ui_studio` | None built-in (`SDL_ttf`/external) | Basic font/bitmap/shapes (external ImGui) | `love.graphics.print` + basic shapes | SpriteFont only | Full HarfBuzz/FreeType + Control UI | `cosmic-text` + `bevy_ui` | TextMeshPro + UI Toolkit |
| **Texture Compression (KTX2)** | **WINS:** Pure-Blood BC3/BC7/ASTC upload on all 6 GPU backends (missing Basis UASTC + arrays) | Raw format passthrough | Basic DDS/PKM/KTX/ASTC | Basic compressed formats | BC1–BC7/ASTC via runtime | BPTC/ASTC/Basis Universal | KTX2 + Basis/Zstd | SpriteAtlas v2 + Crunch/BC7/ASTC + Addressables |

*(Defold + Spine note: Defold delivers ~1.5–3 MB Wasm32, programmable `.render_script` FBO passes, trimmed `.atlas` + Basis UASTC, and first-class native Spine 2D skeletal/FFD support — the closest lightweight benchmark for Cuphead/2D-action production workflows.)*

---

## 2. AAA 2D/2.5D Readiness Matrices (*Ori*, *Hollow Knight*, *Cuphead*)

**Current Readiness Verdict (`v0.1.0-beta.8`):** **Ori ~4.5 / 10** · **Hollow Knight / Silksong ~5.0 / 10** · **Cuphead ~4.5 / 10** · **Target after M92–M94: `9.5 / 10` across all three.**

### A. *Ori and the Will of the Wisps* Readiness
| Pillar | Status | Exact Evidence | Gap to `9.5/10` |
|---|---|---|---|
| HDR `RGBA16F` + Bloom + AgX | **PARTIAL** | `load_render_texture_hdr` (`core.blood:1620`), `DualKawaseBloomChain` (`postfx.blood:240-332`), `PostFxPass.agx` (`postfx.blood:474-510`) | `Vertex2D.color` is `u8` `[0,1]` (`batch.blood:5-10`); 2D sprites/particles/trails cannot emit HDR `> 1.0` |
| 2.5D Mixed 3D + Parallax Sprites | **PARTIAL** | `Camera3D` Ortho/Persp (`render3d.blood:22-60`), `Draw3D` PBR (`render3d.blood:250-303`) | `Draw` disables depth (`fletch_mac.m:2070`); WebGPU hard-splits `[bg2D]→[3D]→[ov2D]` (`bridge.mjs:5595-5675`); `Draw3D` lacks `alpha_cutoff`, cutout shadow FS (`fletch_mac.m:692, 2028`), per-instance UV/HDR (`render3d.blood:709`), translucent sorter |
| Dynamic Local Lighting & GI | **MISSING (2D)** | 3D 16-light cap + 2-cascade CSM only (`render3d.blood:158-224, 968-1038`) | Zero `Light2D`, sprite normal maps, 2D shadow occluders, or **2D Radiance Cascades GI (JFA SDF)**; zero point/spot shadows in 3D |
| Volumetric Mist / Depth Fog | **PARTIAL (3D)** | `Fog3D.height_mist` (`render3d.blood:906-925`), `PostFxPass.volumetric_mist` (`postfx.blood:614`) | 2D writes zero depth; sun UV hardcoded to `vec2f(0.5, 0.18)` |
| Interactive Wind Foliage / Grass | **PARTIAL (3D)** | `SHADER_3D_FOLIAGE_WIND_WGSL` (`shader3d.blood:148-177`), `Cloth3D` (`cloth.blood`) | No 2D vertex sway, no player-position `WindBendField2D` impulse ring buffer |
| Spline Terrain (`SpriteShape`) | **MISSING** | Untextured `Path2D` (`path2d.blood:1659-1673`) + `Chain2D` (`collision2d.blood:295-338`) | No tiled fill UVs, no angle-based edge-cap strips, no `SpriteShape2D ↔ Chain2D` sync |
| Water / Shockwave Refraction | **MISSING** | `copy_render_texture_depth` only (`core.blood:1621`); fullscreen `water_ripple` (`postfx.blood:444`) | No `copy_render_texture_color` / `sample_screen` backbuffer grab (`fletch_mac.m:3942` substitutes `whiteTex`) |
| 2D Skeletal / Mesh FFD | **MISSING (2D)** | 3D glTF only (`anim.blood`); `solve_two_bone_ik_2d` (`ik.blood:72`) | No `Skeleton2D` / `skin_mesh_2d_into` weighted mesh deformation |
| 3D LUT Color Grading | **MISSING** | `VignetteGrade` (`postfx.blood:71-90`), flat horizontal `ChromaticAberration` (`postfx.blood:424`) | No biome-blended `ColorLut3D`, no radial CA |
| Interactive Multi-Stem Audio | **PARTIAL** | `play_music_sync`, `crossfade_music`, 3 buses + Freeverb/LPF/Ducking (`audio.blood:1584-1878`) | Fixed 3 buses, no spatial `ReverbZone2D`, no beat-quantized transitions, no voice stealing |
| Platformer Feel & Camera | **MISSING (2D)** | `CharacterState3D` (`character3d.blood:430`), `SpringVec2` (`tween.blood:463`) | No `Character2D` (coyote, buffer, apex, corner correction, wall-jump), no `Camera2DRig`, no `HitstopClock`, no `InputMap` |

### B. *Hollow Knight* / *Silksong* Readiness
| Pillar | Status | Exact Evidence | Gap to `9.5/10` |
|---|---|---|---|
| Precision 2D Hitboxes & Geometry | **PRESENT** | `CollisionWorld2D` 6 shapes, `Chain2D`, `TileGrid2D`, `one_way_box`, `Begin`/`End` sensors (`collision2d.blood`) | Needs `Character2D` wrapper + Voronoi ghost-edge/multi-contact upgrades (M91) |
| Per-Sprite Shaders (Hit-Flash/Dissolve) | **MISSING** | `begin_shader_mode` is fullscreen (`core.blood:1687`); `tex * color` cannot brighten RGB to white | **Fatal blocker** — needs batched `SpriteMaterial2D` with `flash_color`/`hdr_mul`/4 tex slots |
| Lanterns, Darkness Mask & Shadows | **MISSING** | 3D lights only | Needs `LightWorld2D` + **2D Radiance Cascades GI (JFA SDF)** + normal-mapped foreground sprites |
| Blend Modes & Stencil Masks | **PARTIAL / MISSING** | 4 blends only (`core.blood:246-252`); `stencilLoadOp = DONT_CARE` (`fletch_linux.c:3332`) | Needs `Screen`, `Subtract` (Void spells!), `Min`/`Max`, and `Depth24Stencil8` `StencilMode` (Soul vessel/masking) |
| Particles, Ribbons & Sparks | **PARTIAL** | `ParticleEmitter2D` (`particles.blood:83-242`, `12.14 µs`/4096), `Trail2D` (`trails.blood`) | Lacks HDR color, sub-UV flipbooks (`uv` hardcoded `0..1`), velocity-stretched sparks, emission shapes, curl turbulence |
| Combat Animation & Hitbox Sync | **PARTIAL** | `SpriteAnimator` + `SpriteStateMachine` + `event_id` (`sprite_anim.blood:1-598`) | Single-page untrimmed `SpriteSheet`; no frame-attached hurtbox/hitbox/socket table or Aseprite/TP JSON |
| Hitstop, Trauma, Input Buffer | **MISSING** | `FixedStepLoop` (`scene.blood:7-79`) only | Needs `HitstopClock`, `Camera2DRig` (zones/deadzone/lookahead/trauma²), `InputMap`/`InputBuffer` |
| Audio Intensity & Cave Reverb | **PARTIAL** | `play_music_sync` + `fade_music` + Freeverb | Needs `SfxPool` (no-repeat + pitch/gain jitter), `ReverbZone2D`, voice stealing |

### C. *Cuphead* Readiness
| Pillar | Status | Exact Evidence | Gap to `9.5/10` |
|---|---|---|---|
| BC7/ASTC KTX2 VRAM Budget | **PRESENT** | Native BC3/BC7/ASTC4x4 upload on all 6 GPU backends (`ktx2.blood:110-794`) | Missing Basis UASTC transcoding, 2D Texture Arrays (`layers > 1` rejected `ktx2.blood:144`), async streaming |
| Multi-Page Trimmed 24 fps Cel Atlases | **PARTIAL** | `SpriteSheet` holds 1 `TextureId` (`sprite_anim.blood:32`); `SpriteFrame` untrimmed (`L16-21`) | Needs multi-page `Atlas2D` (trim offsets, 90° rotation, frame parry/hurtbox sockets, TP/Aseprite/Spine JSON) |
| 1930s Film Grain, Dust, Halation, 3D LUT | **MISSING** | `CrtScanline`, `VignetteGrade`, flat horizontal `ChromaticAberration` (`postfx.blood:35-237`) | Needs `ColorLut3D`, `FilmGrainVintage`, `RadialChromaticAberration`, and multi-texture `ShaderId` |
| Hit-Flash, Pink Parry Glow, Iris Wipe | **MISSING** | No batched 2D shader, no stencil buffer | Needs `SpriteMaterial2D` + `StencilMode` circular iris wipes + `Screen` blend |
| Deterministic 60 Hz Boss Patterns | **PRESENT (Superpower)** | `FixedStepLoop`, `"FRPL"` replays, `std.Tape` fuzzing, `67/67` `--prove` | Ready today — stronger than Unity for deterministic bullet/parry CI |
| Big-Band Jazz & Rapid-Fire SFX | **PARTIAL** | `crossfade_music` + crossfaded loop points (`audio.blood:1460-1950`) | Needs beat/bar-quantized transition scheduling + `SfxPool` + voice stealing |
| Rebinding & 8-Way Lock Aim | **MISSING** | Raw `InputState` polling (`core.blood:525-1060`) | Needs `InputMap` + `InputBuffer` + 8-way aim quantization |

> **Signature Differentiator — 2D Radiance Cascades Global Illumination:** Pairing JFA screen-space SDF generation + ping-pong Radiance Cascades passes over `LightWorld2D` emittive/occluder targets across all 6 GPU backends (including zero-import WebGPU/WebGL2) delivers true multi-bounce soft shadows, color bleeding, and painterly cave/forest lighting that neither Godot 4, Bevy 0.16, SDL3, raylib, nor LÖVE 12 ships built-in.

---

## 3. Head-to-Head Matrix: 2D Collision & Physics

**Audited Codebase:** `collision2d.blood` (4,966 LOC), `physics2d.blood` (1,523 LOC), `spatial.blood` (722 LOC), `tilemap.blood` (596 LOC), `collision_common.blood` (425 LOC), `world_synergy.blood` (~120 2D LOC).  
**Measured Baseline (Apple M1 `--release`, `docs/BENCHMARKS.md:45-71`):** `TileMap2D.move_and_slide` `17.7 ns`/move; `PhysicsWorld2D.step` (128×200 brute) `37.7 µs`/step; `step_broadphase` (512×100 CSR grid, sparse ~35 contacts) `29.0 µs`/step (`9.26×` vs brute); `CollisionWorld2D` 2k rays `1.201 ms` (`28.02×` vs brute), 500 `trace_hull` `0.615 ms` (`1.23 µs`/cast), 500 `move_and_slide` `0.711 ms` (`1.42 µs`/step). **`14` proved kernels at `0 checked`.**

| Dimension | **Fletch 2D (`v0.1.0-beta.8`)** | **Box2D v3.1** | **Chipmunk2D** | **Rapier 2D** | **Godot Physics 2D** |
|---|---|---|---|---|---|
| **Rigid Body DOFs** | **2-DOF translation only** (`physics2d.blood:89-105`, no `angle`/`inertia`/`torque`) | Full 3-DOF (`b2Rot` cached `c,s`) | Full 3-DOF | Full 3-DOF | Full 3-DOF |
| **Broadphase** | `SpatialGrid2D` fixed-bounds CSR full rebuild + overflow cliff (`physics2d.blood:867-959`); Static BVH (midpoint, full rebuild) + Dyn SAP (`collision2d.blood:1498-1609`) | 3-tree `b2DynamicTree` (static/kin/dyn), fat AABBs, SAH rotations | `cpBBTree` incremental w/ vel margin | 4-wide SIMD `Qbvh` incremental refit | `BVH_Manager` fat AABBs |
| **Shapes** | `Physics2D`: **Circle, AABB only** (`physics2d.blood:17-20`); `Collision2D`: 6 shapes (no `Compound`, linear `Chain2D` scan) | Circle, Capsule, Segment, `b2ChainSegment` (per-seg proxy), Polygon, multi-shape | Circle, Segment, Poly, multi-shape | Full primitives + Compound + Heightfield + TriMesh | Full primitives + Concave + Multi-shape |
| **Anti-Ghost Seams** | **Partial (4 defects):** `seg_t <= 1e-4` scale-dependent (`collision2d.blood:1930`), no convex-corner cone clamp, 1-contact winner-take-all (`L2016, L2155`), gravity breaks sweep skip (`L3475`) | **Gold standard:** Voronoi `b2ChainSegment` + per-segment `b2SurfaceMaterial` | Beveled segment neighbors | Enhanced triangle/polyline normals | One-way / edge smoothing |
| **Narrowphase & Manifolds** | **1-point only**, no clipping, no feature IDs, no public `shape_distance` (`collision2d.blood:1786-1893`) | 2-point Sutherland-Hodgman + feature IDs + `b2ShapeDistance` | Multi-point ARB cache | 2-point persistent manifolds | Multi-point manifolds |
| **Solver & SIMD** | **0 `std.simd`**; broken non-accumulated GS + collapsing static friction (`physics2d.blood:737-775`, `collision2d.blood:4580-4611`) | **Wide SIMD (SSE2/NEON)** 12–24 graph colors + **Soft Step TGS** + warm-start | Scalar SI + persistent warm-start | 4-wide SIMD batched TGS + warm-start | Scalar SI + warm-start |
| **Sleep Islands** | **None** | Union-find `b2Island` (0 sleeping cost) | Contact-graph sleeping | Island sleeping | Per-body sleep |
| **Speculative / CCD** | **None** in `PhysicsWorld2D` (despite `ca_sweep_convex_pair_2d` existing!) | Speculative contacts + continuous TOI | None native | Speculative + TOI CCD | Shape cast CCD |
| **Joints** | **2 only** (`Distance`, `Spring`, center-to-center, solved before contacts, no `collide_connected=false`) | Revolute, Prismatic, Weld, Wheel, Motor, Distance/Rope, Filter | Full suite + gear/ratchet/rotary | Revolute, Prismatic, Fixed, Rope, Spring | Pin, Groove, DampedSpring |
| **Character Mover** | `bump.lua` slide w/ broken `0.05` `start_solid` push (`collision2d.blood:3923`), hardcoded 45° slope, no slope-snap/moving-platform/corner-correction/`CharacterState2D` | `b2CollideMover` + `b2SolvePlanes` iterative geometric mover | DIY | `KinematicCharacterController` | `CharacterBody2D` (snap, slopes, platforms) |
| **Sensor & Contact Events** | `Begin`/`End` sensors (`collision2d.blood:4086`); **0 Contact events** despite `ContactEventKind` enum (`collision_common.blood:420`) | Sensor + Contact Begin/End/Hit w/ `approachSpeed` | Full collision callbacks | Collision + ContactForce events | Area + Body contact signals |
| **Unification Overhead** | `step_with_collision` runs `O(N_bodies × N_slots)` mirror scan (`collision2d.blood:4530-4536`) | Unified world | Unified space | Unified world | Unified server |

*(Cute_C2 note: Cute_C2 is a single-header C collision query lib — Fletch's `CollisionWorld2D` already beats Cute_C2 decisively via `f64` sweeps, BVH, 3-tier filtering, `SurfacePropTable`, sensors, and `0 checked` proofs.)*

---

## 4. Head-to-Head Matrix: 3D Collision & Physics

**Audited Codebase:** `collision3d.blood` (6,101 LOC), `physics3d.blood` (5,970 LOC), `gjk3d.blood` (2,741 LOC), `world_synergy.blood` (2,395 LOC), `terrain.blood` (1,270 LOC), `cloth.blood` (1,135 LOC), `character3d.blood` (1,049 LOC), `ragdoll.blood` (756 LOC), `bvh.blood` (596 LOC), `collision_common.blood` (425 LOC) — **22,438 LOC total**.  
**Measured Baseline (`docs/BENCHMARKS.md`):** `Bvh3D.raycast` 2k rays `3.373 ms` (`22.50×`); `CollisionWorld3D` 2k rays `1.971 ms` (`11.10×`), `hull500` `3.043 ms` (`58.1×`), mover `7.60 µs`; `wide_support_x8` `1.283 ms` (`5.82×`); `gjk_collide_hulls_sat` `2.211 ms` (`20.41×`, **unwired!**); `dyn_bvh` 512×10k `0.980 ms` (`1.79×`); mixed pile 8-iter: **Scalar SI `0.818 / 1.179 / 1.388 ms` vs Wide TGS `0.999 / 1.399 / 1.890 ms` (`1.22×–1.36×` slower!)**; 512 sleeping boxes **`81.63 µs/step`** (`0` contacts!); `Ragdoll3D` `8×10` `0.508–0.696 ms` (**`0/80` settled**); `Cloth3D` `16×16` **`0.479 ms/frame`**.

| Dimension | **Fletch 3D (`v0.1.0-beta.8`)** | **Jolt Physics 5.x** | **Rapier 3D** | **BepuPhysics v2** | **NVIDIA PhysX 5** |
|---|---|---|---|---|---|
| **Broadphase** | **Disconnected:** `PhysicsWorld3D` uses flat **SAP** (`physics3d.blood:5302`, sleeping costs `81.63 µs`!), `O(N)` queries/CCD; `CollisionWorld3D` has 2-wide scalar `DynamicBvh3D` (`36 B/node`) bypassed by 5 queries (`collision3d.blood:3202, 3798, 4684, 4940, 5330`); `Bvh3D` recomputes `1/dir` inside loop (`bvh.blood:204`) | 4-wide SIMD `QuadTree`, `BroadPhaseLayer` static/moving split, active body list (0 sleeping cost), lock-free double-buffered rebuild | 4-wide SIMD `Qbvh`, incremental refit, active body list | 2-wide SIMD-batched static/sleeping + active trees, incremental SAH rotations | MBP/ABP grid + incremental SAP + persistent pair cache |
| **Ghost-Edge Elimination** | `TriMesh` + `Heightfield` Voronoi working in `Collision3D` (`100%` velocity retention), **`~72+ B/tri` RAM bloat** (`collision3d.blood:750`); **unwired** in `step_on_terrain`/HF vertical corner probes (`physics3d.blood:4989`, `world_synergy.blood:867`) | **1 byte/tri** active-edge bits + enhanced internal edge removal + quantized 16-bit BVH (~10–15 B/tri) | Triangle/edge contact normal correction | Mesh boundary/contact smoothing | Triangle mesh contact gen + edge welding |
| **Narrowphase & Shapes** | 4 shapes in `Physics3D` (no `Compound`/`Cylinder`/`TaperedCapsule`/`convex_radius`); **SAT + Gauss-map unwired** (`gjk3d.blood:1920-2078`); `prim_support_world` scalar (`gjk3d.blood:1139`); no hull-hull face clipping | Full shapes + `Static/MutableCompound`, `Cylinder`, `TaperedCapsule`, `convex_radius`, quantized `MeshShape`, full clipping | Full shapes + Compound + Heightfield + TriMesh + `round` margin + SIMD-batched pairs | **Type-specialized SIMD-batched** narrowphase (4–8 pairs/lane), `BigCompound`, convex margin | Full shapes + VHACD + GPU/SIMD narrowphase |
| **Manifolds & Warm-Start** | 4-point max-area clustering shipped, **0 persistent manifolds, 0 warm-start**; `physics3d_recycle_contacts_x8` has **0 callers** (cache deleted in M83) | Persistent 4-pt manifolds + warm-start + feature cache | Persistent SIMD 4-pt manifolds + warm-start | Persistent contact cache + warm-start | Persistent manifold cache + warm-start |
| **Solver & TGS Softness** | `Softness3D` **hardcoded OFF** (`physics3d.blood:2186-2187`); friction zeroed in SIMD & run scalar (`L1946-2032`); 12+ quat inertia muls/contact/iter; redundant `relax_iters=2`; `step_with_collision` ignores TGS | Full **TGS** + precomputed mass/Jacobians + SIMD + warm-start | **4-wide SIMD TGS** + warm-start | **Full AoSoA SIMD** velocity+friction solver | TGS/PGS + SIMD + GPU solver |
| **Speculative & Bullet CCD** | `spec_bias` code exists (`physics3d.blood:1715`) but **0 narrowphase emits `sep >= 0`**; linear bullet CCD works (`100/100` @ 240 m/s) but `O(bullets × N)` scan, no rotational CA | **Speculative contacts** + `LinearCast` motion quality | Speculative contacts + nonlinear TOI CCD | Speculative contacts + continuous sweep | Speculative contacts + `PxCCD` |
| **Islands & Parallelism** | Union-find sleep flags only (`physics3d.blood:3410`); **single-threaded**, no large-island splitting, `O(J)` `pair_blocked_by_joint`, global `wake_all()` on static edits | Island solver + `LargeIslandSplitter` + lock-free job system | Island solver + `rayon` parallel pipeline | Parallel task graph + island batches | Full task graph + GPU CUDA pipeline |
| **Joints & Ragdolls** | 4 joints (`Distance`, `Spring`, `BallSocket`, `Hinge`), 0 joint warm-start, `Ragdoll3D` has 6/9 unconstrained `.BallSocket` (`0/80` settled), `O(N×L)` pose sync (`ragdoll.blood:591`) | Fixed, Point, Distance, Hinge, Slider, **Cone/SwingTwist, 6-DOF, Gear/Pulley/Rack, Path**, PD servos, active ragdolls | Fixed, Spherical, Revolute, Prismatic, Generic, **Featherstone multibody**, motors, breakable | Full constraint set + servo motors + springs | D6, **Reduced-coord Articulations**, breakable, drives |
| **Character Controller** | `CharacterState3D` fast (`1.72–7.60 µs`), **missing:** moving platforms, dynamic rigid-body pushing, downhill snap in `move_and_slide_capsule` (`collision3d.blood:5617`), arbitrary up-axis, crouch resize | **`CharacterVirtual`**: compounds, moving platforms, inner rigid body, char-vs-char, arbitrary up | `KinematicCharacterController`: autostep, snap, slopes, platform/body impulse | Custom example controller | `PxController`: slopes, stairs, push callbacks |
| **Cloth & Two-Way Coupling** | Scalar `Cloth3D` (`0.479 ms` / 256p), 1-way only, **up to 2,048 full-world `point_project`/frame** (`cloth.blood:743-791`) | Soft-body XPBD parallel SIMD | Ecosystem / basic soft bodies | — | FEM soft bodies + PBD cloth/fluids |
| **Determinism & Rollback** | Single-threaded deterministic (`55,648/55,648` SAP/brute); **0 world snapshot/rollback serialization** (`replay.blood` is input-only) | Cross-platform deterministic mode + `StateRecorderImpl` | Cross-platform deterministic (`enhanced-determinism`) + `serde` snapshots | Deterministic pools + state copy | Optional determinism + serialization |

*(Bullet 3 note: classic `btDbvtBroadphase` + `btMultiBody` + `btGeneric6DofSpring2Constraint` + conservative advancement; Fletch already beats Bullet on memory safety, `caps: []` determinism, `0 checked` proofs, and Wasm32 footprint once M90 lands.)*

---

## 5. Quantified Performance & Craft Targets

| Metric | Current (`v0.1.0-beta.8`) | Target (After M90–M95) | Milestone |
|---|---:|---:|---|
| 3D Mixed Pile (512 bodies, 8 iters) | `1.890 ms` (TGS) / `1.388 ms` (SI) | **`< 0.55 ms/step`** (`>2.5×` faster than SI, AoSoA 8-wide TGS) | M90 |
| 3D Sleeping World (512 bodies, `0` contacts) | `81.63 µs/step` | **`< 2.0 µs/step`** (`>40×` via `QuadBvh3D` + active list) | M90 |
| 3D `Ragdoll3D` `8×10` Sleep Settling | `0 / 80` settled (`0.696 ms`) | **`80 / 80` settled (`< 0.25 ms` active)** | M90 |
| 3D `TriMeshNeighbors3D` Memory | `~72+ B/tri` | **`<= 12 B/tri`** (1-byte active-edge flags + quantized BVH) | M90 |
| 3D `Cloth3D` (`16×16`, 4×4 iters) | `0.479 ms/frame` (scalar, 1-way) | **`< 0.10 ms/frame`** (8-wide colored SIMD, 2-way coupled) | M90 |
| 2D Rigid-Body Solver (512 3-DOF boxes) | N/A (2-DOF only, no rotation) | **`< 0.35 ms/step`** (8-wide colored Soft Step TGS + warm-start + `0 checked`) | M91 |
| 2D Sleeping World (1,024 bodies) | N/A (no sleep) | **`< 2.0 µs/step`** (union-find `Island2D` skip) | M91 |
| Linux/Android Vulkan 2D Batch Overhead | Per-batch `vkWaitForFences` stall | **3-frame-in-flight ring, `0` mid-frame waits** (`5–20×` FPS lift) | M92 |
| Native Desktop Audio Latency | `50–100 ms` manual `pump_audio` | **`5–12 ms` auto pull-thread + hot-plug + voice stealing** | M92 |
| GPU SDF Text Draw Calls (100 glyphs) | `100` separate draw calls | **`1` batched draw call** (`begin_shader_mode` on 2D batch) | M93 |
| Ori / Hollow Knight / Cuphead Readiness | `4.5 / 5.0 / 4.5` out of `10` | **`9.5 / 9.5 / 9.5` out of `10`** | M93–M94 |
| Wasm32 Core & Flagship 2D/2.5D Demo | `299–1,360 KB`, `0` imports, `0.75–3.10 ms/f` | **`< 450 KB` demo, `0` imports, `< 1.0 ms/f` @ `1280×720`** | M94 |

---

## 6. Prioritized Execution Roadmap (`M90` → `M95`)

### **M90 — 3D Collision & Physics King** *(Release `v0.1.0-beta.9`)*
Beat Jolt, Rapier 3D, BepuPhysics v2, and PhysX 5 on single-thread pure-Blood throughput, memory safety, and `0 checked` determinism:
1. **True AoSoA 8-Wide SIMD TGS Softness + Warm-Start + Contact Recycling:** Velocity-first Box2D-v3/Jolt pipeline (`integrate_vel -> warm_start -> solve_vel(Softness3D.new) -> integrate_pos -> relax_vel(bias=0)`), precomputed per-body `I^-1_w` (6 floats), packed `PrepContactBlock8` per color with full 3D normal + sequential post-normal tangent updates in `std.simd.f32x8` (`--prove` `0 checked`), open-addressed `ContactManifoldCache` for warm-starting, wired `physics3d_recycle_contacts_x8`, unified `step_with_collision` (removing double/triple `sync_broadphase`).
2. **4-Wide SIMD Dual-Tree `QuadBvh3D` Replacing SAP Everywhere:** Binned-SAH 4-wide `f32x4` `QuadBvhNode3D` (`--prove` `0 checked`), split Static/Sleeping + Awake Dynamic trees + dense active-body list, replacing `physics3d_sap_pairs` in `PhysicsWorld3D.{step, step_on_terrain, step_with_collision}`, powering `PhysicsWorld3D.{raycast, sphere_cast, query_aabb}`, `apply_bullet_ccd_bodies`, and all 5 bypassed `CollisionWorld3D` queries (near-to-far child order), local AABB wake replacing `wake_all()`, precomputed `inv_dir` in `Bvh3D.raycast`.
3. **Wired Half-Edge Polyhedral SAT + Face Clipping + Speculative Contacts + Heightfield Triangles:** Wire `gjk_collide_hulls_sat`, `gjk_collide_box_hull_sat`, and `wide_support_x8`; merge coplanar faces into convex polygons with half-edge adjacency + `convex_radius` bevel + Sutherland-Hodgman hull-hull clipping; emit speculative contacts (`0 <= sep <= vel * dt + margin`); route `step_on_terrain` / HF boxes & hulls through triangle narrowphase + `filter_heightfield_contact_ghost`.
4. **Island-Partitioned & `std.tasks` Parallel Execution:** Compact awake islands into contiguous slices, optional `step_parallel(...) needs { std.tasks.Tasks }` (inline fallback on Wasm32, `caps: []` preserved on core `step`), large-island color chunk splitting, `O(1)` per-body joint-partner exclusion replacing `O(J)` `pair_blocked_by_joint`.
5. **Full Articulated Joint Suite + `Ragdoll3D` `80/80` Settling:** Add `SwingTwist`/`ConeTwist`, `Fixed`, `Slider`/`Prismatic`, `Generic6Dof` (D6), position-target PD servo motors, breakable force/torque thresholds + events, `Body3D` per-axis DOF locks, joint warm-starting with `Softness3D` compliance, and upgrade `Ragdoll3D.spawn_humanoid_preset` + `O(N)` `sync_to_pose_into`.
6. **Dynamic `CompoundShape3D` + Shapes + Compact 1-Byte Active-Edge `TriMesh` + Queries:** Add `.Compound` (sub-BVH >4 parts + PAT inertia), `.Cylinder`, `.TaperedCapsule` to `Shape3D` & `ColliderShape3D`; pack `TriMeshNeighbors3D` to 1 byte/tri active-edge flags; add `trace_hull_all_into`, `collide_shape_all_into`, and `distance_shape`.
7. **`CharacterVirtual`-Grade `CharacterState3D`:** Moving-platform velocity/omega/yaw inheritance, mass-clamped dynamic rigid-body pushing (`step_in_physics_world`), downhill floor-snap in `move_and_slide_capsule`, arbitrary `up_axis`, crouch `try_resize_capsule`.
8. **Deterministic `PhysicsSnapshot3D` + 8-Wide SIMD Colored Two-Way `Cloth3D`:** `capture_into`/`restore`/`to_bytes`/`from_bytes` + state checksum; checkerboard/greedy colored `std.simd.f32x8` XPBD cloth (`--prove` `0 checked`), cached local colliders (killing `2,048` `point_project` calls/frame), body-attached pins, two-way impulse feedback, dihedral bending.

### **M91 — 2D Collision & Physics King** *(Release `v0.1.0-beta.10`)*
Turn Fletch 2D into a faster, safer, deterministic Box2D v3.1 + Rapier 2D successor:
1. Full 3-DOF `Body2D` (`angle`, cached `(rot_c, rot_s)`, `ang_vel`, `inv_inertia`, `torque`, `fixed_rotation`) + all 6 shapes + `Compound2D` + unified 3-tier `CollisionFilter` + `O(N)` `body_mirror_scratch`.
2. 2-point Sutherland-Hodgman clipped manifolds + feature IDs + warm-starting + 12-color **8-wide `std.simd.f32x8` Box2D-v3 Soft Step TGS** (`--prove` `0 checked`) + 8-wide contact recycling (replacing broken non-accumulated GS).
3. 3-tree `DynamicBvh2D` (static/kinematic/dynamic) with fat AABBs, displacement margin, SAH rotations, moved-proxy dirty list, `f32x4`/`f32x8` SIMD traversal, and per-segment `Chain2D` proxies (replacing `SpatialGrid2D` overflow cliff & `O(N)` dynamic SAP).
4. Exact Voronoi ghost-vertex elimination + convex-corner cone clamping + multi-contact (`<= 4`) emission + `TileGrid2D.bake_chains()` collinear edge merging.
5. Union-find `Island2D` sleeping with zero-cost broadphase/narrowphase/solver skip.
6. Speculative contacts + bilateral bullet CCD / TOI (reusing `ca_sweep_convex_pair_2d`).
7. Full 2D joint suite inside TGS loop (Revolute, Prismatic, Weld, Wheel, Motor/Mouse, Rope/Inequality Distance, Filter, breakable thresholds, `collide_connected=false`, reaction impulses).
8. Box2D v3 `collide_mover_2d`/`solve_planes_2d` + first-class `CharacterState2D` (slopes, downhill snap, stop-on-slope, moving platforms, ceiling corner-correction, crouch sweep, one-way drop-through, coyote/buffer) + `ContactEventKind.{Begin, End, Hit}` + public `shape_distance_2d` & `trace_hull_all_into`.

### **M92 — Feather-Light GPU & Low-Latency Audio Overhaul**
1. Vulkan 3-frame-in-flight command buffers + linear staging arena (eliminating every mid-frame `vkWaitForFences` stall in `fletch_linux.c` & `fletch_android.c`).
2. Zero-mutex 2D staging rings on Linux/Windows/Android (matching Metal's fast path).
3. Metal 2D `activeEnc` coalescing + async staging blit texture updates (killing `sync_gpu_before_tex_mutate` stalls).
4. GPU-instanced `SpriteBatch2D` (36–40 B/sprite vertex-expanded quad, deferred sort, retained mode) + `TextureArrayId`.
5. Automatic OS pull-thread audio (`AudioUnit`, event-driven `WASAPI`/`IAudioClient3`, PipeWire/Pulse async/ALSA mmap, `AAudio` callback) via lock-free SPSC command ring + device hot-plug recovery + priority voice stealing + true streaming Ogg Vorbis + procedural `AudioStream`.

### **M93 — *Ori* / *Hollow Knight* / *Cuphead* 2D/2.5D Renderer & 2D Radiance Cascades GI**
1. Batched per-sprite 2D WGSL shaders (`SpriteMaterial2D`, HDR `hdr_mul`, `flash_color`/`flash_amount`, 4-slot `set_shader_texture_slot`) fixing `draw_text_sdf_gpu` to **1 draw call**.
2. Extended `BlendMode` (`Screen`, `Subtract`, `Min`, `Max`, custom `BlendSpec`), `Depth24Stencil8` `StencilMode`, and `copy_render_texture_color` / `sample_screen`.
3. `LightWorld2D` (point/spot/dir/cookie lights, `Chain2D`/`TileGrid2D` occluders, sprite normal maps) + **2D Radiance Cascades GI (JFA SDF + ping-pong passes)** across all 6 GPU backends (incl. WebGPU/WebGL2).
4. True 2.5D parity in `Draw3D`: `alpha_cutoff`, alpha-cutout shadow casters, `InstanceSprite3D` (per-instance UV/frame/HDR tint), `SortQueue25D`, interleaved WebGPU pass sequence markers.
5. `SpriteShape2D` organic spline terrain (tiled fill UVs + angle-classified edge caps + auto-synced `Chain2D`).
6. Cinema PostFX v2: `ColorLut3D` (biome blending), `FilmGrainVintage` (grain/dust/flicker/halation), `RadialChromaticAberration`, parameterized `VolumetricMist` sun UV.

### **M94 — Production 2D Animation, Game Feel, Input & Flagship 2D/2.5D Wasm32 Demo**
1. Multi-page trimmed/rotated `Atlas2D` + TexturePacker/Aseprite/Spine JSON parsers + frame-synced hitbox/hurtbox/parry sockets + `--prove` `skin_mesh_2d_into` 2D skeletal/FFD deformation + Basis UASTC KTX2.
2. Upgraded `ParticleEmitter2D` (HDR color, sub-UV flipbooks, velocity-stretched sparks, emission shapes, curl turbulence) + `WindBendField2D` interactive grass/vines.
3. `Camera2DRig` (deadzone, lookahead, room zones, parallax projection, trauma² shake) + `HitstopClock` + `InputMap`/`InputBuffer` (8-way lock-aim) + `SfxPool` + `ReverbZone2D` + beat-quantized music transitions.
4. SDL3-grade input polish: `Scancode`/`Keycode` split, full keyboard, Win32 `WM_INPUT`/`WM_MOUSEHWHEEL`/`WM_POINTER`, pen pressure/tilt, embedded GameControllerDB + HID/evdev + gyro, `set_ime_cursor_rect` across all OSes + Web DOM composition events.
5. New `1280×720` zero-import Wasm32 2D/2.5D flagship demo combining Radiance Cascades GI, hit-flash combat, `SpriteShape2D`, `CharacterState2D`, trimmed atlas animation, and cinema PostFX at `< 1.0 ms/f`.

### **M95 — Compute Shaders (`@compute` WGSL), `GpuBufferId` (SSBO/Indirect), MRT, Multi-Window & `AssetWatch` Hot-Reload**
1. `@compute @workgroup_size(...)` single-source WGSL → MSL/GLSL 450/HLSL 5.0/WebGPU + deterministic CPU workgroup loop.
2. `GpuBufferId` (`Storage`, `Vertex`, `Index`, `Indirect`) + `dispatch_compute` + `draw_indirect` + 4-target MRT `load_render_texture_mrt`.
3. `WindowConfig`, `MonitorInfo`, `PresentMode` (`VSync`/`Mailbox`/`Immediate`), HDR swapchain output, multi-window `WindowId`.
4. Pure `service AssetWatch` (with `Headless.AssetWatch` + thin OS watchers) + handle-preserving `reload_shader_wgsl`/`reload_texture`.
