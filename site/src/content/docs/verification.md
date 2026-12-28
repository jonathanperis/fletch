---
title: Verification & Benchmarks
description: Canonical v0.1.0-beta.14 verification snapshot — 8-package pure DAG, 92/92 loop-proved kernels, Linux/macOS/Windows/ASan suites, 4/4 external .Git consumers, Wasm32 payloads, and honest Box2D/Jolt/Raylib head-to-head benchmarks.
section: Audio, Platform & Proof
order: 11
---

Measured on **`2026-12-28` (`v0.1.0-beta.14`)** on Apple M1 (`arm64`, Darwin `27.3.0`), `ubuntu-24.04` (AMD EPYC `9355P`), and `windows-2022` (`blood 0.0.22`). This page stays synchronized with `ci/prove_kernels.txt` and `docs/BENCHMARKS.md`.

## Verification Summary (`v0.1.0-beta.14`)

| Gate | Result |
|---|---|
| `scripts/sync_shims.sh --check` | `ok: 9 shared shim mirrors match c_shared/` (CI-enforced) |
| `blood check` & `blood lint pkg/ examples/` | `ok: check`, `0` lint findings |
| `blood test --skip-tag display` | Linux **`337/337`** (`74` skipped, `0` failed, `0` refused; CI gates `linux`, `macos`, `windows`) |
| `blood test --seeds 0:64 -k property:` | **`69/69` passed** (VM `std.Tape` shrinking fuzzers) |
| Standalone `--prove` kernels | **`92/92` at `0 checked`** (strict regex `'(^|[^0-9])0 checked([^0-9]|$)'` across Linux, macOS, Windows CI) |
| External `.Git` `caps: []` consumers | **`4/4` passed** (`audio_only`, `physics2d_only`, `pure_2d_ui`, `umbrella_all`) |
| Native ASan+LSan suites | Lavapipe `fletch_linux` `28/28`, `fletch_android` `14/14` (`0` leaks; CI also gates `nebula_drift`, `terra_bot`) |
| Bare C23 / GCC C11 `-Wall -Wextra -Werror` | Clang C23 (incl. `-Wcast-qual` on `fletch_spsc_audio.h`), GCC C11, and `node --check` all clean |
| Deterministic `hello_frame.main` | `128x96 RGBA8 draws=3 verts=760 png=1080B fnv1a=14484642444526898942` |
| Wasm32 `--release --opt z` (`clang 18` / `lld 18`) | `collision_arena_web` **`916,269 B`** (`+2,664 B`), `terra_bot_web` **`767,062 B`** (`+2,688 B`), `nebula_drift_web` **`300,976 B`** (`+2,151 B`), `fletch_web` **`1,448,407 B`** (`+78,851 B`, incl. GPU skinning demo) — all **`0` imports**, `skin=ok` |
| Shared JS web host payload | Initial WebGPU: `bridge.mjs` **`145,153 B`** + `wgsl.mjs` **`52,771 B`** + `audio_worklet.js` **`3,695 B`** (**`201,619 B` raw / `45,361 B` gz**); lazy `webgl2.mjs` **`131,513 B`** + `demos.mjs` **`35,382 B`** (**`368,514 B` / `78,303 B` gz** total) |

## Head-to-Head Benchmarks vs Box2D `v3.1.1`, Jolt `v5.7.0` & Raylib `5.5`

Measured on the same **AMD EPYC 9355P** (4 vCPU, Ubuntu 24.04, Clang 18.1.3 `-O3 -march=x86-64-v3`, AVX2, no AVX-512; `blood 0.0.22 --release`), `1` warmup + `5` timed runs (median reported). Jolt used default CMake `Release` (`-DJPH_PROFILE_ENABLED` on).

