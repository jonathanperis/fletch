# Changelog

All notable changes to **Fletch** are documented in this file. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and releases use Semantic Versioning.

## [0.1.0-beta.21] - 2026-12-31

### Fixed
- **WebGPU & WebGL2 retained skin/tangent preservation (`fletch_web`):** Preserved `entry.sbuf` and `entry.tbuf` in `bridge.mjs` and `webgl2.mjs` across same-`vertCount` in-place `syncMeshes` updates and index-only buffer reallocations (matching Metal, Vulkan, D3D11, and `GpuMeshSlotMap.update`), while still destroying both buffers immediately on `vertCount` or generation changes so GPU-skinned meshes using MSB `0x80000000` reuse bits do not revert to bind pose.
- **In-place tangent overwrites (`fletch_web`):** Removed the redundant `entry.tGen === cleanGen && entry.tVertCount === vc` early-out in `syncTangents3D` across `bridge.mjs` and `webgl2.mjs` so explicit `reuse=0` uploads update existing tangent buffers in-place while steady-state frames continue skipping uploads via `0x80000000`.
- **Regression coverage (`fletch_web`):** Added mock WebGPU and WebGL2 tests in `verify.mjs` covering same-`vertCount` preservation, `reuse=0` tangent overwrite, index-only growth, `vertCount` change, and generation eviction, plus an end-to-end in-place `syncMeshes` + `reuse=1` check in `verify_browser.mjs` (`runSkinCase`, asserting `inPlaceDiff === 0`).

## [0.1.0-beta.20] - 2026-12-31

### Added
- **Cross-platform CPU benchmark harness (`examples/bench_cpu`):** Extracted headless CPU benchmarks out of `examples/showcase` into a standalone package with warmup, median/p95 reporting, Ogg Vorbis/MP3 streaming decode, 32-voice SFX+DSP chains, and decaying silence-tail denormal checks.
- **Modular Web host split (`host.mjs`) & WebGL2 UBOs (`fletch_web`):** Split DOM input, AudioWorklet streaming, and host utilities from `bridge.mjs` into `pkg/fletch_web/web/host.mjs` (keeping `bridge.mjs` under `130 KB` raw), added WebGL2 `std140` UBOs with link-time sampler bindings and GL state caching, and added persistent session exports and `GpuPassCanvas2D`.
- **Dirty-gated GPU skinning export (`fletch_web`):** Added `0x80000000` MSB reuse signaling to skin-export buffers so static skinned meshes avoid redundant per-frame uploads.
- **Expanded loop-proof coverage:** Grew `ci/prove_kernels.txt` to `105` verified zero-checked kernels (`sort_contacts_canonical_2d`, `pw2d_sort_pair_keys`, `pw2d_sort_contact_pairs`, `physics3d_solve_prep_joints_soa`, `finish_joints_soa_3d`, `cloth_xpbd_solve_scalar_range`, `apply_sphere_rolling_resistance`, `fb_blend_span_additive_simd`, `fb_blend_span_multiply_simd`, `fb_blend_span_premul_simd`, `audio_process_reverb_stereo`, `audio_mix_sfx_unity_simd`, `qoa_decode_frame_stereo`).

### Changed
- **2D & 3D physics performance (`fletch_physics2d`, `fletch_physics3d`):** Switched 3D contact solving to a 24-color manifold solver, Gottschalk `f32` SAT, `QuadBvh3D` in-place refit, inline raycasts, swept-AABB CCD with rotational drift padding, `PrepJoint3D` L1 SoA joint solving, and slim island commits.
- **Rendering, UI, loaders & audio performance (`fletch_2d`, `fletch_3d`, `fletch_core`, `fletch_ui`, `fletch_audio`):** Added AgX and sRGB LUT tonemapping, portable SIMD framebuffer clear/blend spans (`alpha`, `additive`, `multiply`, `premul`), hoisted PostFX passes, zero-alloc SDF/Path2D/UI paths, SAH BVH construction, NavMesh spatial grids, OBJ vertex deduplication, GLB fast paths, faster MP3/Ogg/QOA decoders, SIMD reverb and unity-pitch SFX mixing, and zero-clone host seek.
- **Synchronized documentation & CI invariants:** Updated repository and site metrics (`16` packages, `129,030` pure lib LOC, `3,797/3,797` documented symbols, `637` tests, `70` properties, `105` proved kernels) and added an automated docs-vs-`ci/prove_kernels.txt` proof-count check to `scripts/check_ci_invariants.sh`.

### Fixed
- **Native backends & shared shims (`c_shared/`, `fletch_vk`, `fletch_mac`, `fletch_ios`, `fletch_win`):**
  - Boxed native render contexts (`MetalContext`, `VkContext`, `WinContext`) in single-element `Shared<Mutex<Vec<Context>>>` across all 5 OS backends, heap-allocated `skin_scratch`, hoisted `handle` on hot 2D pushes, and removed per-call `provide` wrappers from hot push paths so `Shared.with_mutex` moves only a `24 B` `Vec` header instead of multi-kilobyte `memcpy`/`memset` cycles.
  - Fixed 2× ABBA frame-count denominators in `examples/showcase/main.blood` (`FLETCH_BENCH_BUNNIES` and `FLETCH_BENCH_GPUMESH`).
  - Guarded Vulkan quad-arena capacity against overflow before first allocation and tracked per-in-flight-frame dynamic mesh submission via monotonic `vk_submit_seq` before retiring/reallocating buffers.
  - Reset cached Metal render-encoder state after encoder acquisition, defaulted `depthTex` to `MTLStorageModePrivate`, and set `layer.framebufferOnly = NO`.
  - Gated D3D11 constant-buffer validity flags on successful `win_update_cb` calls and triggered `ring_2d_need_discard` on index-buffer map failure.
  - Enabled AArch64 FTZ/DAZ guards under both Clang and GCC with inline-asm `mrs`/`msr fpcr` fallback in `c_shared/fletch_spsc_audio.h`.
- **Web runtime & demos (`fletch_web`, `examples/`):**
  - Preserved copy-channel pairing across immediate opposite-channel `copy_render_texture_depth`/`copy_render_texture_color` calls without allowing draws or re-entries to reorder past `src`, preserved `ext3d` sheen floats, reset GL blend equations, and hardened `verify.mjs`.
  - Checked `LanternHollowRenderTargets.is_valid` on create/resize without clobbering active targets on failed resize, gated `shader_cached` on all 4 shader slots, guarded partial HDR RT unload, and verified `Offscreen.checksum()` parity in `showcase`.
