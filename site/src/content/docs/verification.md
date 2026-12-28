---
title: Verification & Benchmarks
description: Canonical v0.1.0-beta.12 verification snapshot — 8-package pure DAG, 92/92 loop-proved kernels, 323 Linux tests, 69 VM properties, ASan suites, 4/4 external .Git consumers, Wasm32 payloads, and Apple M1 / AMD EPYC benchmarks.
section: Platform & Proof
order: 8
---

Measured on **`2026-12-27` (`v0.1.0-beta.12`)** on Apple M1 (`arm64`, Darwin `27.3.0`), `ubuntu-24.04` (AMD EPYC `9355P`), and `windows-2022` (`blood 0.0.22`). This page tracks the latest SemVer release alongside `.github/workflows/ci.yml`.

## Verification Summary (`v0.1.0-beta.12`)

| Gate | Result |
|---|---|
| `scripts/sync_shims.sh --check` | `ok: 9 shared shim mirrors match c_shared/` (CI-enforced) |
| `blood check` & `blood lint pkg/ examples/` | `ok: check`, `0` lint findings |
| `blood test --skip-tag display` | Linux **`323/323`** (`71` skipped, `0` failed, `0` refused; CI gates `linux`, `macos`, `windows`) |
| `blood test --seeds 0:64 -k property:` | **`69/69` passed** (VM `std.Tape` shrinking fuzzers) |
| Standalone `--prove` kernels | **`92/92` at `0 checked`** (strict regex `'(^|[^0-9])0 checked([^0-9]|$)'` across Linux, macOS, Windows CI) |
| External `.Git` `caps: []` consumers | **`4/4` passed** (`audio_only`, `physics2d_only`, `pure_2d_ui`, `umbrella_all`) |
| Native ASan suites | Lavapipe `fletch_linux` `26/26`, `fletch_android` `12/12`, `nebula_drift` `1/1`, `terra_bot` `1/1` (`0` leaks) |
| Bare C23 / GCC C11 `-Wall -Wextra -Werror` | Clang C23 (incl. `-Wcast-qual` on `fletch_spsc_audio.h`), GCC C11, and `node --check` all clean |
| Deterministic `hello_frame.main` | `128x96 RGBA8 draws=3 verts=760 png=1080B fnv1a=14484642444526898942` |
| Wasm32 `--release --opt z` (`clang 18` / `lld 18`) | `collision_arena_web` **`910,401 B`** (`-108 B`), `terra_bot_web` **`761,170 B`** (`-185 B`), `nebula_drift_web` **`298,757 B`** (`-354 B`), `fletch_web` **`1,356,341 B`** (`-6,316 B`) — all **`0` imports** |
| Shared JS web host payload | `bridge.mjs` **`357,495 B` raw / `72,246 B` gz** + `audio_worklet.js` **`2,742 B` raw / `871 B` gz** (`360,237 B` / `73,117 B` gz) |

## Metal 2D Throughput — BunnyMark (`--release`, 3-slot warmed)

| Bunnies | Vertices | `step` | `per_quad` | `bulk` | `bulk` FPS | Raylib `v6.2` |
|---:|---:|---:|---:|---:|---:|---:|
| 50,000 | 200,000 | 0.138 ms | 2.733 ms | 2.199 ms | 454 | 4.49 ms (223 fps) |
| 100,000 | 400,000 | 0.299 ms | 4.664 ms | 4.048 ms | 247 | 7.64 ms (131 fps) |
| 250,000 | 1,000,000 | 0.832 ms | **10.702 ms** | **9.933 ms** | **100** | 16.86 ms (59 fps) |

## Pure-Blood Engine Subsystems (`FLETCH_BENCH_ENGINE=1` — 43 measured workloads across 39 sections)

All timed loops are warmed and include printed checksum sinks so LLVM cannot dead-code-eliminate work. The `Time` column reports the headline accelerated/primary phase; sub-phase timings (`hull500`, `mover`) appear in `Note`.