| Workload | Fletch | Competitor | Ratio (`Fletch / Comp.`) |
|---|---:|---:|---:|
| `2D-1 pile_512` vs Box2D `v3.1.1` (`1T`, `subStep=4`) | `0.3183 ms/step` | **`0.1473 ms/step`** | `2.16×` slower |
| `2D-2 sleep_1024` vs Box2D `v3.1.1` (`1T`) | **`76.3 ns/step`** | `335.7 ns/step` | **`4.40×` faster** *(early-exit)* |
| `2D-3 stack_10` vs Box2D `v3.1.1` (`1T`) | `2.984 µs/step` | **`1.220 µs/step`** | `2.45×` slower |
| `2D-4b raycast_2000` (`Coll2D` BVH) vs Box2D `v3.1.1` | `673.7 µs` | **`482.1 µs`** | `1.40×` slower |
| `3D-1a pile_256` vs Jolt `v5.7.0` (`1T 4v/2p`) | `0.1778 ms/step` (`4i`) | **`0.0710 ms/step`** | `2.50×` slower |
| `3D-1b pile_512` vs Jolt `v5.7.0` (`1T` / `4T 10v/2p`) | `0.6978 ms` (`4i`) / `0.7475` (`8i`) | **`0.3425 ms`** (`1T`) / **`0.1677 ms`** (`4T`) | `2.04–2.18×` slower `1T` (`4.16–4.46×` vs `4T`) |
| `3D-2 sleep_512` vs Jolt `v5.7.0` (`1T`) | **`2.443 ns/step`** | `247.6 ns/step` | **`101×` faster** *(early-exit)* |
| `3D-3 ragdoll_8x10` vs Jolt `v5.7.0` (`1T`) | `0.3461 ms/step` (`80/80` asleep) | **`0.1178 ms/step`** (`10/80` asleep) | `2.94×` slower |
| `3D-4a raycast_2000` (`Phys3D`) vs Jolt `v5.7.0` | `209.5 µs` (`601` hits) | **`180.7 µs`** (`601` hits) | `1.16×` slower *(exact parity)* |
| `RL-1 collision_100k` vs Raylib `5.5` C | `933.6 µs` | **`842.2 µs`** | `1.11×` slower *(exact parity)* |
| `RL-2a image_800x600` (opaque) vs Raylib `5.5` C | `0.0446 ms/iter` | **`0.0270 ms/iter`** | `1.65×` slower |
| `RL-3 batch_50k` (`Batcher`) vs C `Vertex2D` | `0.5765 ms/frame` | **`0.1834 ms/frame`** | `3.14×` slower |

> **Honest readout:** Fletch is competitive with mature C/C++ libraries on BVH 3D raycasts (`1.16×` of Jolt), 2D shape collision (`1.11×` of Raylib), and `O(1)` all-asleep early-exits (`sleep_512`/`sleep_1024` check an `all_asleep` flag before stepping vs competitor scheduler bookkeeping), while trailing Box2D `v3.1.1` (`2.16–2.45×`), Jolt `v5.7.0` (`1.88–2.94×` `1T`, `4.16–4.46×` `4T`), and raw C image/batch loops (`1.65–3.14×`). Note: the table above is a `beta.11` standardized head-to-head snapshot (with Jolt `-DJPH_PROFILE_ENABLED` ON), whereas the `EPYC 9355P` rows in the subsystem table below come from earlier mixed-shape/iteration runs (`beta.9`/`beta.10`). Full notes live in `docs/BENCHMARKS.md` Section 12.

## Metal 2D Throughput — BunnyMark (`--release`, 3-slot warmed)

*(Note: compares Fletch Metal against Raylib `v6.2` on macOS OpenGL — apples-to-oranges pending a pinned cross-API repro script.)*

| Bunnies | Vertices | `step` | `per_quad` | `bulk` | `bulk` FPS | Raylib `v6.2` |
|---:|---:|---:|---:|---:|---:|---:|
| 50,000 | 200,000 | 0.138 ms | 2.733 ms | 2.199 ms | 454 | 4.49 ms (223 fps) |
| 100,000 | 400,000 | 0.299 ms | 4.664 ms | 4.048 ms | 247 | 7.64 ms (131 fps) |
| 250,000 | 1,000,000 | 0.832 ms | **10.702 ms** | **9.933 ms** | **100** | 16.86 ms (59 fps) |