- **2D & 3D physics correctness (`fletch_physics2d`, `fletch_physics3d`):**
  - Marked woken bodies moved in the `!enable_sleeping` path, computed exact `.ConvexPoly`/`.Compound` rotational drift arms, tightened Taylor thresholds, cleared duplicate pair keys, and guarded `CollisionWorld2D.trace_ray` near-axis/large-origin queries with `f64` fallback.
  - Added `orig_slop` tracking in 3D ray/shape casts, CCD rotational sweep pads, `quad_bvh3d_refit_from_items` validation, shared-edge capsule BVH slope/index tie-breaking, and unlocked 2×2 sub-block inversion for 1-axis linear locks in `inv_sym_3x3_f64`.
- **2D/3D rendering, UI & audio correctness (`fletch_2d`, `fletch_3d`, `fletch_core`, `fletch_ui`, `fletch_audio`):**
  - Advanced arc-ring vertices, bounded AgX LUT shadow error to `<= 1 LSB` via direct fallback below `gam_lut`/`pre_lut` thresholds, guarded `check_collision_circle_rec` against NaN bounds, invalidated mipmaps on texture slice updates, scissor-clipped oversized virtual UI rows, and detached `TransformGraph3D.spawn_child` from root queues.
  - Bounded GLB position accessor byte lengths (`ModelError.OutOfBounds`), tightened skin-weight single-bone fast-path guards, dispatched `Bvh3D.raycast` to exact `f64` on near-axis/invalid-inverse rays with exact `[0,1]` barycentric bounds, retired rejected prepared audio loop points, and clamped `mp3_reorder` source indices.

## [0.1.0-beta.19] - 2026-12-30

### Added
- **Multi-pass render-target re-entry on WebGPU & WebGL2 (`fletch_web`):** Added `WebRtDesc` re-entry pass tracking, `resolve_active_rt_for_write()`, and `post_depth_copy_seq` propagation so `DualKawaseBloomChain` (`mip_count > 1`) and nested render-target scopes preserve chronological submission order instead of overwriting a single pass slot.
- **Web parity & regression tests:** Added end-to-end `bloom_chain` WebGPU/WebGL2 parity checks in `verify_browser.mjs` plus nested-RT 2D+3D, resumed-HDR 3D-first, and resumed-RT `clear_background` custom 2D shader regression tests in `fletch_web_tests.blood`.

### Changed
- **Synchronized documentation & metrics:** Updated repository and site metrics (`16` packages, `123,156` pure lib LOC, `3,765/3,765` documented symbols, `619` tests, `70` properties, `92` proved kernels, `91` benchmark rows), API reference tier filtering (`essential` vs `low-level`/`internal`), and benchmark provenance (including Apple M1 Super Mango Whimsy cross-backend measurements).
- **Desktop example & parity checks:** Hardened `fletch_mac.Offscreen`, `terra_bot*`, `showcase`, and parity runners to check `last_frame_failed()` and fail explicitly on offscreen or hull errors.

### Fixed
- **Web runtime & browser host (`fletch_web`):**
  - Switched `WebGpuRecorder.active_rt_is_hdr()` to `active_phys_rt_id()` so resumed HDR re-entry passes (`>= 17`) retain HDR range across 3D, skybox, and custom 3D shader draws.
  - Cleared `post_depth_copy_mask` / `post_depth_copy_seq` before the `next_reentry_pass_slot >= 128` early return in `open_reentry_pass`, cleared `post_depth_copy_mask[csrc_phys]` in `clear_gpu` when no remaining descriptor references `csrc_phys`, routed `clear_gpu_with_shaders` using the post-touch active pass slot, and uploaded tangents in the `shadow_active` branch of `flush_3d_gpu_c3d`.
  - Deferred early WebGPU `device.lost` fallback in `bridge.mjs` until initialization finishes (`initDone`/`earlyLost`), destroyed `device` if post-`getContext("webgpu")` init throws, disposed `active` before throwing on `preferredBackend === "webgpu"` early loss, chained outer `.catch?.(() => {})` on `device.lost`, isolated `onUncapturedError` (`reportErr`), `glOpts` callbacks (`safeCall`), and `onFallback`, wrapped `replaceChild` with `glBackend.dispose()` cleanup, skipped `onContextRestored` when `tryCreateGl` returns `null`, fixed non-finite `resize()` `dpr` double-scaling in `bridge.mjs` and `webgl2.mjs`, and reset `needPending` in `audio_worklet.js` when `req <= 0`.
  - Kept `bridge.mjs` under the `145 KB` raw budget (`144,823 B` raw / `33,108 B` gz9).
- **2D/3D physics & snapshots (`fletch_physics2d`, `fletch_physics3d`):**
  - Fixed world-anchored `Body3DId.NONE` joint restore and dead-slot/`prev_rot`/`sleep_timer` parity in `physics3d_snapshot.blood`, scale-invariant 3D GJK distance reduction (`gjk_dist_reduce`), cloth substep clamping, heightfield 3×3 seed height sanitization and `f64` AABB distance, terrain/mesh CCD edge cases, and 2D wake/inertia/projection/snapshot guards.
- **Native backends, UI & audio:**
  - Lazily compiled D3D11 `ps3d_opaque` on first `bm == 4u` draw and unified UTF-8 truncation in `fletch_win.c`; hardened Metal, Vulkan, and D3D11 depth-binding guards, light strength clamps, and `c_shared/` shims (`9/9` mirrors).
  - Fixed audio SPSC/streaming loop edge cases and UI modal/popup/layout and EOF input handling.
- **Docs & tooling (`site/`, `docs/`):**
  - Fixed compiling `fletch_physics3d` island-job examples (`site/scripts/gen-api-docs.mjs`, `site/src/content/docs/packages.md`), replaced the invalid `/* */` comment in the `fletch_mac` API example with `//`, avoided `existsSync` TOCTOU in `writeIfChanged`, synced `wasm-sizes.json` / `web-host-sizes.json` / `docs/BENCHMARKS.md` §4 / `verification.md`, and standardized `Raylib 6.2`, `PostFxPass.agx`, `docs/COMPARISON.md` (`318 KB` lean floor), `SITE_META.workloadCount` (`91`), and `site/src/pages/index.astro` snippets.

## [0.1.0-beta.18] - 2026-12-30