| Subsystem | Workload | Time | Note |
|---|---|---:|---|
| `Bvh3D.build_mesh` | 48×24 torus (`2,304` tris, `1,415` nodes) | 0.849 ms | flat iterative stack |
| `Bvh3D.raycast` | 2,000 rays vs 2,304-tri torus | **3.373 ms** | **22.50× vs brute** (`75.870 ms`) |
| `fletch.cull_boxes` | 10,000 AABBs × 100 passes | **6.971 ms** | `0.070 ms`/10k pass |
| `ParticleEmitter2D.update` | 4,096 cap × 100 ticks | **1.214 ms** | `12.14 µs`/tick, zero alloc |
| `ParticleEmitter3D.update` | 4,096 cap × 100 ticks | **1.480 ms** | `14.80 µs`/tick, zero alloc |
| `skin_mesh_into` | 1,024 verts, 4-bone LBS × 200 | **16.231 ms** | `81.15 µs`/mesh |
| `blend_morph_targets_into` | 1,024 verts, 2 morphs × 200 | **2.042 ms** | `10.21 µs`/mesh |
| `Mixer.render_interleaved` | 8×3D voices + QOA, `48,128` frames | **1.972 ms** | **508.5× realtime** |
| `Mixer` (`Reverb`+`Chorus`+`SoftClip`) | 8-comb/4-AP + chorus + clip, `48,128` | **4.023 ms** | **249.3× realtime** |
| `InputReplay.to_bytes` | 1,000 frames (`44,020` B, N=200) | **0.012 ms** | `"FRPL"` v1 |
| `InputReplay.from_bytes` | 1,000 frames (`44,020` B, N=200) | **0.013 ms** | full bounds/NaN validation |
| `GridAStar.find_path` | 64×64 double-wall maze × 200 | **32.663 ms** | `0.163 ms`/search |
| `SpringVec3.step` + `ease` | 4,096 springs × 100 ticks | **8.850 ms** | `88.5 µs`/4,096 |
| `TileMap2D.move_and_slide` | 100,000 swept AABB moves | **1.773 ms** | `17.7 ns`/move |
| `PhysicsWorld2D.step` | 128 circles/boxes × 200 | **7.534 ms** | `37.7 µs`/step |
| `PhysicsWorld2D.step_broadphase` | 512 bodies × 100 (`SpatialGrid2D`) | **2.901 ms** | **9.26× vs O(N²) brute** (`3529/3529` parity) |
| `PhysicsWorld2D` + joints | 128 bodies + 128 joints × 200 | **7.864 ms** | `39.3 µs`/step |
| `step_sprite_animators` | 4,096 animators × 200 ticks | **6.465 ms** | `7.9 ns`/animator |
| `CharacterState3D.step` | 2,000 BVH capsule steps | **4.169 ms** | `2.08 µs`/step |
| `CharacterState3D.step_on_terrain` | 2,000 direct heightfield steps | **3.434 ms** | `1.72 µs`/step |
| `TransformGraph3D` | 4,096-node tree × 200 updates | **38.617 ms** | **`47.1 ns`/node** |
| `FlowField2D.build_from_goals` | 64×64 maze × 200 rebuilds | **12.106 ms** | **`60.5 µs`/rebuild** |
| `step_flock_2d` | 512 boids × 100 steps | **18.789 ms** | `187.9 µs`/tick |
| `TerrainField.raycast` | 64×64 (`8,192` tris) × 2,000 rays | **0.673 ms** | **`337 ns`/ray** |
| `solve_fabrik_3d` | 4-bone chain × 10,000 solves | **2.426 ms** | **`243 ns`/solve** |
| `ribbon3d_build_mesh_into` | 128-pt ribbon × 1,000 rebuilds | **3.521 ms** | **`3.52 µs`/rebuild** |
| `gen_prop_scatter` | 128 props × 500 rebuilds | **25.592 ms** | `51.2 µs`/rebuild |
| `decal_build_terrain_mesh_into` | 64 decals × 1,000 rebuilds | **45.351 ms** | `45.4 µs`/rebuild |
| `PhysicsWorld3D.step` (SAP) | 256 mixed bodies × 100 | **73.124 ms** | **1.93× vs O(N²) brute** (`55,648/55,648` parity) |
| `PhysicsWorld3D.step` (GJK+EPA) | 128 staggered Sphere/Box/Capsule/Hull + floor × 100 (35-step warmup) | **129.953 ms** | `1.300 ms`/step (`31,784` contacts) |
| `PhysicsWorld3D.step_on_terrain` | 64 mixed bodies × 100 | **7.852 ms** | `78.5 µs`/step |
| `PhysicsWorld3D` + joints | 64 bodies, 8×8-link chains × 100 | **12.298 ms** | `123.0 µs`/step |
| `blend_skeleton_poses_into` | 64-bone masked blend × 10,000 | **52.947 ms** | `5.29 µs`/blend |
| `simplify_mesh_3d` (QEM LOD) | 2,304 → 1,152 & → 576 (N=20 avg) | **5.002 ms** | exact 50%/25% targets |
| `Ragdoll3D` (`8×10` humanoids) | 80 limbs, 72 joints × 100 | **50.782 ms** | `0.508 ms`/step |
| `NavMesh3D` (`find_path_into`) | 32×32 terrain + obs (`932` polys) × 200 | **4.773 ms** | **`23.9 µs`/query** (`200/200` reached) |
| `Cloth3D` (XPBD + mesh) | 16×16 (`256` p, `1,378` c) × 100 | **47.925 ms** | `0.479 ms`/frame |
| `CollisionWorld3D` (mixed traces) | 256 rotated static + 32 dynamic (2k distinct rays, 500 distinct GJK-cast hulls, 200 movers) | **1.971 ms** | **11.10× vs brute** (`655/655` parity, `hull500=3.043 ms` — **`58.1×` vs initial marched sweeps**, `7.60 µs`/mover) |
| `CollisionWorld2D` (mixed traces) | 256 static (incl. `Chain2D`/`TileGrid2D`) + 32 dyn (2k distinct rays, 500 distinct CA hulls, 500 movers) | **1.201 ms** | **28.02× vs brute** (`902/902` parity, `hull500=0.615 ms`, `1.42 µs`/mover) |
| `world_synergy_3d_64x100` (unified world) | 64 staggered mixed dynamic bodies + 4 joints + mover + 3D particles + cloth + decals × 100 (10-step warmup) | **97.837 ms** | **`0.978 ms`/frame** (`body_c=10,474`, `world_c=5,859`, `sensor_ev=14`, `sink=869`) |
| `agx_tonemap_256x256_50` (CPU fallback) | 256×256 linear HDR `RGBA` → `RGBA8` AgX × 50 | **442.282 ms** | `8.85 ms`/frame CPU fallback (GPU runs in hardware shader) |
| `pbr_ggx_fog_4096_100` (CPU GGX + fog) | 4,096 verts × 100 (`GGX` + clearcoat + wrap-SSS + fog) | **20.432 ms** | `204.3 µs`/pass (`eval_pbr_ggx_fog_batch` `12/0` proved) |
| `ui_studio_virtual_list_100k_1000` (Studio UI) | 100k-row virtual range + `Rect` batch × 1,000 | **0.015 ms** | `14.8 ns`/pass (`built=25,000`, `ui_compute_virtual_row_rects` `5/0` proved) |