## Retained 3D GPU Meshes (`FLETCH_BENCH_GPUMESH=1`, Apple M1 Metal `--release`)

| Workload | Scene | `stream` | `retained` | FPS | Note |
|---|---|---:|---:|---:|---|
| `gpumesh_307k` | `256,000` static + `51,200` shadow = `307,200` tris/frame, `800×600` (both paths 3-slot warmed, parity asserted) | 1.367 ms | **1.176 ms** | **850** | **`1.16×` vs internal streaming** (`stream_ck == ret_ck`) |

## Pure-Blood Engine Subsystems (`FLETCH_BENCH_ENGINE=1`)

All timed loops are warmed and include printed checksum sinks so LLVM cannot dead-code-eliminate work.

| Subsystem | Workload | Time | Note |
|---|---|---:|---|
| `Bvh3D.build_mesh` | 48×24 torus (`2,304` tris, `1,415` nodes) | 0.849 ms | flat iterative stack |
| `Bvh3D.raycast` | 2,000 rays vs 2,304-tri torus | **3.373 ms** | **22.50× vs brute** (`75.870 ms`) |
| `fletch_3d.cull_boxes` | 10,000 AABBs × 100 passes | **6.971 ms** | `0.070 ms`/10k pass |
| `ParticleEmitter2D.update` | 4,096 cap × 100 ticks | **1.214 ms** | `12.14 µs`/tick, zero alloc |
| `ParticleEmitter3D.update` | 4,096 cap × 100 ticks | **1.480 ms** | `14.80 µs`/tick, zero alloc |
| `skin_mesh_into` | 1,024 verts, 4-bone LBS × 200 | **16.231 ms** | `81.15 µs`/mesh |
| `blend_morph_targets_into` | 1,024 verts, 2 morphs × 200 | **2.042 ms** | `10.21 µs`/mesh |
| `Mixer.render_interleaved` | 8×3D voices + QOA, `48,128` frames | **1.972 ms** | **508.5× realtime** |
| `Mixer` (`Reverb`+`Chorus`+`SoftClip`) | 8-comb/4-AP + chorus + clip, `48,128` | **4.023 ms** | **249.3× realtime** |
| `InputReplay.to_bytes` / `from_bytes` | 1,000 frames (`44,020` B, N=200) | **0.012 / 0.013 ms** | `"FRPL"` v1 + bounds/NaN validation |
| `GridAStar.find_path` | 64×64 double-wall maze × 200 | **32.663 ms** | `0.163 ms`/search |
| `FlowField2D.build_from_goals` | 64×64 maze × 200 rebuilds | **12.106 ms** | **`60.5 µs`/rebuild** (`2.70×` vs A*) |
| `step_flock_2d` | 512 boids × 100 steps | **18.789 ms** | `187.9 µs`/tick |
| `TileMap2D.move_and_slide` | 100,000 swept AABB moves | **1.773 ms** | `17.7 ns`/move |
| `step_sprite_animators` | 4,096 animators × 200 ticks | **6.465 ms** | `7.9 ns`/animator |
| `TransformGraph3D` | 4,096-node tree × 200 updates | **38.617 ms** | **`47.1 ns`/node** |
| `TerrainField.raycast` | 64×64 (`8,192` tris) × 2,000 rays | **0.673 ms** | **`337 ns`/ray** |
| `solve_fabrik_3d` | 4-bone chain × 10,000 solves | **2.426 ms** | **`243 ns`/solve** |
| `NavMesh3D` (`find_path_into`) | 32×32 terrain + obs (`932` polys) × 200 | **4.773 ms** | **`23.9 µs`/query** (`200/200` reached) |
| `CharacterState3D.step_on_terrain` | 2,000 direct heightfield steps | **3.434 ms** | `1.72 µs`/step |
| `CollisionWorld2D` (mixed traces) | 256 static + 32 dyn (2k rays, 500 CA hulls, 500 movers) | **1.201 ms** | **28.02× vs brute** (`902/902` parity) |
| `CollisionWorld3D` (mixed traces) | 256 rotated static + 32 dyn (2k rays, 500 GJK-cast hulls, 200 movers) | **1.971 ms** | **11.10× vs brute** (`655/655` parity, `hull500=3.043 ms`) |
| `world_synergy_3d_64x100` | 64 mixed bodies + 4 joints + mover + particles + cloth + decals × 100 | **97.837 ms** | **`0.978 ms`/frame** (`16.3k` contacts) |
| `PhysicsWorld2D` (512 active TGS) | 512 boxes vs brute (EPYC 9355P) | **0.239 ms/step** | **`6.23×` vs brute** (`13,248` contacts) |
| `PhysicsWorld2D` (1,024 sleep) | 1,024 asleep in 34 frames (EPYC 9355P) | **121.48 ns/step** | `0` contacts |
| `PhysicsWorld3D` (512 pile) | 512 mixed bodies (EPYC 9355P) | **1.318 ms/step** | `120,291` contacts |
| `PhysicsWorld3D` (512 sleep) | 512 asleep (EPYC 9355P) | **63.5 ns/step** | `0` contacts |
| `Ragdoll3D` (`8×10` humanoids) | 80 limbs, 72 joints (EPYC 9355P) | **0.623 ms/step** | **`80/80` asleep by frame 360** |
| `Cloth3D` (XPBD + dihedral bend) | 16×16 (`256` p, `1,378` c) (EPYC 9355P) | **0.352 ms/frame** | `2.35×` faster than scalar |
| `OggStream` vs eager decode | `8,820` frames (EPYC 9355P) | **1.945 vs 1.802 ms** | fixed **`32,768 B`** vs `70,560 B` PCM |
| `audio_select_steal_victim` | 64 voices × 200k (EPYC 9355P) | **24.4 ns/call** | `3/0` proved |
| `ogg_overlap_add_stereo` | 2,048/2,048 × 5k (EPYC 9355P) | **117.6 ns/call** | `39/0` proved |
| Lavapipe Vulkan 2D ring | 500 quads/frame × 100 | **0.302 ms/frame** | incl. `offscreen_readback` |
| `ui_studio_virtual_list_100k_1000` | 100k-row virtual range × 1,000 | **0.015 ms** | `14.8 ns`/pass |