### Added
- **Curated flagship web showcase:** Consolidated the live website showcase around three self-contained, zero-import WebGPU/WebGL2 demos (`Terra Bot`, `Collision Arena`, and `Lantern Hollow`) with HDR grading, modular asset/scenario splits, and live frame telemetry, alongside deterministic headless tests for `hello_frame` and `hello_mac`.
- **Cross-backend parity & benchmark tooling:** Added PNG parity checks, reproducible benchmark harness scripts, and API stability-tier filtering in the generated `/api/` reference.

### Changed
- **Single MIT license:** Standardized the repository on a single MIT license (`fc781bd0`, `2026-12-29`).
- **Documentation & API polish:** Rewrote 178 constructor, destroy, and core API doc comments across core, UI, 2D, 3D, audio, and software rendering packages; synchronized `PROVED_KERNELS` counts, CI runner references, Vulkan 1.0 requirements, and pure-library metrics (`16` packages, `122,012` pure lib LOC, `3,764/3,764` documented, `607` tests, `70` properties, `92` proved kernels).

### Fixed
- **2D & 3D physics and collision invariants:**
  - Unified 2D `PhysicsWorld2D` + `CollisionWorld2D` chronological multi-bounce bullet CCD with symmetric rollback and sensor compaction, fixed speculative contact waking (including angular closing velocity and solver normal-impulse waking), kept load-bearing speculative contacts (`separation > 0 && normal_impulse > 0`) inside sleep islands, clamped `ang_vel` in both velocity commit steps, and reclaimed owned `ConvexPoly`/`Compound` handles via `ColSlot2D.owned_shape` across `spawn_from_body2d`, `despawn`, `clear`, and `sync_from_physics2d`.
  - Unified 3D world+body bullet CCD (`apply_unified_ccd_with_collision`) with `CollisionWorld3D` sweep bounding, mirror-aware `can_solve` and `SurfaceProp` restitution parity, shallow inward `start_solid` thin-wall stopping, piecewise-linear dynamic target re-verification with bounded sorted re-sweeps on dropped or shifted-TOI hits, dual-clamping of fast non-bullet dynamic targets, and full position commit.
  - Encoded kinematic placement state in `kin_moved` to prevent double-integration on `sync_to_physics3d_with_dt`, cleared `kin_moved` unconditionally across steps (including `enable_sleep == false`) and on `spawn`/`despawn`/`set_body_kind`, switched `set_rotation` to antipodal-aware fine-turn comparison (`<= 1e-12`), restored `gravity_scale = 1.0` when promoting `Static` or `Kinematic` bodies with `gravity_scale == 0.0`, propagated `world_mutated_for_sleep` across `CollisionWorld3D` mutations including `sync_from_graph3d` and `clear()` while preserving fresh unsynced sleep state, and allowed zero-gravity `CharacterState3D.step_in_physics_world` without injecting downward weight impulses.
  - Hardened snapshot validation (`FPS2`/`FPS3`), axis-lock DOF handling, joint break clearing, restitution combine/threshold parity, and `TriMesh`/heightfield corner contacts.
- **Rendering, UI, audio & platform backends:**
  - Aligned 2D alpha blending, HDR fog linearity, PBR sheen/fog parity, sampling guards, WGSL `pow` base clamping, and GPU cleanup across `fletch_2d`, `fletch_3d`, and `fletch_web`.
  - Fixed Vulkan quad-depth, MSAA/HDR pipelines, screen-grab/suspended render-target depth layout tracking, shader token scanning, and Linux/Android clipboard, URI, and dialog paths.
  - Fixed Metal/D3D11 readback epoch tracking, audio SPSC ring alignment, WAV/QOA/Ogg/MP3/DSP guards, UI dropdown/scroll/gamepad navigation leaks, and removed remaining `innerHTML` calls from `DemoStage`.

## [0.1.0-beta.17] - 2026-12-29

### Fixed
- **Physics & collision (2D/3D):** Hardened finite/epsilon guards, broadphase/narrowphase overflow handling, symmetric bullet-vs-bullet CCD rollback with contact/event pair purging, clamped `TileGrid2D` overlap/sweep coordinates, near anti-parallel `solve_mover_planes` push-out caps, pre-checked `PhysicsSnapshot3D.to_bytes` wire limits, ghost-edge and sleep-island determinism, and rigid-body/character-mover edge cases across `fletch_physics2d` and `fletch_physics3d`.
- **Native GPU & platform backends:**
  - **Vulkan (`c_shared/fletch_vk_core.inc`, Linux/Android):** Tightened device-lost recovery, slab/descriptor error paths, image/buffer bounds checks, swapchain recreation, and render-target synchronization.
  - **Metal (`c_shared/fletch_metal_core.inc`, macOS/iOS):** Fixed active stencil-clear preservation in empty clears, drawable/readback synchronization, and command-buffer lifecycle guards.
  - **Windows (`pkg/fletch_win`):** Released partial D3D11/DXGI interfaces before WARP fallback retry, cleared stale handles and IBL state cleanly on `try_recover_device`, and strengthened handle/input safety.
- **Web & 3D rendering:**
  - Fixed CPU non-PBR vertex-lit rough equirectangular environment lookups in `fletch_3d` (`sample_equirect_rough_f32` for hemisphere and roughness-attenuated environment sampling).
  - Fixed `webgl2.mjs` HDR render-target fallback FBO thrashing, rebound canvas input listeners across WebGPU device loss in `bridge.mjs`, clamped `TEXTURE_MAX_LEVEL`/`mipLevelCount` for truncated compressed payloads, eliminated `compileGlProgram` shader and init listener leaks, and isolated failing custom shaders so sibling shaders continue syncing.
- **Documentation & CI integrity:**
  - Updated universal GPU ABI documentation and exact per-backend binding tables (`SkyboxUniforms` `128 B`, `Ext3DUniforms` `960 B`, `Shader3DSceneUniforms` `480 B`), pinned `/api/` GitHub source links to the exact built commit/ref, and synchronized `site.webmanifest` and package LOC metrics (`92` proved kernels).
  - Enforced `[1-9][0-9]* proved` in `scripts/verify_prove_kernels.sh`, replaced vacuous prove entries in `ci/prove_kernels.txt` with real hot-loop kernels, added retry wrappers around CI package fetches (`scripts/retry.sh`), and factored Windows Blood installation into `scripts/install_blood.ps1`.

## [0.1.0-beta.16] - 2026-12-29