## Retained 3D GPU Meshes (`FLETCH_BENCH_GPUMESH=1`, Apple M1 Metal `--release`)

| Workload | Scene | `stream` | `retained` | FPS | Note |
|---|---|---:|---:|---:|---|
| `gpumesh_307k` | `256,000` static + `51,200` shadow = `307,200` tris/frame, `800×600` (both paths 3-slot warmed, parity asserted) | 1.367 ms | **1.176 ms** | **850** | **`1.16×` vs internal streaming** (`stream_ck == ret_ck`) |

## All 92 Statically Proved Kernels (`0 checked`)

Blood's `--prove` pass is intraprocedural per function and runs standalone (never mixed with other flags):

```sh
blood profile fletch.nav3d_compute_poly_bounds --prove
blood profile fletch.cloth_xpbd_predict --prove
blood profile fletch.cloth_xpbd_solve_constraints --prove
blood profile fletch.cloth_solve_one_constraint --prove
blood profile fletch.gjk3d_support_index --prove
blood profile fletch.convex_hull_world_aabb --prove
blood profile fletch.epa_find_closest_face --prove
blood profile fletch.epa_vis_has_edge --prove
blood profile fletch.collision3d_bvh_ray_candidates --prove
blood profile fletch.collision3d_bvh_aabb_candidates --prove
blood profile fletch.collision3d_sap_pair_candidates --prove
blood profile fletch.collision2d_bvh_ray_candidates --prove
blood profile fletch.collision2d_bvh_aabb_candidates --prove
blood profile fletch.collision2d_sap_pair_candidates --prove
blood profile fletch.world3d_count_body_contacts --prove
blood profile fletch.validate_gpu_mesh_indices --prove
blood profile fletch.agx_tonemap_buffer --prove
blood profile fletch.eval_pbr_ggx_fog_batch --prove
blood profile fletch.ui_compute_virtual_row_rects --prove
blood profile fletch.meshopt_reconstruct_vertex_plane --prove
blood profile fletch.srgb_rgba8_to_linear_batch --prove
blood profile fletch.audio_apply_bus_gain_ramp_stereo --prove
blood profile fletch.fb_blend_span_alpha_simd --prove
blood profile fletch.audio_mix_accumulate_simd --prove
blood profile fletch.glyph_scanline_accumulate_band --prove
blood profile fletch.path2d_tessellate_stroke_quads --prove
blood profile fletch.collision3d_dyn_bvh_aabb_candidates --prove
blood profile fletch.wide_support_x8 --prove
blood profile fletch.physics3d_recycle_contacts_x8 --prove
blood profile fletch.physics3d_solve_contacts_wide_tgs --prove
blood profile fletch.quad_bvh3d_query_aabb --prove
blood profile fletch.quad_bvh3d_query_ray --prove
blood profile fletch.physics3d_solve_aosoa_block_x8 --prove
blood profile fletch.cloth_xpbd_solve_color_x8 --prove
blood profile fletch.physics3d_integrate_vel --prove
blood profile fletch.physics3d_integrate_pos --prove
blood profile fletch.cloth_xpbd_solve_dihedral_bend --prove
blood profile fletch.hull_clip_faces_into --prove
blood profile fletch.ContactManifoldCache3D.store_point --prove
blood profile fletch.ContactManifoldCache3D.lookup_point --prove
blood profile fletch.solve_single_joint_vel_ex --prove
blood profile fletch.dyn_bvh2d_query_aabb --prove
blood profile fletch.dyn_bvh2d_query_ray --prove
blood profile fletch.quad_bvh2d_query_aabb --prove
blood profile fletch.quad_bvh2d_query_ray --prove
blood profile fletch.ContactManifoldCache2D.lookup_point --prove
blood profile fletch.ContactManifoldCache2D.store_point --prove
blood profile fletch.physics2d_recycle_contacts_x8 --prove
blood profile fletch.physics2d_solve_aosoa_block_x8 --prove
blood profile fletch.physics2d_integrate_vel --prove
blood profile fletch.physics2d_integrate_pos --prove
blood profile fletch.physics2d_solve_single_joint_vel --prove
blood profile fletch.solve_planes_2d --prove
blood profile fletch.clip_vector_2d --prove
blood profile fletch.audio_select_steal_victim --prove
blood profile fletch.ogg_overlap_add_stereo --prove
```