## All 92 Statically Proved Kernels (`0 checked`)

Blood's `--prove` pass is intraprocedural per function and runs standalone (never mixed with other flags). Every kernel below is verified in `linux`, `macos`, and `windows` CI jobs against `'(^|[^0-9])0 checked([^0-9]|$)'`:

```sh
blood profile fletch_physics3d.physics3d_sap_pairs --prove
blood profile fletch_physics3d.physics3d_solve_aosoa_block_x8 --prove
blood profile fletch_physics2d.physics2d_solve_aosoa_block_x8 --prove
blood profile fletch_3d.eval_pbr_ggx_fog_batch --prove
blood profile fletch_2d.agx_tonemap_buffer --prove
blood profile fletch_ui.ui_compute_virtual_row_rects --prove
blood profile fletch_audio.ogg_overlap_add_stereo --prove
blood profile fletch_audio.audio_select_steal_victim --prove
```

- **World & Nav (10, `fletch_core` / `fletch_2d` / `fletch_3d` / `fletch_physics3d`):** `fletch_3d.Bvh3D.raycast` (`36/0`), `fletch_core.GridAStar.find_path` (`36/0`), `fletch_2d.FlowField2D.build_from_goals` (`122/0`), `fletch_2d.step_flock_2d` (`22/0`), `fletch_3d.terrain_build_grid_into` (`70/0`), `fletch_3d.cull_terrain_chunks` (`5/0`), `fletch_physics3d.terrain_collide_capsule_cells` (`43/0`), `fletch_3d.gen_prop_scatter` (`8/0`), `fletch_3d.decal_build_terrain_mesh_into` (`76/0`), `fletch_3d.nav3d_compute_poly_bounds` (`11/0`).
- **Physics (36, `fletch_physics2d` / `fletch_physics3d`):** `fletch_physics2d.{PhysicsWorld2D.step, PhysicsWorld2D.step_broadphase, physics2d_integrate_vel, physics2d_integrate_pos, physics2d_narrowphase_brute, physics2d_solve_single_joint_vel, physics2d_recycle_contacts_x8, physics2d_solve_aosoa_block_x8, ContactManifoldCache2D.lookup_point, ContactManifoldCache2D.store_point, dyn_bvh2d_query_aabb, dyn_bvh2d_query_ray, quad_bvh2d_query_aabb, quad_bvh2d_query_ray, solve_planes_2d, clip_vector_2d}` and `fletch_physics3d.{physics3d_integrate, physics3d_integrate_vel, physics3d_integrate_pos, physics3d_sap_pairs, physics3d_solve_contacts, physics3d_solve_joints, solve_single_joint_vel_ex, project_single_joint_pos, gjk3d_support_index, convex_hull_world_aabb, epa_find_closest_face, epa_vis_has_edge, world3d_count_body_contacts, wide_support_x8, sphere_clears_hull_x8, physics3d_recycle_contacts_x8, physics3d_solve_aosoa_block_x8, hull_clip_faces_into, ContactManifoldCache3D.store_point, ContactManifoldCache3D.lookup_point}`.
- **Rendering, UI, Audio & Anim (27, `fletch_core` / `fletch_2d` / `fletch_3d` / `fletch_ui` / `fletch_audio`):** `fletch_2d.{ParticleEmitter2D.update, step_sprite_animators, trail2d_build_mesh_into, agx_tonemap_buffer, srgb_rgba8_to_linear_batch, fb_blend_span_alpha_simd, glyph_scanline_accumulate_band, path2d_tessellate_stroke_quads}`, `fletch_3d.{skin_mesh_into, blend_morph_targets_into, cull_boxes, solve_fabrik_3d, ribbon3d_build_mesh_into, blend_skeleton_poses_into, lod_accumulate_quadrics, validate_gpu_mesh_indices, eval_pbr_ggx_fog_batch, meshopt_reconstruct_vertex_plane, pack_skin_weights_into, pack_skin_palette_into}`, `fletch_core.TransformGraph3D.update_world_transforms`, `fletch_ui.ui_compute_virtual_row_rects`, and `fletch_audio.{audio_apply_bus_gain_ramp_stereo, audio_mix_accumulate_simd, audio_select_steal_victim, ogg_overlap_add_stereo, audio_apply_biquad_stereo}`.
- **Cloth & Spatial (19, `fletch_core` / `fletch_physics2d` / `fletch_physics3d`):** `fletch_core.SpatialGrid2D.{rebuild, query_pairs, query_active_pairs, query_aabb, query_radius}`, `fletch_physics3d.{cloth_xpbd_predict, cloth_xpbd_solve_constraints, cloth_solve_one_constraint, cloth_xpbd_solve_color_x8, cloth_xpbd_solve_dihedral_bend, collision3d_bvh_ray_candidates, collision3d_bvh_aabb_candidates, collision3d_sap_pair_candidates, collision3d_dyn_bvh_aabb_candidates, quad_bvh3d_query_aabb, quad_bvh3d_query_ray}`, and `fletch_physics2d.{collision2d_bvh_ray_candidates, collision2d_bvh_aabb_candidates, collision2d_sap_pair_candidates}`.

## Reproduce Benchmarks Locally

```sh
blood build showcase.main --release -o /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=250000 /tmp/showcase_rel
FLETCH_BENCH_ENGINE=1 /tmp/showcase_rel
FLETCH_BENCH_GPUMESH=1 /tmp/showcase_rel
rm -f /tmp/showcase_rel
```