### Added
- **16-tap IGN-rotated Golden-Angle Vogel disk DoF:** Upgraded `PostFxPass.tilt_shift_dof` with CoC foreground bleed rejection across CPU evaluation and all 6 GPU backends.
- **2D custom WGSL multi-texture aux bindings (`sample_aux(0..3)`):** Added `Draw.set_shader_aux_texture(slot, tex)` and `Draw.clear_shader_aux_textures()` across CPU and all 6 GPU backends (`WebShader2DDraw` ABI `352 -> 368 B`).
- **Built-in 3D PBR Charlie velvet sheen:** Added `sheen_color`, `sheen_strength`, `sheen_roughness`, and `Material3DExt.sheen(...)` across CPU, Metal, Vulkan, D3D11, WebGPU, WebGL2, and custom `Shader3D` `eval_extra_lights_pbr` (`Ext3DUniforms` ABI `944 -> 960 B` via trailing `sheen_color_rough: [f32; 4]`).
- **Persistent handle-backed `fletch_web` layers:** Added caller-owned `@derive(Copy, Eq)` handles with idempotent `.destroy()` and zero-`defer` layers (`WebGpuPassHandle` / `GpuPassCanvasFromHandle`, `WebInputHandle` / `InputFromHandle`, `WebPlatformHandle` / `PlatformFromHandle`), unifying `GpuPassCanvas`, `Input`, and `Platform` over the same helpers (`fletch_web.wasm` `-96,692 B`, `lantern_hollow_web.wasm` `-59,999 B`).
- **Web host control helpers:** Added `FrameControl.resize(width, height)`, `FrameControl.invalidate_gpu_caches()`, `PlatformControl.is_clipboard_dirty()`, and `PlatformControl.take_dirty_clipboard()`.

### Fixed
- **D3D11 built-in PBR environment roughness:** `sample_env_equirect` now samples mipmaps via `GetDimensions` + `SampleLevel(..., lod)` so rough metallic reflections blur cleanly across mip levels.
- **Windows cursor lock & raw-input isolation:** Separated explicit `cursor_user_hidden` intent from `cursor_locked` so `enable_cursor()` preserves prior `hide_cursor()` state, accumulated raw mouse deltas in `double`, resynced client cursor position on unlock, and reference-counted `RIDEV_REMOVE`.
- **D3D11 shader/RT hardening:** Propagated `force_bilinear` (`has_dst & 2`) into `vs_quad` draws and included `ps_depth_res` compile/create status in initialization checks.
- **MSL transpiler:** Reset `prev_def` on non-whitespace tokens in `rewrite_msl_fn_args` so nested helper calls inside inline vector constructors emit arguments instead of declarations.
- **CI & Pages integrity:** Added `--check` and `--out-dir` modes to `scripts/build-site-wasm.sh` (preventing silent `wasm-sizes.json` drift in `pages.yml` and deduplicating Wasm builds in `ci.yml`), added `examples/lantern_hollow_web/` to Linux ASan, added non-empty `terra_bot` PNG checks on Linux/Windows, and added an explicit MSVC `/W3 /WX /std:c17` check in the Windows CI job.

## [0.1.0-beta.15] - 2026-12-28

### Added
- **Shared pure GPU renderer core packages (`fletch_vk`, `fletch_metal_core`):** Extracted `caps: []` / `test_caps: []` shared Vulkan and Metal wrapper packages used across Linux/Android and macOS/iOS (`10` pure packages + `6` platform backends = `16` total).
- **2D indie craft primitives across Tier-1 backends and `Headless.Software`:** Instanced `ShaderQuad2D` / `draw_shader_quads`, 1-draw GPU SDF text, `BlendMode.Screen` and `BlendMode.Subtract`, 2D stencil masking (`begin_stencil_mask*`, `begin_stencil_test*`, `end_stencil_mode`), `sample_screen(uv)`, `copy_render_texture_color`, and single-pass translucent `Path2D` strokes.
- **Lantern Hollow 2D craft showcase:** Pure simulation (`examples/lantern_hollow_core/`) and zero-import Wasm32 web build (`examples/lantern_hollow_web/`), wired into CI (`verify.mjs --lantern`, `verify_browser.mjs --lantern`) and Pages.
- **Documentation & API gate:** Complete product-grade rewrite of repository guides and `site/src/content/docs/`, `100%` `///` type doc coverage across all `16/16` packages, full function/method search indexing in `/search-index.json`, and CI enforcement via `--require-type-docs`.

### Performance
- **Vulkan (`c_shared/fletch_vk_core.inc`):** Added 16/32 MiB slab sub-allocator with coalescing free lists and persistent host-visible mapping, 3-frame deferred retirement queues eliminating mid-frame `vkDeviceWaitIdle` stalls, `VkPipelineCache` persistence, lazy 2D shader pipeline compilation in `vk_get_2d_st_pipe`, and Android dead-code stripping.
- **Metal (`c_shared/fletch_metal_core.inc`):** Lazy PSO compilation, TBDR early-Z opaque shader path, single-pass memoryless MSAA resolve, and ARC cleanup fixes.
- **Web (`pkg/fletch_web`):** Preserved active `extra_lights` across draws in `WebGpuRecorder.record_ext3d`, skipped unchanged static GPU mesh tangent uploads via reuse bit `31`, hash-deduplicated `syncCompressedTextures` mip uploads, added synchronous `webglcontextrestored` rebuild in `createM15WebRenderer`, and raised `--ci-software` Chrome startup timeout to `30s`.
- **Head-to-head benchmark refresh:** Updated reproducible Section 2 head-to-head numbers against Box2D `v3.2.0`, Jolt `v5.7.0` (profilers/debug/asserts OFF), and Raylib `6.2`, plus bit-exact `IslandJob3D` `4T` multi-island scaling (`2.19–2.39×` solve speedup with `chunk_len = 1`).