Every kernel below is verified in `linux`, `macos`, and `windows` CI jobs against `'(^|[^0-9])0 checked([^0-9]|$)'`:

- **World & Nav (10):** `Bvh3D.raycast` (`36/0`), `GridAStar.find_path` (`36/0`), `FlowField2D.build_from_goals` (`122/0`), `step_flock_2d` (`22/0`), `terrain_build_grid_into` (`70/0`), `cull_terrain_chunks` (`5/0`), `terrain_collide_capsule_cells` (`43/0`), `gen_prop_scatter` (`8/0`), `decal_build_terrain_mesh_into` (`76/0`), `nav3d_compute_poly_bounds` (`11/0`).
- **Physics (39):** `PhysicsWorld2D.step` (`12/0`), `PhysicsWorld2D.step_broadphase` (`12/0`), `physics2d_integrate` (`11/0`), `physics2d_integrate_vel` (`29/0`), `physics2d_integrate_pos` (`13/0`), `physics2d_solve_and_correct` (`13/0`), `physics2d_narrowphase_brute` (`12/0`), `physics2d_solve_joints` (`17/0`), `physics2d_solve_single_joint_vel` (`14/0`), `physics2d_recycle_contacts_x8` (`41/0`), `physics2d_solve_aosoa_block_x8` (`103/0`), `ContactManifoldCache2D.lookup_point` (`33/0`), `ContactManifoldCache2D.store_point` (`29/0`), `dyn_bvh2d_query_aabb` (`10/0`), `dyn_bvh2d_query_ray` (`10/0`), `quad_bvh2d_query_aabb` (`11/0`), `quad_bvh2d_query_ray` (`11/0`), `solve_planes_2d` (`7/0`), `clip_vector_2d` (`3/0`), `physics3d_integrate` (`43/0`), `physics3d_integrate_vel` (`32/0`), `physics3d_integrate_pos` (`13/0`), `physics3d_sap_pairs` (`43/0`), `physics3d_solve_contacts` (`78/0`), `physics3d_solve_joints` (`10/0`), `solve_single_joint_vel_ex` (`40/0`), `project_single_joint_pos` (`20/0`), `gjk3d_support_index` (`4/0`), `convex_hull_world_aabb` (`11/0`), `epa_find_closest_face` (`5/0`), `epa_vis_has_edge` (`3/0`), `world3d_count_body_contacts` (`15/0`), `wide_support_x8` (`13/0`), `physics3d_recycle_contacts_x8` (`43/0`), `physics3d_solve_contacts_wide_tgs` (`51/0`), `physics3d_solve_aosoa_block_x8` (`218/0`), `hull_clip_faces_into` (`4/0`), `ContactManifoldCache3D.store_point` (`38/0`), `ContactManifoldCache3D.lookup_point` (`32/0`).
- **Rendering, Audio & Anim (24):** `ParticleEmitter2D.update` (`9/0`), `skin_mesh_into` (`30/0`), `blend_morph_targets_into` (`12/0`), `cull_boxes` (`5/0`), `step_sprite_animators` (`5/0`), `TransformGraph3D.update_world_transforms` (`27/0`), `solve_fabrik_3d` (`67/0`), `trail2d_build_mesh_into` (`66/0`), `ribbon3d_build_mesh_into` (`50/0`), `blend_skeleton_poses_into` (`17/0`), `lod_accumulate_quadrics` (`19/0`), `validate_gpu_mesh_indices` (`3/0`), `agx_tonemap_buffer` (`18/0`), `eval_pbr_ggx_fog_batch` (`12/0`), `ui_compute_virtual_row_rects` (`5/0`), `meshopt_reconstruct_vertex_plane` (`8/0`), `srgb_rgba8_to_linear_batch` (`18/0`), `audio_apply_bus_gain_ramp_stereo` (`16/0`), `fb_blend_span_alpha_simd` (`45/0`), `audio_mix_accumulate_simd` (`9/0`), `audio_select_steal_victim` (`3/0`), `ogg_overlap_add_stereo` (`39/0`), `glyph_scanline_accumulate_band` (`4/0`), `path2d_tessellate_stroke_quads` (`25/0`).
- **Cloth & Spatial (19):** `SpatialGrid2D.rebuild` (`58/0`), `SpatialGrid2D.query_pairs` (`36/0`), `SpatialGrid2D.query_active_pairs` (`40/0`), `SpatialGrid2D.query_aabb` (`25/0`), `SpatialGrid2D.query_radius` (`25/0`), `cloth_xpbd_predict` (`10/0`), `cloth_xpbd_solve_constraints` (`5/0`), `cloth_solve_one_constraint` (`6/0`), `cloth_xpbd_solve_color_x8` (`71/0`), `cloth_xpbd_solve_dihedral_bend` (`45/0`), `collision3d_bvh_ray_candidates` (`16/0`), `collision3d_bvh_aabb_candidates` (`16/0`), `collision3d_sap_pair_candidates` (`9/0`), `collision3d_dyn_bvh_aabb_candidates` (`13/0`), `quad_bvh3d_query_aabb` (`11/0`), `quad_bvh3d_query_ray` (`11/0`), `collision2d_bvh_ray_candidates` (`16/0`), `collision2d_bvh_aabb_candidates` (`16/0`), `collision2d_sap_pair_candidates` (`9/0`).

## M92 Shared Shims, Streaming Ogg, Voice Stealing & Vulkan 2D Ring Benchmarks (`--release`, AMD EPYC 9355P)

| Scenario | Result |
|---|---|
| `ogg_eager` vs `OggStream` (`8,820` frames) | **`1.802 ms`** vs **`1.945 ms`**; fixed **`32,768 B`** PCM buffer vs **`70,560 B`** eager |
| `audio_select_steal_victim` (`64` voices × `200k`) | **`24.4 ns/call`** (`4.883 ms`, `3/0` proved) |
| `ogg_overlap_add_stereo` (`2,048`/`2,048` × `5k`) | **`117.6 ns/call`** (`0.588 ms`, `39/0` proved) |
| Lavapipe Vulkan 2D ring (`500` quads/frame × `100`) | **`0.302 ms/frame`** (`30.161 ms`, incl. `offscreen_readback`) |

## M91 2D Collision & Physics King Benchmarks (`--release`, AMD EPYC 9355P)

| Scenario | Result |
|---|---|
| `1_active_512_tgs_vs_brute` | **`0.239 ms/step`** vs `1.486 ms/step` (**`6.23×` faster**, `13,248` contacts parity) |
| `2_sleep_1024` | **`121.48 ns/step`** (**`1,024/1,024` asleep** in `34` frames, `0` contacts) |
| `3_chain_1000_aabb_10k` | **`0.330 ms`** vs `3.260 ms` linear (**`9.88×` faster**, `39,989` hits parity) |
| `3b_chain_1000_ray_10k` | **`0.361 ms`** (`10,000` vertical axis-aligned ray hits) |
| `4_char2d_10k` | **`0.859 µs/step`** (`1.16M` steps/s, zero alloc) |
| `5_snap_128_rt100` | **`20.21 µs/rt`**, `"FPS2"` wire **`15,621 B`**, `from_bytes` **`34.41 µs/decode`** |