### Fixed
- Linearized sRGB fog color in HDR across Metal, Vulkan, D3D11, WebGPU, WebGL2, `render3d.blood`, and both GPU/CPU paths of `Shader3D`.
- Mirrored `body_in_joint_island` / `col_hard_count` hard-vs-soft contact partitioning inside `solve_island_job_3d` (`physics3d_parallel.blood`).
- Replaced magic-float sentinel scraping in `shader_bridge.blood` / `shader_transpile.blood` with exact `_sf_<fi>` index tracking, word-boundary `struct Params` detection, and brace/comment-aware MSL struct scanning.
- Guarded `pack_skin_palette_into(...)` return counts, fixed Metal drawable rounding (`floor(... + 0.5)`), added `ttf.blood` `rn > 64` intra-row scan guard, wrapped `window_android.blood` raw-handle 2D calls with mutex + `frame_failed`, wired `Softness3D` in joint-island call sites, and expanded `fletch_ui` behavioral tests.
- Promoted active Metal memoryless MSAA render targets to `MTLStorageModePrivate` with an opaque fullscreen quad restore on mid-RT splits (`capture_screen_grab`, `clear_stencil`), added growable per-frame `quadBuf` ring staging for `shader_draw_quads`, pre-reserved Vulkan slab `free_list` capacity ahead of `vk_free_alloc`, and removed dead `linux_evdev_to_key` from `fletch_android`.
- Hardened D3D11/Win32 destroy cleanup during device loss, added `WM_KILLFOCUS` key-up resets and mutex-guarded 2D camera calls, deduplicated shared HLSL preambles, and added WARP active guards on D3D11 tests.
- Extracted pure `fletch_audio.audio_host` shared across all 5 OS backends (`-645` LOC), moved seek/loop preparation outside `BoxLease`, and added `O(1)` zero-alloc loop-wrap decoder cursors (QOA, Ogg, MP3).
- Fixed `strip_wgsl_comments` token fusion, `shader_cpu` integer unary `-` and per-pixel string cloning, comment-aware brace matching in `shader_transpile`, LDR fog sky-blend linear-to-sRGB conversion, HDR `CasSharpen` headroom in WebGPU/WebGL2, and `texWarm` resets on `onContextRestored`/`onFallback` in `demos.mjs`.
- Fixed `physics3d` joint `dt` clamp (`0.25 -> 0.05`), `Distance` joint warm-starting, `restore_snapshot` validation, `gjk_cast_prims_f64` degenerate/t0 handling, `physics2d` `ccd_adv_frac` double-resolve sentinel, and `character3d` `stick_to_floor_dist`.
- Fixed inaccurate code snippets across `site/src/pages/index.astro`, `site/scripts/gen-api-docs.mjs`, and `site/src/content/docs/`, removed sidebar type truncation in `api/[pkg].astro`, and scoped `gen-api-docs.mjs` proof verification to `PROVED_KERNELS` (`92` canonical kernels in `ci/prove_kernels.txt`, retiring `4` superseded entries and adding `sphere_clears_hull_x8`, net `95 -> 92`).

## [0.1.0-beta.14] - 2026-12-28

### Added
- **Hardware GPU skeletal skinning (`MAX_BONES = 64`):** Fixed `20 B/vert` attribute stream (`JOINTS_0: u8x4` + `WEIGHTS_0: f32x4`) and `4 KiB` bone palette across main, shadow, and custom tangent-aware `Shader3D` passes (including instanced draws) on Metal, iOS Metal, Vulkan, Android Vulkan, D3D11, WebGPU, WebGL2, and `Headless.Software`.
  - Pure `fletch_3d` API: `MAX_BONES`, `pack_skin_weights_into`, `pack_skin_palette_into`, `skin_packed_mesh_into`, `GpuMeshSlotMap.set_skin`, `load_mesh_gpu_skinned`, `set_mesh_gpu_skin`, `draw_mesh_gpu_skinned`, and `draw_mesh_gpu_skinned_instanced`.
  - Identical per-vertex 4-tuple sanitization and normalization across Blood core and all GPU backends.
  - Web bridge support via `FrameControl.export_skins_3d` (with `compact_3d` binding remap; `GpuPassCanvasLite` returns `0u32`), `readM15SkinMeshDescs`, `readM15SkinBindings`, and `syncSkins3D`.
- Expanded static `--prove` CI coverage to `95` kernels at `0 checked`.

### Fixed
- Released the 5th vertex buffer slot, skinned PSOs, and skin ring buffers during Metal teardown on macOS and iOS.
- Released `il_tang` and `il_skin_tang` input layouts in D3D11 `shader3d_destroy`.
- Compiled Vulkan skinned shader modules and pipelines lazily on first skinned draw to prevent startup stalls.
- Hardened WebGPU bridge initialization with `minBindingSize: 256` on `bglC2d` binding 1, software WebGPU adapter rejection, `device.lost` / `uncapturederror` callbacks, and `isLost` guards.

## [0.1.0-beta.13] - 2026-12-27

### Added
- **`BlendMode3D` in `fletch_core.RenderState3D`:** Added `.Inherit` (default), `.Alpha`, `.Additive`, and `.Opaque` across all 6 GPU backends and `Headless.Software`. `.Inherit` preserves inner `begin_blend_mode(...)` scopes.
- **`sample_env_map(dir, roughness)` in `Shader3D`:** Supported across CPU evaluation and all 5 GPU emitters, with automatic sky-IBL fallback when no environment map is bound.
- **`PostFxPass.fxaa()` / `fxaa_default()`:** Single-step perceptual-luma FXAA edge antialiasing (`POSTFX_KIND_COUNT = 16`) across CPU, transpiler targets, WebGPU, and WebGL2.
- **`AudioEffect.LowPassQ` & `AudioEffect.HighShelf`:** Zero-alloc DF2T stereo biquad filters (`fletch_audio.audio_apply_biquad_stereo`).
- **KTX2 `KTXorientation`:** Parses KVD `"KTXorientation\0"` into `Ktx2Texture.orientation_y_up`, adds `Ktx2Texture.flip_y()` for `Rgba8*` and `Bc3*`, and adds `encode_ktx2_with_orientation`.

### Fixed
- Enabled linear sRGB decode on untextured vertex/material colors for linear `RGBA16F` targets without double-linearizing GGX.
- Unified slope-scaled PCSS/PCF shadow bias parity across Metal, Vulkan, D3D11, WebGPU, WebGL2, and all `Shader3D` emitters, including cascade-1 bias selection in Vulkan and D3D11.
- Restored `render_state_3d_active` cleanly after `draw_skybox_3d` on Metal and verified zero extra encoders on mid-pass `BlendMode3D` switches.
- Widened native `postfx_cache` arrays from `15` to `16` slots to match `POSTFX_KIND_COUNT`.

## [0.1.0-beta.12] - 2026-12-27

### Changed
- **Modular 8-package pure-Blood DAG:** Split the former monolithic `pkg/fletch` into 8 acyclic `caps: []` / `test_caps: []` packages with zero FFI and zero `std.*` leaks: `fletch_core`, `fletch_audio`, `fletch_physics2d`, `fletch_2d`, `fletch_ui`, `fletch_3d`, `fletch_physics3d`, and thin umbrella `fletch` (`Headless.Software`, 2D debug-draw, and 2D particle-in-world bridges).

### Breaking Changes — Namespace Migration from `v0.1.0-beta.11`

Because Blood forbids declaring items or methods inside a foreign package namespace, move `fletch.*` references to their owning package and convert cross-package methods to free functions:

| Former (`v0.1.0-beta.11`) | New (`v0.1.0-beta.12`) |
|---|---|
| `fletch.{Rgba, Rect, RectF, Camera2D, TextureId, RenderTextureId, ShaderId, Input, Time, WindowControl, ReplayFrame, Headless.Replay, TransformGraph3D, TileMap2D, GridAStar, SpatialGrid2D, SurfacePropId, ColliderMotion, DepthTest3D, CullMode3D, RenderState3D}` | `fletch_core.*` |
| `fletch.{Mixer, SoundSlotMap, OggStream, MusicStream, Audio, AudioControl, Headless.Audio, audio_*}` | `fletch_audio.*` |
| `fletch.{DynamicBvh2D, QuadBvh2D, CollisionWorld2D, PhysicsWorld2D, PhysicsSnapshot2D, CharacterState2D, QueryFilter2D, physics2d_*}` | `fletch_physics2d.*` |
| `fletch.{Draw, Framebuffer, RenderTextureSlot, RenderTextureSlotMap, Batcher, TextureSlotMap, ShaderSlotMap, PostFxPass, PostFxKind, Path2D, SpriteAnimator, FlowField2D, ParticleEmitter2D, Trail2D, fb_*, glyph_*, path2d_*}` | `fletch_2d.*` |
| `fletch.{UiContext, UiStyle, UiTextboxState, UiMultilineState, UiColorPickerState, ui_*}` | `fletch_ui.*` |
| `fletch.{Draw3D, Camera3D, Mesh3D, Model3D, LightRig, Material3D, Skybox3D, Bvh3D, Frustum3D, TerrainField, TerrainContact3D, LodGroup3D, DecalPool3D, NavMesh3D, ParticleEmitter3D, RibbonTrail3D, Shader3DSlotMap, skin_mesh_into, eval_pbr_ggx_fog_batch}` | `fletch_3d.*` |
| `fletch.{QuadBvh3D, ConvexHull3D, CollisionWorld3D, PhysicsWorld3D, PhysicsSnapshot3D, CharacterState3D, Ragdoll3D, Cloth3D, Capsule3D, QueryFilter3D, physics3d_*, cloth_*, gjk3d_*}` | `fletch_physics3d.*` |
| `fletch.Collision3D` / `Control` / `World` | `fletch_physics3d.Collision3D` / `Control` / `World` |
| `tilemap.draw(...)` | `fletch_2d.draw_tilemap(map, ...)` |
| `cw2d.debug_draw(...)` / `pw2d.debug_draw(...)` | `fletch.debug_draw_collision2d(...)` / `fletch.debug_draw_physics2d(...)` |
| `fb.rasterize_triangle_3d(...)` / `fb.rasterize_batch_3d*(...)` / `fb.rasterize_mesh_3d_custom*(...)` / `fb.draw_skybox(...)` | `fletch_3d.rasterize_triangle_3d(mut fb, ...)` / `fletch_3d.rasterize_batch_3d*(mut fb, ...)` / `fletch_3d.rasterize_mesh_3d_custom*(mut fb, ...)` / `fletch_3d.draw_skybox(mut fb, ...)` |
| `terrain.collide_capsule(cap, skin)` / `terrain.collide_sphere(center, r)` | `fletch_physics3d.terrain_collide_capsule(terrain, cap, skin)` / `fletch_physics3d.terrain_collide_sphere(terrain, center, r)` |
| `em3d.update_in_world(...)` | `fletch_physics3d.update_particles_3d_in_world(mut em3d, ...)` |
| `NavMesh3D.from_collision_terrain(...)` | `fletch_physics3d.navmesh3d_from_collision_terrain(...)` |
| `em2d.update_in_world(...)` | `fletch.update_particles_2d_in_world(mut em2d, ...)` |

## [0.1.0-beta.11] - 2026-12-27

### Added
- **Shared canonical native cores (`c_shared/`):** Extracted `fletch_vk_core.inc` (Linux/Android), `fletch_metal_core.inc` (macOS/iOS), and `fletch_spsc_audio.h` (all 5 native OSes), CI-enforced via `scripts/sync_shims.sh --check`.
- **Low-latency GPU rings:** Added Vulkan 3-frame-in-flight command ring + linear staging arena (eliminating mid-frame `vkWaitForFences` stalls), zero-mutex 2D staging rings on Linux/Android/Windows, Metal 2D `activeEnc` coalescing + 3-slot async texture staging blits, and iOS 3-slot epoch-tracked dynamic mesh rings.
- **Streaming Ogg & pull-thread audio:** Added fixed-buffer streaming `OggStream` (`32 KiB` PCM frame buffer), priority voice stealing (`play_sound_priority`, `play_sound_3d_priority`, `set_voice_priority`, `set_voice_stealing`), lock-free SPSC OS pull threads with output hot-plug recovery across all 5 native backends, and lower-latency Web `AudioWorklet` (`1024`-frame low-water mark).

### Breaking Changes
- Removed `PhysicsWorld3D.step_parallel` (which leaked `std.tasks.Tasks` into pure consumers). Use the pure 3-phase `begin_island_step` / `IslandJob3D.solve` / `finish_island_step` API instead.
- External `.Git` consumers of native backends must add `allow_callbacks: ["fletch_<os>_audio_pull_cb"]` alongside `allow_ffi: true` in `package.blood`.
- Removed public `mixer` fields on native `*AudioState` structs (replaced with `pull_active: bool`) and internal staging fields on native `*Context` structs.
- Added 4 methods to `service Audio` (`play_sound_priority`, `play_sound_3d_priority`, `set_voice_priority`, `set_voice_stealing`).

## [0.1.0-beta.10] - 2026-12-27

### Added
- **3-DOF 2D collision & physics overhaul:** Added 3-DOF rigid bodies, 3-tree `DynamicBvh2D`, 4-wide SIMD `QuadBvh2D` per-segment `Chain2D` BVH, 2-point clipped manifolds with `ContactManifoldCache2D` warm-starting, 8-wide SIMD 12-color Soft-Step TGS, union-find sleep islands, anti-ghost `Chain2D` & `TileGrid2D.bake_chains()`, 9 articulated 2D joints with breakables, bilateral bullet CCD, `ContactEventKind.{Begin, End, Hit}`, plane-solving `CharacterState2D`, and deterministic `"FPS2"` `PhysicsSnapshot2D`.
- Expanded `service Collision2D` with `register_compound`, `unregister_compound`, `shape_distance`, `trace_hull_all_into`, and `collide_mover_2d_with_up`.