## M90 + Review #25 3D Physics, Sleep, Cloth3D & Snapshot Benchmarks (`--release`, AMD EPYC 9355P)

| Scenario | Result |
|---|---|
| `1_pile_512_mixed` | **`1.318 ms/step`** (`120,291` contacts, `-30.3%` vs M83; vs `0.55 ms` target — re-bench post-M92) |
| `2_sleep_512` | **`63.5 ns/step`** (`512/512` naturally asleep, `0` contacts) |
| `3_stack_256_4x4x16` | **`0.438 ms/step`** (`99,661` contacts) |
| `4_ragdoll_8x10` | **`0.623 ms/step`** (**`80/80` asleep by frame 360**; vs `0.25 ms` target) |
| `5_cloth_16x16_4x4` | **`0.352 ms/frame`** (`2.35×` faster than initial M90; vs `0.10 ms` target) |
| `6_snapshot_128` | **`0.050 ms/roundtrip`** (capture + restore + checksum) |
| `7_parallel_8x16` | `step` **`0.225 ms/step`** vs inline zero-alloc `step_islands` **`0.334 ms/step`** |

## 3D Collision, SIMD Hull SAT, Bullet CCD, Sleep & Wide TGS (`--release`, AMD EPYC 9355P)

| Workload | Baseline / Active | New / Sleeping | Result |
|---|---:|---:|---|
| `wide_support_x8` vs `gjk3d_support_index` (`64` verts × `100k`) | `7.460 ms` | **`1.283 ms`** | **`5.82×` faster** |
| `gjk_collide_hulls_sat` vs `gjk_collide_hulls` (`50k` near-pairs) | `45.112 ms` | **`2.211 ms`** | **`20.41×` faster** |
| `collision3d_dyn_bvh_aabb_candidates` vs linear scan (`512` boxes × `10k`) | `1.751 ms` | **`0.980 ms`** | **`1.79×` faster** |
| `TriMesh` sliding (`10 m/s` across `20` flat triangles, `120` steps) | — | `x=20.000 m, vx=10.000` | **`100.00%` velocity retained** |
| Bullet CCD thin-wall stop (`240 m/s` vs `0.05 m` wall) | — | `100/100` | **Zero tunneling** |
| Resting grid (`128` / `256` / `512` boxes, colored TGS) | `1.622` / `3.175` / `6.792 ms` | **`1.219` / `2.356` / `5.171 ms`** | **`1.31–1.35×` faster** (`100%` asleep) |

## Head-to-Head Benchmarks vs Box2D `v3.1.1`, Jolt `v5.7.0` & Raylib `5.5`

Measured on the same **AMD EPYC 9355P** (4 vCPU, Ubuntu 24.04, Clang 18.1.3 `-O3 -march=x86-64-v3`, AVX2, no AVX-512; `blood 0.0.22 --release`), `1` warmup + `5` timed runs (median reported). Jolt used default CMake `Release` (`-DJPH_PROFILE_ENABLED` on).

| Workload | Fletch `v0.1.0-beta.11` | Competitor | Ratio (`Fletch / Comp.`) |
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

**Bottom line:** Fletch is competitive with mature C/C++ libraries on BVH 3D raycasts (`1.16×` of Jolt), 2D shape collision (`1.11×` of Raylib), and sleeping-world early-exits, while trailing Box2D `v3.1.1` (`2.16–2.45×`), Jolt `v5.7.0` (`1.88–2.94×` `1T`, `4.16–4.46×` `4T`), and raw C image/batch loops (`1.65–3.14×`). Full details and parity notes live in `docs/BENCHMARKS.md` Section 12.

## Reproduce Benchmarks Locally

```sh
blood build showcase.main --release -o /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=250000 /tmp/showcase_rel
FLETCH_BENCH_ENGINE=1 /tmp/showcase_rel
FLETCH_BENCH_GPUMESH=1 /tmp/showcase_rel
rm -f /tmp/showcase_rel
```