### Breaking Changes
- Removed `Copy` from `Body2D`; use `Body2D.duplicate(view Body2D)` when explicit duplication is needed.
- `PhysicsSnapshot2D.restore` now returns `bool` after pre-validating capacities, freelists, joints, and collider handles.
- Added trailing `dispatch: TgsDispatch2D` parameter to `physics2d_solve_aosoa_block_x8`.

## [0.1.0-beta.9] - 2026-12-27

### Added
- **3D solver, broadphase & joint overhaul:** Added AoSoA 8-wide SIMD TGS Softness, 4-wide SIMD dual-tree `QuadBvh3D`, persistent `ContactManifoldCache3D` warm-starting and contact recycling, `Fixed`/`Slider`/`SwingTwist`/`Generic6Dof` joints with breakable events and implicit PD servos, `Cylinder`/`TaperedCapsule`/dynamic `CompoundShape3D` inertia & CCD, SIMD-colored `Cloth3D` with dihedral bending, and deterministic `"FPS3"` `PhysicsSnapshot3D`.
- Updated `Ragdoll3D` hip limits and damping so articulated ragdolls settle to sleep cleanly.
- Restored `@derive(Copy)` on `CharacterState3D` (64 B) with moving-platform jump support.

### Breaking Changes
- Compacted `TriMeshNeighbors3D` to `4 B/tri` (`active_edge_flags` + `edge_dihedral`), removing 6 legacy public fields; use `filter_trimesh_contact_ghost` and `memory_bytes()`.

## [0.1.0-beta.8] - 2026-12-27

### Added
- Added `Skybox3D.elevation_bias` across CPU and all 6 GPU backends (zero ABI break).
- Added WebGPU/WebGL2 zero-redundant-upload GPU texture caching (`FrameControl.reuse_cached_texture`, `hashRgbaWords`) and deferred `env_map_slot` retention.
- Converted flagship Wasm32 demos to hardware-instanced `draw_mesh_instanced_3d` with `0 B/frame` steady-state texture uploads.

## [0.1.0-beta.7] - 2026-12-27

### Added
- Added `Cloth3D.set_particle_state` and procedural `image_height_to_normal`.
- Added epoch-tracked triple-buffered `vbufRing`/`ibufRing` storage for stall-free `fletch_mac_mesh_update` on macOS Metal.
- Unified slope-scaled PCSS shadow bias across WebGPU and WebGL2, and upgraded the 4 Wasm32 showcase demos to `1280×720` with FBM PBR procedural maps.

## [0.1.0-beta.6] - 2026-12-26

### Added
- Coalesced compatible 3D draws into a single Metal `MTLRenderCommandEncoder` (`activeEnc`) on macOS and iOS.
- Linearized `AgxTonemap` polynomial output prior to `pow(1/gamma)` across all backends.
- Added Lagarde F0-tinted sky IBL specular reflections and equirectangular environment maps (`gen_env_equirect_from_skybox`, `set_env_map_3d`).
- Added per-vertex `vec4` tangents (`TBN`) through glTF import, skinning, CPU evaluation, and all 5 GPU shader emitters.
- Added procedural `Skybox3D` starfield, dual-curtain aurora, custom `sky_shader`, and offscreen HDR skybox rendering on WebGPU/WebGL2.
- Added `Collision Arena` (`examples/collision_arena_web/`) as a zero-import Wasm32 physics and CCD showcase.

### Fixed
- Excluded static/kinematic bodies from Baumgarte contact divisors and skipped sleeping-vs-static narrowphase pairs in 3D physics.
- Wired custom 2D `ShaderId` / `draw_shader_texture_depth` PostFX into WebGPU/WebGL2 `GpuPassCanvas`.

## [0.1.0-beta.5] - 2026-12-26

### Added
- Added `TriMesh` and `Heightfield` ghost-edge elimination (`TriMeshNeighbors3D`, `filter_heightfield_contact_ghost`).
- Added flicker-free 4-point max-area contact manifold clustering and paired-child `DynamicBvh3D`.
- Added portable 8-wide SIMD hull support/SAT (`wide_support_x8`, `gjk_collide_hulls_sat`, `gjk_collide_box_hull_sat`) and opt-in bullet CCD (`Body3DDef.with_bullet`).
- Added union-find 3D sleep islands, 8-wide dirty-pose contact recycling, and static-last graph-colored wide SIMD TGS solving.

### Breaking Changes
- Added 4 fields (`soa_vx`, `soa_vy`, `soa_vz`, `inscribed_radius`) to `ConvexHull3D`; construct via `ConvexHull3D.from_points`.

## [0.1.0-beta.4] - 2026-12-26

### Added
- Added portable `std.simd` software rasterizer and audio mixer fast paths, reusable `BlurScratch` triple-box Gaussian blur, and reusable `PngEncoder`.
- Upgraded typography with exact closed-form analytic trapezoidal scanline rasterization, binary-search `cmap`/kerning, GPOS PairPos Format 2 + `ExtensionPos`, composite point anchors, `.ttc` extraction, and a pure-Blood CFF1/Type 2 `.otf` decoder.
- Added pure-Blood `Path2D` vector paths (affine-invariant elliptical arcs, Citardauq tight bounds, dashing, joined strokes, `NonZero`/`EvenOdd` slab fills, GPU batching, and CPU analytic AA).

### Fixed
- Fixed W3C Standard Gamepad button/trigger mapping and DOM mouse Right/Middle swap in the web bridge.
- Stopped active rumble/haptics on focus loss on Linux and macOS, added `DXGI_STATUS_OCCLUDED` pacing on Windows, and removed GNU inline-asm `.deplibs` directives so external native builds link cleanly with `-fno-gnu-inline-asm`.
- Wired `draw_shader_texture_depth` on `GpuCanvas` and hardened browser verifier path containment.

## [0.1.0-beta.3] - 2026-12-26

### Added
- Added streaming `Mp3Stream` decoding (cutting compressed BGM memory footprint sharply versus eager PCM) and frame-0 sample-locked `play_music_sync(ids)`.
- Added cross-OS gamepad rumble (`set_gamepad_vibration`) across Windows XInput, Linux `evdev`, macOS/iOS CoreHaptics, and Web Gamepad API.
- Added 10-point DOM touch forwarding, 4-gamepad support in `WebInputPacketEx`, URL hash helpers, and higher default web renderer limits.
- Exposed `sample_shadow(uv)` and `draw_shader_texture_depth` on CPU, Metal, Vulkan, and D3D11 PostFX shaders.

### Fixed
- Fixed `EXT_meshopt_compression` multi-primitive index decoder resets (`0xFE`/`0xFF` with `codeaux == 0x00`), mapped semantic `MeshoptError` variants, and tightened glTF buffer/stride checks.

## [0.1.0-beta.2] - 2026-12-26

### Added
- Unified window lifecycle controls under `WindowControl`.
- Added `Shader3D` world-space vertex displacement (`displace_world`), `copy_render_texture_depth` across all backends, expanded `1024 B` params, `8` aux texture slots, arrays, `mat3x3f`, varyings, and `discard;`.
- Added Linux `xpad`/Steam Deck D-Pad HAT + axis mapping, Windows Unicode `W` windowing & Per-Monitor V2 DPI, Wayland/X11 portal dialogs & drag-and-drop, and macOS `Cmd` key-up synthesis & left/right modifiers.
- Added gapless QOA looping, per-bus audio effects and ducking gain reads, MP3 Xing/LAME priming/padding trim, and up to `16` concurrent music streams.
- Added pure-Blood `BTYPE=10` dynamic Huffman inflate verification, KTX2 reverse mip/DFD fixes with CPU BC7 decode fallback, and `EXT_meshopt` stride decoding.

### Fixed
- Fixed Linux and Android Vulkan CCW backface culling, SSR ray-depth marching/bias, UI modal/popup z-order and gamepad navigation, multiline caret scrolling, IME preedit across desktop OSes, and color-picker hex editing.

## [0.1.0-beta.1] - 2026-12-26

### Added
- Added pure-Blood RFC 1951 deflate/inflate, Base64url, SHA-256, `EXT_meshopt_compression`, and KTX2 v2 (`BC3`/`BC7`/`ASTC4x4`) GPU compressed textures across all backends.
- Added `TextureColorSpace.{Srgb, Linear}` / `load_texture_srgb`, unified Cook-Torrance GGX energy conservation, `RenderState3D`, `1x`–`16x` anisotropic filtering, `CasSharpen` and `Ssr` PostFX passes (`15` total), `KHR_materials_emissive_strength`, and in-place `update_mesh_gpu`.
- Expanded `Key` to 82 keys, added 11 `MouseCursor` shapes, deferred UI popups, async `FileDialog`, X11 `Xdnd` file drop, selection/word-wrap text editing, and `#RRGGBBAA` color picker.
- Added readable scene depth and aux textures in `Shader3D`, audio `Music`/`Sfx`/`Ambience` sub-buses with ducking/crossfading, and opt-in `fletch_web.GpuPassCanvasLite` (excluding `Shader3DSlotMap` to trim Wasm32 builds).

### API Notes
- `Mixer.set_bus_ducking` takes `AudioDuckMode { Off, Manual, AutoOnSfx }`.
- `KeyModifiers.primary_shortcut()` excludes `AltGr`.

## [0.1.0-alpha.7] - 2026-12-25

### Added
- Added `Clipboard`, `FileDialog`, and `Shell` services with `Headless.Platform` layers, drag-and-drop file queues, Unicode text input, `ImeComposition`, and `KeyModifiers` across all 7 targets.
- Expanded `UiContext` with TTF/SDF font binding, modal focus traps, gamepad focus navigation, dropdowns, tabs, split panes, context menus, tooltips, color picker, multiline clipboard editor, virtual lists, and outline rows.

## [0.1.0-alpha.6] - 2026-12-25

### Added
- Added custom 3D vertex/fragment WGSL shaders (`Shader3DId`) across CPU and 5 GPU emitters (`WATER`, `FOLIAGE_WIND`, and `CLAY_STRATA` presets).
- Added `ShadingModel3D` (`BlinnPhong`, `PbrGgx`, `ClaySss`), `Material3DExt` (clearcoat, wrap-SSS), distance + height `Fog3D`, 2-cascade CSM + PCSS soft shadows, 16 local lights (`4 + 12`), and glTF `KHR_materials_clearcoat` / `KHR_materials_specular`.

## [0.1.0-alpha.5] - 2026-12-25

### Added
- Added linear HDR `RGBA16F` render targets, readable `Depth32F` textures, and diorama PostFX passes (`AgxTonemap`, `DualKawaseDown`/`Up`, `TiltShiftDof`, `SsaoContactShadow`, `VolumetricMist`, `DualKawaseBloomChain`) across all 7 targets.

## [0.1.0-alpha.4] - 2026-12-25

### Changed
- Dual-licensed Fletch under **`MIT OR Apache-2.0`** (`LICENSE`, `LICENSE-MIT`, `LICENSE-APACHE`).
- Privatized `GpuMeshSlotMap` internals, added stale-handle and overflow guards across all backends, hardened `bridge.mjs` dynamic buffers and host helpers, and fixed benchmark warmup symmetry for retained `GpuMeshId`.

## [0.1.0-alpha.3] - 2026-12-25

### Added
- Added upload-once retained GPU static meshes (`GpuMeshId`) across all 7 targets, dynamic growable WebGPU/WebGL2 buffers with retained `meshCache`, and `createWebHostHelpers()` in `bridge.mjs`.

## [0.1.0-alpha.2] - 2026-12-25

### Changed
- Moved browser demo entrypoints and `ffi:` out of `pkg/fletch_web` into `examples/fletch_web_demo/`, leaving all published pure packages `caps: []`, `test_caps: []`, and `pkg/fletch_web` free of `--allow-ffi`.

## [0.1.0-alpha.1] - 2026-12-25

### Added
- Initial prerelease of **Fletch** on **Blood `0.0.22`**: pure-core 2D/3D immediate-mode batchers, `Headless.Software` deterministic rasterizer, universal 400 B PBR GPU ABI, WGSL transpiler, glTF/OBJ models, skeletal animation, morph targets, IK, QEM LOD, TrueType/SDF/OpenType text, immediate-mode UI, streaming audio (`WAV`, `QOA`, `FLAC`, `Ogg Vorbis I`, `MP3`), 3D spatial voices, DSP, `"FRPL"` binary replays, `TerrainField`, `NavMesh3D`, `TileMap2D`, `GridAStar`, `FlowField2D`, embedded 2D/3D collision & physics worlds, `Ragdoll3D`, XPBD `Cloth3D`, and 7 backends (Headless, macOS Metal, iOS Metal, Linux Vulkan, Android Vulkan, Windows D3D11, zero-import Wasm32 WebGPU/WebGL2/Canvas2D).
