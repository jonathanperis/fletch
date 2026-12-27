# Fletch Benchmarks (Blood `0.0.22`)

Measured on `2026-12-25` (Section 1 at **M20B**, Sections 2 & 5 at **M44A–M58** — #36 `world_synergy_3d_64x100`, #41 `agx_tonemap_256x256_50`, #42 `pbr_ggx_fog_4096_100`, #43 `ui_studio_virtual_list_100k_1000`, unbiased `FLETCH_BENCH_GPUMESH=1`, Wasm32 re-check, Chrome 159 CDP `16/16`, and **`56/56`** proofs re-verified at **M58**; release LLVM `-O3`, ThinLTO where applicable).

## Environment

- **Machine:** Apple M1 (`arm64`, 8 cores, 16 GB RAM)
- **OS:** Darwin `27.3.0` (`xnu-13432.61.2~6/RELEASE_ARM64_T8103`)
- **Compiler:** `blood 0.0.22 (#609f4152, store vintage #97d9c993)`
- **GPU backend:** macOS Metal Offscreen (`800×600`, zero-mutex direct-to-Metal 2D ring staging fast path from `cf67498`, all 3 ring slots warmed prior to timing, 20 timed iterations per mode)

## 1. Metal 2D Throughput — BunnyMark (`--release`)

| Bunnies | Vertices | `step` (ms) | `per_quad` (ms) | `bulk` (ms) | `bulk` FPS | `cf67498` `per_quad` | `cf67498` `bulk` |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 50,000 | 200,000 | 0.138 | 2.733 | 2.199 | 454 | — | — |
| 100,000 | 400,000 | 0.299 | 4.664 | 4.048 | 247 | — | — |
| 250,000 | 1,000,000 | 0.832 | **10.702** | **9.933** | **100** | 16.17 *(1-slot warmup)* | 10.83 *(1-slot warmup)* |

M18–M19 only warmed 1 of the 3 Metal ring slots, charging `per_quad` for 2 buffer-growth reallocations (~6.5 ms). Warming all 3 slots in M20B exposes the true zero-mutex throughput: **250,000 bunnies / 1M vertices in `9.933 ms` (`100 fps` bulk) and `10.702 ms` (`per_quad`)** — `1.70×` faster than official Raylib `v6.2` (`16.86 ms` / `59 fps`).

## 2. Pure-Blood CPU Engine Subsystems (`FLETCH_BENCH_ENGINE=1`, `--release`)

All timed loops include printed checksum sinks so LLVM cannot dead-code-eliminate work, with pre-timing warmups on BVH, particles, skin/morph, audio, physics (2D/3D/joints), terrain/IK/trails/scatter/decals, `blend_skeleton_poses_into`, QEM LOD (1 warm pass, `N=20` timed avg), `Ragdoll3D` (40-step touchdown warmup into ground contact), and #33 `physics3d_convex_capsule_128x100` (35-step touchdown warmup into staggered mixed-shape contact pile, `warm_contacts=2,804`). Particle emitters run `life_min=0.4 / life_max=1.2` with re-bursting to exercise swap-remove churn; `move_and_slide` bounces inside the 64×64 maze interior for `100,000` steps; `InputReplay` averages `200` encode/decode iterations.

| Subsystem | Workload | Time | Throughput / Note |
|---|---|---:|---|
| `Bvh3D.build_mesh` | 48×24 torus (`2,304` tris, `1,415` nodes) | 0.849 ms | Flat iterative stack, zero recursion |
| `Bvh3D.raycast` | 2,000 rays vs. 2,304-tri torus | **3.373 ms** | **22.50× speedup** vs. brute-force `75.870 ms` (`2000/2000` hits match, `warm=1,783`; `36/0` proved) |
| `fletch.cull_boxes` | 10,000 AABBs × 100 passes | **6.971 ms** | `0.070 ms` / 10k-box pass (`visible_sum=324,800`, `sink=35`) |
| `ParticleEmitter2D.update` | 4,096 cap × 100 ticks (active churn + swap-remove) | **1.214 ms** | `12.14 µs` / tick (`active=4096`, zero alloc) |
| `ParticleEmitter3D.update` | 4,096 cap × 100 ticks (active churn + swap-remove) | **1.480 ms** | `14.80 µs` / tick (`active=4096`, zero alloc) |
| `skin_mesh_into` | 1,024 verts, 4-bone LBS × 200 | **16.231 ms** | `81.15 µs` / mesh (per-joint cofactor `det < 0` + `normalize_or_zero` for mirrored bones; `30/0` proved) |
| `blend_morph_targets_into` | 1,024 verts, 2 morph targets × 200 | **2.042 ms** | `10.21 µs` / mesh (`sink=1,035`; `12/0` proved) |
| `Mixer.render_interleaved` | 8 spatial 3D voices + QOA streaming, `48,128` stereo frames | **1.972 ms** | **508.5× realtime** (`(48128/48)/1.9720`, `qoa_bytes=46,568`) |
| `InputReplay.to_bytes` | 1,000 frames (`44,020` B, N=200 avg) | **0.012 ms** | Little-endian `"FRPL"` v1 (`enc_sum=8,804,000`) |
| `InputReplay.from_bytes` | 1,000 frames (`44,020` B, N=200 avg) | **0.013 ms** | Full bounds/NaN/version validation (`dec_sum=200,000`) |
| `GridAStar.find_path` | 64×64 double-wall maze × 200 diagonal searches | **32.663 ms** | `0.163 ms` / search (`path_sum=15,800`, indexed binary heap; `36/0` proved) |
| `SpringVec3.step` + `ease` | 4,096 implicit-Euler springs × 100 ticks | **8.850 ms** | `88.5 µs` / 4,096 springs (`acc=11,857,648`) |
| `TileMap2D.move_and_slide` | 100,000 interior bouncing swept AABB moves | **1.773 ms** | `17.7 ns` / move (`hits=2,082`, `sink=43,415,280`) |
| `PhysicsWorld2D.step` | 128 dynamic circles & boxes × 200 steps | **7.534 ms** | `37.7 µs` / step (`28,528` contacts, zero alloc; `3/0` + factored helpers proved) |
| `Mixer` (`Reverb`+`Chorus`+`SoftClip`) | Freeverb 8-comb/4-AP + quadrature chorus + Padé clip, `48,128` frames | **4.023 ms** | **249.3× realtime** (zero alloc once armed, `sink=-1588`) |
| `PhysicsWorld2D.step_broadphase` | 512 dynamic circles & boxes × 100 steps | **2.901 ms** | **9.26× speedup** vs. `O(N²)` `26.851 ms` (`29.0 µs` / step; **`contacts=3529/3529` bit-for-bit parity** via `sort_contacts_within_body_a`; `13/0` proved) |
| `step_sprite_animators` | 4,096 animators × 200 ticks | **6.465 ms** | `32.3 µs` / 4,096 (`7.9 ns` / animator, intra-frame fast path; `5/0` proved) |
| `CharacterState3D.step` | 2,000 BVH-queried capsule steps | **4.169 ms** | `2.08 µs` / step (zero alloc direct `[u32; 64]` BVH traversal, `sink=77,244`) |
| `TransformGraph3D.update_world_transforms` | 4,096-node 4-ary tree × 200 root-dirty passes | **38.617 ms** | **`47.1 ns` / node** (`819,200` world matrices; `27/0` proved) |
| `FlowField2D.build_from_goals` | 64×64 double-wall maze × 200 rebuilds | **12.106 ms** | **`60.5 µs` / rebuild** (`797,600` reachable cells, `2.7×` faster than single A*; `122/0` proved) |
| `step_flock_2d` | 512 boids × 100 steps (`SpatialGrid2D` + `FlowField2D`) | **18.789 ms** | `187.9 µs` / tick (`467,504` interactions, zero alloc; `22/0` proved) |
| `PhysicsWorld2D` + joints | 128 bodies + 128 alternating distance/spring joints × 200 steps | **7.864 ms** | `39.3 µs` / step (`25,600` active steps, `physics2d_solve_joints` `17/0` proved) |
| `TerrainField.raycast` | 64×64 rolling heightfield (`8,192` tris) × 2,000 pre-built grazing DDA rays | **0.673 ms** | **`337 ns` / ray** (`2000/2000` hits, `sink=47,503`) |
| `solve_fabrik_3d` | 4-bone 3D chain × 10,000 warm-start tracking solves (coord sink) | **2.426 ms** | **`243 ns` / solve** (`10000/10000` reached, `sink=12,206`; `67/0` proved) |
| `ribbon3d_build_mesh_into` | 128-point camera-facing 3D ribbon × 1,000 rebuilds (aged taper + O(1) strided sink) | **3.521 ms** | **`3.52 µs` / rebuild** (`256,000` verts, `sink=3,682`; `50/0` proved) |
| `CharacterState3D.step_on_terrain` | 2,000 direct heightfield capsule steps (no BVH) | **3.434 ms** | **`1.72 µs` / step** (`sink=1,764`; `terrain_collide_capsule_cells` `43/0` proved) |
| `gen_prop_scatter` | 128 slope/spacing-filtered props × 500 rebuilds | **25.592 ms** | **`51.2 µs` / rebuild** (`64,000` placed, `sink=1,131`; `8/0` proved) |
| `decal_build_terrain_mesh_into` | 64 terrain-conforming 3×3 decals × 1,000 rebuilds | **45.351 ms** | **`45.4 µs` / rebuild** (`576,000` verts, `sink=2,702`; `76/0` proved) |
| `PhysicsWorld3D.step` (SAP) | 256 mixed spheres/OBBs + floor × 100 steps | **73.124 ms** | **1.93× speedup** vs. brute `141.057 ms` (`0.731 ms`/step; **`contacts=55648/55648` bit-for-bit parity**, `sink=507`; `35/0`+`43/0`+`72/0` proved) |
| `PhysicsWorld3D.step` (Capsule/Hull) | 128 staggered dynamic Sphere/Box/Capsule/ConvexHull (0.85 m spacing, tilts/vels) + floor × 100 steps | **129.953 ms** | **`1.300 ms` / step** (`warm_contacts=2,804`, `contacts=31,784`, `sink=625`; `gjk3d_support_index` `4/0`, `convex_hull_world_aabb` `11/0`, `epa_find_closest_face` `5/0`, `epa_vis_has_edge` `3/0` proved) |
| `PhysicsWorld3D.step_on_terrain` | 64 mixed spheres/OBBs tumbling on 64×64 heightfield × 100 | **7.852 ms** | **`78.5 µs` / step** (`contacts=4,343`, zero alloc, `sink=173`) |
| `PhysicsWorld3D` + joints | 64 bodies, 8 swinging 8-link mixed chains (`BallSocket`/`Hinge`/`Spring`/`Distance`, `64` joints) × 100 steps | **12.298 ms** | **`123.0 µs` / step** (`sink=215`; `physics3d_solve_joints` `10/0` + `solve_single_joint_vel` `28/0` + `project_single_joint_pos` `18/0` proved) |
| `blend_skeleton_poses_into` | 64-bone masked pose blend (varied antipodal quats + 10-lane sink) × 10,000 | **52.947 ms** | **`5.29 µs` / blend** (`82.7 ns`/bone, `sink=57,057`; `17/0` proved) |
| `simplify_mesh_3d` (QEM LOD) | Two `2,304`-tri torus passes (`-> 1,152` & `-> 576`), link-condition + dup-face guard + 13-neighbor weld + `f64` normals (`N=20` warmed avg) | **5.002 ms** | **Exact 50%/25% targets** (`tris=1152/576`, `sink=2,462`; `lod_accumulate_quadrics` `19/0` proved) |
| `Ragdoll3D` (`8×10` humanoids) | 8 articulated 10-limb humanoids (`80` limbs, `72` joints) + floor × 100 `PhysicsWorld3D.step` calls (40-step touchdown warmup; physics-step only) | **50.782 ms** | **`0.508 ms` / step** (`63.5 µs`/humanoid/step, `contacts=17,784`, `sink=406`) |
| `NavMesh3D` (`NavQuery3D.find_path_into`) | 32×32 rolling terrain + 2 central obstacle walls (`932` polys) × 200 distinct cross-map A* + SSFA funnel queries (3D ridge points) | **4.773 ms** | **`23.9 µs` / query** (`200/200` reached, `wp_sum=5,058`, `sink=14,003`; `nav3d_compute_poly_bounds` `11/0` proved) |
| `Cloth3D` (XPBD step + double-sided mesh) | 16×16 cloth patch (`256` particles, `1,378` constraints, wind + sphere collider + friction snapshot) × 100 frames + `build_mesh_into` | **47.925 ms** | **`0.479 ms` / frame** (`512` double-sided verts, `900` tris, `sink=526`; `cloth_xpbd_predict` `10/0` + `cloth_xpbd_solve_constraints` `5/0` + `cloth_solve_one_constraint` `6/0` proved) |
| `CollisionWorld3D` (`trace_ray`/`trace_hull`/mover) | 256 rotated static + 32 dynamic colliders (`2,000` distinct multi-angle rays BVH vs brute + `500` distinct capsule `trace_hull` + `200` `move_and_slide_capsule`, warmed, parity asserted) | **1.971 ms** | **11.10× speedup** vs. brute `21.879 ms` (`655/655` exact hit parity; `hull500=3.043 ms (372/500)` — **`58.08×` faster** than M47 `176.747 ms` via exact `f64` GJK-Raycast, `mover200=1.519 ms` = `7.60 µs`/step, `sink=4,013`; `collision3d_bvh_ray_candidates` `16/0`, `collision3d_bvh_aabb_candidates` `16/0`, `collision3d_sap_pair_candidates` `9/0` proved) |
| `CollisionWorld2D` (`trace_ray`/`trace_hull`/mover) | 256 static (Circle/OBB/Capsule/ConvexPoly + `Chain2D` + `TileGrid2D`) + 32 dynamic (`2,000` distinct multi-angle rays hitting `TileGrid2D` BVH vs brute + `500` distinct `trace_hull` + `500` `move_and_slide`, warmed, parity asserted) | **1.201 ms** | **28.02× speedup** vs. brute `33.653 ms` (`902/902` exact hit parity; `hull500=0.615 ms (482/500)`, `mover500=0.711 ms` = `1.42 µs`/step, `sink=6,377`; `collision2d_bvh_ray_candidates` `16/0`, `collision2d_bvh_aabb_candidates` `16/0`, `collision2d_sap_pair_candidates` `9/0` proved) |
| `world_synergy_3d_64x100` (M51 unified world) | 64 staggered mixed dynamic bodies + 4 joints (`step_with_collision` vs floor/close wood & ice pillars/ramp/adjacent ridged heightfield/live trigger crossings) + `CharacterState3D.step_in_world` + `ParticleEmitter3D.update_in_world` + `Cloth3D.step_in_world` + `spawn_decal_from_trace3d` × 100 (10-step warmup) | **97.837 ms** | **`0.978 ms` / frame** (`body_c=10,474`, `world_c=5,859`, `sensor_ev=14`, `sink=869`; `world3d_count_body_contacts` `15/0` proved) |
| `agx_tonemap_256x256_50` (M56 CPU fallback) | 256×256 linear HDR `RGBA` → `RGBA8` AgX filmic tonemapping (`log2` + 6-deg poly + 6× `pow`/px) × 50 frames | **442.282 ms** | **`8.85 ms` / frame** CPU fallback (`sink=8,450`; GPU runs in hardware shader; `agx_tonemap_buffer` `18/0` proved, `@budget(max_heap_allocs: 0)`) |
| `pbr_ggx_fog_4096_100` (M57 CPU GGX + fog) | 4,096 verts × 100 passes (`Cook-Torrance GGX` + clearcoat + wrap-SSS + distance/height fog) | **20.432 ms** | **`204.3 µs` / pass** (`sink=1,719`; `eval_pbr_ggx_fog_batch` `12/0` proved, `@budget(max_heap_allocs: 0)`) |
| `ui_studio_virtual_list_100k_1000` (M58 Studio UI) | 100,000-row virtual range + visible `Rect` batch (`25,000` rects built across `1,000` passes) | **0.015 ms** | **`14.8 ns` / pass** (`0.01475 ms`, `sink=520,000`; `ui_compute_virtual_row_rects` `5/0` proved, `@budget(max_heap_allocs: 0)`) |

### Retained 3D GPU Meshes (`FLETCH_BENCH_GPUMESH=1`, Apple M1 Metal `--release`)

| Workload | Scene | `stream` (ms) | `retained` (ms) | FPS | Speedup / Note |
|---|---|---:|---:|---:|---|
| `gpumesh_307k` (M55 unbiased) | `100×` `2,560`-tri torus static color + `20×` shadow pass (`256,000` static + `51,200` shadow = `307,200` tris/frame, `800×600`, both paths 3-slot warmed, 30 frames) | 1.367 ms | **1.176 ms** | **850** | **`1.16×` faster** (`stream_ck == ret_ck == 15187576802535352865`, `!last_frame_failed()`; `validate_gpu_mesh_indices` `3/0` proved) |

## 3. Wasm32 Release ThinLTO (`--release --opt z`)

| Artifact | Raw Size | Gzip (`-9`) | Wasm Imports | Live Chrome 159 Audio / Render Check |
|---|---:|---:|---:|---|
| `collision_arena_web.wasm` | **910,509 B** *(`v0.1.0-beta.11` Linux `clang 18`, `+0 B` parity)* | `361,080 B` | **0** | Node `sleepAfter30=4/21`, `audio_peak=0.238`, `stable30=ok` |
| `terra_bot_web.wasm` | **761,355 B** *(`v0.1.0-beta.11` Linux `clang 18`, `+0 B` parity)* | `298,294 B` | **0** | Node `stable30=ok`, `audio_peak=0.170`, `max_jump=0.0073` |
| `nebula_drift_web.wasm` | **299,111 B** *(`v0.1.0-beta.11` Linux `clang 18`, `+0 B` parity)* | `114,868 B` | **0** | Node `stable30=ok`, `audio_peak=0.200` |
| `fletch_web.wasm` | **1,362,657 B** *(`v0.1.0-beta.11` Linux `clang 18`, `+0 B` parity)* | `476,986 B` | **0** | Node `m85=ok`, `showcase=ok`, `helpers=ok` |
| `bridge.mjs` *(shared JS host)* | **357,495 B** | `72,246 B` | — | WebGPU + WebGL2 + Canvas2D + input/audio host |
| `audio_worklet.js` *(shared JS worklet)* | **2,742 B** | `871 B` | — | `1024`-frame low-water AudioWorklet ring |

**Total web payload (`.wasm` + `bridge.mjs` + `audio_worklet.js`, shared JS host = `360,237 B` raw / `73,117 B` gz):** Nebula Drift **`659,348 B` raw / `187,985 B` gz**, Terra Bot **`1,121,592 B` / `371,411 B` gz**, Collision Arena **`1,270,746 B` / `434,197 B` gz**, Celestial Observatory **`1,722,894 B` / `550,103 B` gz**.

### Steady-State Cached + Instanced Wasm32 Frame Timing (`1280×720`, Node V8, 5 warmup + 50 frames)

| Demo | Pre-Cache Baseline | `v0.1.0-beta.8` Median (Avg) | CPU FPS | Speedup | Texture Upload / Frame | Geometry Reduction |
|---|---:|---:|---:|---:|---:|---|
| `nebula_drift_web` | `11.26 ms` (`432 KiB/f`) | **`0.75 ms`** (`1.32 ms`) | **1,333** | **`15.0×`** | **`0 B`** (`6` cached) | `v3` `16,768 → 4,309` (`-74%`), `d3x` `74 → 21` (`-72%`), `inst=153` |
| `collision_arena_web` | `11.92 ms` (`640 KiB/f`) | **`1.55 ms`** (`1.94 ms`) | **643** | **`7.7×`** | **`0 B`** (`11` cached) | `v3` `23,881 → 9,162` (`-62%`), `d3x` `68 → 34` (`-50%`), `inst=151` |
| `terra_bot_web` | `10.58 ms` (`577 KiB/f`) | **`3.03 ms`** (`3.79 ms`) | **330** | **`3.5×`** | **`0 B`** (`10` cached) | `inst=76` + smooth `576`-vert shared alpine ring |
| `fletch_web` showcase | *(no baseline)* | **`3.10 ms`** (`3.85 ms`) | **323** | — | **`0 B`** (`6` cached) | `v3=13,883`, `d3x=31`, `inst=90` (incl. 3 live WGSL `Shader3D`) |

- *Historical reference (M24B Wasm32 frame timing, Node `v26.13.1`, 100 warmed frames at `640×480`, `GpuPassCanvas` + `export_m15_ext`):* `1.142 ms/frame` (`53,248 B` uploaded = `bg_tex` + `canyon_tex` only).

## 4. Static Loop & Bounds Proofs (`blood profile <fn> --prove`)

Blood's `--prove` pass is intraprocedural per function (`BirCfg`). Below are BOTH the outer driver harness proofs AND the real underlying engine kernel proofs verified at M83 / `v0.1.0-beta.5` (**`67/67` heavy kernels at `0 checked`**, strictly enforced across `linux`, `macos`, and `windows` CI via anchored regex `'(^|[^0-9])0 checked([^0-9]|$)'`).

### True Engine Kernels

| Kernel Function | Result | Checks |
|---|---|---:|
| `fletch.ParticleEmitter2D.update` | **`100.0%` loop-proved** | `9 proved, 0 checked` |
| `fletch.skin_mesh_into` | **`100.0%` loop-proved** | `30 proved, 0 checked` |
| `fletch.cull_boxes` | **`100.0%` loop-proved** | `5 proved, 0 checked` |
| `fletch.blend_morph_targets_into` | **`100.0%` loop-proved** | `12 proved, 0 checked` |
| `fletch.Bvh3D.raycast` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `fletch.GridAStar.find_path` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `fletch.PhysicsWorld2D.step` | **`100.0%` loop-proved** | `3 proved, 0 checked` |
| `fletch.PhysicsWorld2D.step_broadphase` | **`100.0%` loop-proved** | `13 proved, 0 checked` |
| `fletch.physics2d_integrate` | **`100.0%` loop-proved** | `11 proved, 0 checked` |
| `fletch.physics2d_solve_and_correct` | **`100.0%` loop-proved** | `13 proved, 0 checked` |
| `fletch.physics2d_narrowphase_brute` | **`100.0%` loop-proved** | `6 proved, 0 checked` |
| `fletch.SpatialGrid2D.rebuild` | **`100.0%` loop-proved** | `58 proved, 0 checked` |
| `fletch.SpatialGrid2D.query_pairs` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `fletch.SpatialGrid2D.query_active_pairs` | **`100.0%` loop-proved** | `40 proved, 0 checked` |
| `fletch.SpatialGrid2D.query_aabb` | **`100.0%` loop-proved** *(M28A)* | `25 proved, 0 checked` |
| `fletch.SpatialGrid2D.query_radius` | **`100.0%` loop-proved** *(M28A)* | `25 proved, 0 checked` |
| `fletch.step_sprite_animators` | **`100.0%` loop-proved** | `5 proved, 0 checked` |
| `fletch.TransformGraph3D.update_world_transforms` | **`100.0%` loop-proved** *(M28A)* | `27 proved, 0 checked` |
| `fletch.FlowField2D.build_from_goals` | **`100.0%` loop-proved** *(M28A)* | `122 proved, 0 checked` |
| `fletch.step_flock_2d` | **`100.0%` loop-proved** *(M28A)* | `22 proved, 0 checked` |
| `fletch.physics2d_solve_joints` | **`100.0%` loop-proved** *(M28A)* | `17 proved, 0 checked` |
| `fletch.terrain_build_grid_into` | **`100.0%` loop-proved** *(M30A)* | `70 proved, 0 checked` |
| `fletch.cull_terrain_chunks` | **`100.0%` loop-proved** *(M30B CI)* | `5 proved, 0 checked` |
| `fletch.solve_fabrik_3d` | **`100.0%` loop-proved** *(M30A)* | `67 proved, 0 checked` |
| `fletch.trail2d_build_mesh_into` | **`100.0%` loop-proved** *(M30A)* | `66 proved, 0 checked` |
| `fletch.ribbon3d_build_mesh_into` | **`100.0%` loop-proved** *(M30A)* | `50 proved, 0 checked` |
| `fletch.terrain_collide_capsule_cells` | **`100.0%` loop-proved** *(M36A)* | `43 proved, 0 checked` |
| `fletch.gen_prop_scatter` | **`100.0%` loop-proved** *(M36A)* | `8 proved, 0 checked` |
| `fletch.decal_build_terrain_mesh_into` | **`100.0%` loop-proved** *(M36A)* | `76 proved, 0 checked` |
| `fletch.physics3d_integrate` | **`100.0%` loop-proved** *(M38A)* | `35 proved, 0 checked` |
| `fletch.physics3d_sap_pairs` | **`100.0%` loop-proved** *(M45)* | `43 proved, 0 checked` |
| `fletch.physics3d_solve_contacts` | **`100.0%` loop-proved** *(M38A)* | `72 proved, 0 checked` |
| `fletch.physics3d_solve_joints` | **`100.0%` loop-proved** *(M40A)* | `10 proved, 0 checked` |
| `fletch.solve_single_joint_vel` | **fully proved** *(M40A)* | `28 proved, 0 checked` |
| `fletch.project_single_joint_pos` | **fully proved** *(M40A)* | `18 proved, 0 checked` |
| `fletch.blend_skeleton_poses_into` | **`100.0%` loop-proved** *(M39)* | `17 proved, 0 checked` |
| `fletch.lod_accumulate_quadrics` | **`100.0%` loop-proved** *(M41)* | `19 proved, 0 checked` |
| `fletch.nav3d_compute_poly_bounds` | **`100.0%` loop-proved** *(M43)* | `11 proved, 0 checked` |
| `fletch.cloth_xpbd_predict` | **`100.0%` loop-proved** *(M44A)* | `10 proved, 0 checked` |
| `fletch.cloth_xpbd_solve_constraints` | **`100.0%` loop-proved** *(M44A)* | `5 proved, 0 checked` |
| `fletch.cloth_solve_one_constraint` | **fully proved** *(M44A)* | `6 proved, 0 checked` |
| `fletch.gjk3d_support_index` | **`100.0%` loop-proved** *(M46)* | `4 proved, 0 checked` |
| `fletch.convex_hull_world_aabb` | **`100.0%` loop-proved** *(M46, build-time + `query_aabb`)* | `11 proved, 0 checked` |
| `fletch.epa_find_closest_face` | **`100.0%` loop-proved** *(M46)* | `5 proved, 0 checked` |
| `fletch.epa_vis_has_edge` | **`100.0%` loop-proved** *(M46)* | `3 proved, 0 checked` |
| `fletch.collision3d_bvh_ray_candidates` | **`100.0%` loop-proved** *(M49A)* | `16 proved, 0 checked` |
| `fletch.collision3d_bvh_aabb_candidates` | **`100.0%` loop-proved** *(M49A)* | `16 proved, 0 checked` |
| `fletch.collision3d_sap_pair_candidates` | **`100.0%` loop-proved** *(M49A)* | `9 proved, 0 checked` |
| `fletch.collision2d_bvh_ray_candidates` | **`100.0%` loop-proved** *(M49B)* | `16 proved, 0 checked` |
| `fletch.collision2d_bvh_aabb_candidates` | **`100.0%` loop-proved** *(M49B)* | `16 proved, 0 checked` |
| `fletch.collision2d_sap_pair_candidates` | **`100.0%` loop-proved** *(M49B)* | `9 proved, 0 checked` |
| `fletch.world3d_count_body_contacts` | **`100.0%` loop-proved** *(M50)* | `15 proved, 0 checked` |
| `fletch.validate_gpu_mesh_indices` | **`100.0%` loop-proved** *(M54)* | `3 proved, 0 checked` |
| `fletch.agx_tonemap_buffer` | **`100.0%` loop-proved** *(M56)* | `18 proved, 0 checked` |
| `fletch.eval_pbr_ggx_fog_batch` | **`100.0%` loop-proved** *(M57)* | `12 proved, 0 checked` |
| `fletch.ui_compute_virtual_row_rects` | **`100.0%` loop-proved** *(M58)* | `5 proved, 0 checked` |
| `fletch.meshopt_reconstruct_vertex_plane` | **`100.0%` loop-proved** *(M59)* | `8 proved, 0 checked` |
| `fletch.srgb_rgba8_to_linear_batch` | **`100.0%` loop-proved** *(M60)* | `18 proved, 0 checked` |
| `fletch.audio_apply_bus_gain_ramp_stereo` | **`100.0%` loop-proved** *(M62)* | `9 proved, 0 checked` |
| `fletch.fb_blend_span_alpha_simd` | **`100.0%` loop-proved** *(M75)* | `45 proved, 0 checked` |
| `fletch.audio_mix_accumulate_simd` | **`100.0%` loop-proved** *(M75)* | `9 proved, 0 checked` |
| `fletch.glyph_scanline_accumulate_band` | **`100.0%` loop-proved** *(M76)* | `4 proved, 0 checked` |
| `fletch.path2d_tessellate_stroke_quads` | **`100.0%` loop-proved** *(M77)* | `25 proved, 0 checked` |
| `fletch.collision3d_dyn_bvh_aabb_candidates` | **`100.0%` loop-proved** *(M80/M83)* | `13 proved, 0 checked` |
| `fletch.wide_support_x8` | **`100.0%` loop-proved** *(M81/M83)* | `13 proved, 0 checked` |
| `fletch.physics3d_recycle_contacts_x8` | **`100.0%` loop-proved** *(M82/M83)* | `43 proved, 0 checked` |
| `fletch.physics3d_solve_contacts_wide_tgs` | **`100.0%` loop-proved** *(M82/M83)* | `51 proved, 0 checked` |
| `fletch.SpringVec3.step` | branch-free scalar | `0 proved, 0 checked` |
| `fletch.compute_spatial_params` | branch-free scalar | `0 proved, 0 checked` |

### Driver Harness Wrappers

| Entry Point | Result | Proved Checks |
|---|---|---:|
| `fletch.bvh_raycast_hot_bench` | `100.0%` loop-proved | `2 proved, 0 checked` |
| `fletch.particles_update_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `fletch.skin_mesh_hot_bench` | `100.0%` loop-proved | `5 proved, 0 checked` |
| `fletch.spatial_mix_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `fletch.morph_mesh_hot_bench` | `100.0%` loop-proved | `6 proved, 0 checked` |
| `fletch.frustum_cull_hot_bench` | `100.0%` loop-proved | `4 proved, 0 checked` |
| `fletch.tween_spring_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `fletch.astar_hot_bench` | `100.0%` loop-proved | `2 proved, 0 checked` |

## Reproducible Commands

```bash
export PATH="$HOME/.blood/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:/opt/homebrew/bin:$PATH"
blood build showcase.main --release -o /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=50000 /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=100000 /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=250000 /tmp/showcase_rel
FLETCH_BENCH_ENGINE=1 /tmp/showcase_rel
FLETCH_BENCH_GPUMESH=1 /tmp/showcase_rel

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build fletch_web_demo.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/fletch_web-optz.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build nebula_drift_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/nebula_drift_web-optz.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build terra_bot_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/terra_bot_web-optz.wasm
node pkg/fletch_web/web/verify.mjs /tmp/fletch_web-optz.wasm --nebula /tmp/nebula_drift_web-optz.wasm --terra /tmp/terra_bot_web-optz.wasm
node pkg/fletch_web/web/verify_browser.mjs /tmp/fletch_web-optz.wasm --nebula /tmp/nebula_drift_web-optz.wasm --terra /tmp/terra_bot_web-optz.wasm /tmp

blood profile fletch.Bvh3D.raycast --prove
blood profile fletch.ParticleEmitter2D.update --prove
blood profile fletch.skin_mesh_into --prove
blood profile fletch.blend_morph_targets_into --prove
blood profile fletch.cull_boxes --prove
blood profile fletch.GridAStar.find_path --prove
blood profile fletch.PhysicsWorld2D.step --prove
blood profile fletch.PhysicsWorld2D.step_broadphase --prove
blood profile fletch.physics2d_integrate --prove
blood profile fletch.physics2d_solve_and_correct --prove
blood profile fletch.physics2d_narrowphase_brute --prove
blood profile fletch.SpatialGrid2D.rebuild --prove
blood profile fletch.SpatialGrid2D.query_pairs --prove
blood profile fletch.SpatialGrid2D.query_active_pairs --prove
blood profile fletch.SpatialGrid2D.query_aabb --prove
blood profile fletch.SpatialGrid2D.query_radius --prove
blood profile fletch.step_sprite_animators --prove
blood profile fletch.TransformGraph3D.update_world_transforms --prove
blood profile fletch.FlowField2D.build_from_goals --prove
blood profile fletch.step_flock_2d --prove
blood profile fletch.physics2d_solve_joints --prove
blood profile fletch.terrain_build_grid_into --prove
blood profile fletch.cull_terrain_chunks --prove
blood profile fletch.solve_fabrik_3d --prove
blood profile fletch.trail2d_build_mesh_into --prove
blood profile fletch.ribbon3d_build_mesh_into --prove
blood profile fletch.terrain_collide_capsule_cells --prove
blood profile fletch.gen_prop_scatter --prove
blood profile fletch.decal_build_terrain_mesh_into --prove
blood profile fletch.physics3d_integrate --prove
blood profile fletch.physics3d_sap_pairs --prove
blood profile fletch.physics3d_solve_contacts --prove
blood profile fletch.physics3d_solve_joints --prove
blood profile fletch.solve_single_joint_vel --prove
blood profile fletch.project_single_joint_pos --prove
blood profile fletch.blend_skeleton_poses_into --prove
blood profile fletch.lod_accumulate_quadrics --prove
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
```

## 6. M75–M77 Portable SIMD, Blur, PNG, Analytic Glyph & `Path2D` Kernels (`--release`)

Measured on `2026-12-26` (Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P 4 vCPU, 15 GiB RAM, `blood 0.0.22` `--release` with printed checksum sink `sink=137806` and pre-timing warmups).

| Kernel | Workload | Total Time | Per Op / Throughput |
|---|---|---:|---|
| `Framebuffer.clear` (SIMD) | `800×600` RGBA8 × `50` | `1.806 ms` | **`0.036 ms`** / frame (`53.1 GB/s`) |
| `Framebuffer.fill_rect` (SIMD `.Alpha`) | `640×480`, `a=160` × `50` | `2.550 ms` | **`0.051 ms`** / rect (`6.02 Gpx/s`) |
| `Framebuffer.blit_image` (SIMD tinted `.Alpha`) | `256×256` × `50` | `1.331 ms` | **`0.027 ms`** / sprite (`2.46 Gpx/s`) |
| `image_blur_gaussian_into` (`sigma=1.8`) | `256×256` patterned RGBA8 × `10` | `27.100 ms` | `2.710 ms` / image (separable Gaussian) |
| `image_blur_gaussian_into` (`sigma=8.0`) | `256×256` patterned RGBA8 × `10` | `5.679 ms` | **`0.568 ms`** / image (`simd<u32,4>` triple-box, **4.77× faster** than `sigma=1.8`) |
| `image_blur_gaussian_into` (`sigma=32.0`) | `256×256` patterned RGBA8 × `10` | `5.811 ms` | **`0.581 ms`** / image (`O(1)` radius; `+2.3%` for 4× wider blur) |
| `PngEncoder.encode_rgba_into` (level `1`) | `512×512` patterned RGBA8 (`36,440 B`) × `10` | `9.382 ms` | **`0.938 ms`** / PNG (`279 MPix/s`, zero scratch realloc) |
| `PngEncoder.encode_rgba_into` (level `6`) | `512×512` patterned RGBA8 (`36,440 B`) × `10` | `26.140 ms` | **`2.614 ms`** / PNG |
| `audio_mix_accumulate_simd` | `96,000` f32 (`1.0 s` 48 kHz stereo) × `200` | `2.110 ms` | **`0.0105 ms`** (`94,800×` realtime; finite+denormal flush) |
| `audio_clamp_stereo_simd` | `96,000` f32 × `200` | `1.689 ms` | **`0.0084 ms`** (`118,400×` realtime) |
| `glyph_scanline_accumulate_band` | `200,000` exact diagonal bands (`64`-px row) | `14.782 ms` | **`73.9 ns`** / band (`--prove` `0 checked`) |
| `path2d_tessellate_fill_into` (warm scratch) | Rounded rect (`108×108`, `r=24`) × `50` | `0.299 ms` | **`5.97 µs`** / shape (`NonZero` slabs) |
| `path2d_tessellate_stroke_into` (warm scratch) | Rounded rect (`w=6`, round cap/join) × `50` | `0.202 ms` | **`4.03 µs`** / shape |
| `Framebuffer.fill_path_aa` (warm scratch) | Rounded rect `128×128` analytic AA × `20` | `1.156 ms` | **`57.8 µs`** / shape |

New strict `--prove` kernels (`63/63` total, `0 checked`): `fletch.fb_blend_span_alpha_simd`, `fletch.audio_mix_accumulate_simd`, `fletch.glyph_scanline_accumulate_band`, `fletch.path2d_tessellate_stroke_quads`.

## 7. M80–M83 3D Collision, Ghost-Edge, SIMD Hull SAT, CCD, Sleep & Wide TGS (`--release`)

Measured on `2026-12-26` (Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P 4 vCPU, 15 GiB RAM, `blood 0.0.22` `--release` with printed checksum sinks and pre-timing warmups; `sink=6343009` on kernel/pile run, `sink=981959` on resting-grid/sleep run).

| Workload | Configuration | Active / Baseline | New / Sleeping | Ratio / Result |
|---|---|---:|---:|---|
| `wide_support_x8` vs `gjk3d_support_index` | `64`-vertex hull × `100,000` calls | `7.460 ms` | **`1.283 ms`** | **`5.82×` faster** |
| `gjk_collide_hulls_sat` vs `gjk_collide_hulls` | `50,000` separated near-pairs | `45.112 ms` | **`2.211 ms`** | **`20.41×` faster** |
| `collision3d_dyn_bvh_aabb_candidates` vs linear scan | `512` dynamic boxes × `10,000` queries | `1.751 ms` | **`0.980 ms`** | **`1.79×` faster** |
| `TriMesh` ghost-free sliding | Sphere at `10 m/s` across `20` flat triangles (`120` steps) | — | `x=20.000 m`, `vx=10.000`, `vy=0.0` | **`100.00%` velocity retained** |
| Bullet CCD thin-wall stop | `100` trials, `240 m/s` sphere vs `0.05 m` wall | — | `100/100` stopped | **Zero tunneling** |
| Mixed pile (`128` bodies, `8` iters) | SI vs colored wide SIMD TGS (active) | `0.818 ms/step` | `0.999 ms/step` | Sequential post-normal friction |
| Mixed pile (`256` bodies, `8` iters) | SI vs colored wide SIMD TGS (active) | `1.179 ms/step` | `1.399 ms/step` | Sequential post-normal friction |
| Mixed pile (`512` bodies, `8` iters) | SI vs colored wide SIMD TGS (active) | `1.388 ms/step` | `1.890 ms/step` | Sequential post-normal friction |
| `8×10` humanoid ragdolls (`80` limbs) | Active TGS vs sleep-enabled TGS (`180`-step warmup) | `0.544 ms/step` | `0.696 ms/step` *(0/80 settled)* | `0.54 ms` / step for 8 ragdolls |
| Resting grid (`128` boxes, TGS) | Active vs sleeping (`90`-step warmup) | `1.622 ms/step` | **`1.219 ms/step`** (`128/128` asleep) | **`1.33×` faster** |
| Resting grid (`256` boxes, TGS) | Active vs sleeping (`90`-step warmup) | `3.175 ms/step` | **`2.356 ms/step`** (`256/256` asleep) | **`1.35×` faster** |
| Resting grid (`512` boxes, TGS) | Active vs sleeping (`90`-step warmup) | `6.792 ms/step` | **`5.171 ms/step`** (`512/512` asleep) | **`1.31×` faster** |

*(Note: sleeping resting grids already skip integration completely and cut step time by ~1.31–1.35×; remaining per-step cost is narrowphase/solver still evaluating awake-free sleeping-vs-static contacts.)*

New strict `--prove` kernels (`67/67` total, `0 checked`): `fletch.collision3d_dyn_bvh_aabb_candidates`, `fletch.wide_support_x8`, `fletch.physics3d_recycle_contacts_x8`, `fletch.physics3d_solve_contacts_wide_tgs`.

## 8. M85–M86A Review #24 Remediation Micro-Benchmarks (`--release`)

Measured on `2026-12-27` (Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P 4 vCPU, 15 GiB RAM, `blood 0.0.22` `--release`, warmed with printed checksum sinks; note: `set_body_sleep_state` puts resting bodies straight to sleep prior to timing).

| Workload | Configuration | Total Time | Per-Op / Note |
|---|---|---:|---|
| Sleeping grid (`128` boxes, TGS) | `100` steps, `enable_sleep = true` | **`0.825 ms`** | **`8.25 µs/step`** (`contacts=0`) |
| Sleeping grid (`256` boxes, TGS) | `100` steps, `enable_sleep = true` | **`2.478 ms`** | **`24.78 µs/step`** (`contacts=0`) |
| Sleeping grid (`512` boxes, TGS) | `100` steps, `enable_sleep = true` | **`8.163 ms`** | **`81.63 µs/step`** (`contacts=0`) |
| `compute_mesh_tangents` | `1,617`-vert sphere × `50` builds | **`2.450 ms`** | **`49.0 µs/mesh`** (area-weighted, overflow-safe; `sink=80,850`) |
| `prefilter_env_equirect` | `128×64`, roughness `0.35`, `32` Fibonacci taps | **`458.297 ms`** | One-time bake (`px=32,768`, capped `<= 512`) |
| `agx_tonemap_buffer` | `256×256` linear HDR → `RGBA8` × `20` frames | **`766.628 ms`** | `38.33 ms/frame` CPU fallback (`sink=4,280`; GPU runs in shader) |

All `67/67` strict `--prove` kernels remain at **`0 checked`**.

## 9. M90 + Review #25 3D Physics, Sleep, Cloth3D & Snapshot Benchmarks (`--release`)

Measured on `2026-12-27` (Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P 4 vCPU, 15 GiB RAM, `blood 0.0.22` `--release`, warmed with `BENCH_SINK=335094`).

| Scenario | Configuration | Total Time | Per Step / Frame | Notes |
|---|---|---:|---:|---|
| `1_pile_512_mixed` | 512 spheres/boxes/capsules/hulls, 100 steps (30-step warm) | `131.833 ms` | **`1.318 ms/step`** | `120,291` contacts (`-30.3%` vs M83 `1.890 ms/step`) |
| `2_sleep_512` | 512 resting boxes, natural 180-step settle + 100 steps | **`0.0063 ms`** | **`63.5 ns/step`** | **`512/512` sleeping**, `contacts=0` (`world_all_asleep` fast-path) |
| `3_stack_256_4x4x16` | 16 towers × 16 boxes (`256` boxes), 100 steps (20-step warm) | `43.844 ms` | **`0.438 ms/step`** | `99,661` contacts |
| `4_ragdoll_8x10` | 8 humanoid ragdolls (`80` limbs, `72` joints), 100 steps (40-step warm) | `62.266 ms` | **`0.623 ms/step`** | `12,352` contacts, **`80/80` sleeping by frame 360** (vs `0/80` in M83) |
| `5_cloth_16x16_4x4` | `16×16` XPBD cloth (`4` substeps × `4` iters), dihedral bend + sphere, 100 frames | `35.216 ms` | **`0.352 ms/frame`** | **`2.35×` faster** than initial M90 (`0.828 ms/frame`) |
| `6_snapshot_128` | Capture + restore + FNV-1a checksum (`128` bodies), 100 round-trips | `5.028 ms` | **`0.050 ms/rt`** | Full `"FPS3"` validation incl. `contacts_buf` & joint accumulators |
| `7_parallel_8x16` | 8 separated 16-box stacks (`128` bodies), `step` vs zero-alloc `step_islands` | `22.461 / 33.428 ms` | **`0.225 / 0.334 ms/step`** | `50,116 / 50,064` contacts (`step_islands` runs inline on pure `caps: []`) |

**77/77 strict `--prove` kernels (`0 checked`)** across `linux`, `macos`, and `windows` CI (replaced `solve_single_joint_vel` with `fletch.solve_single_joint_vel_ex` `40/0`, added `physics3d_integrate_vel` `32/0`, `physics3d_integrate_pos` `13/0`, `cloth_xpbd_solve_dihedral_bend` `45/0`, `hull_clip_faces_into` `4/0`, `ContactManifoldCache3D.store_point` `38/0`, `ContactManifoldCache3D.lookup_point` `32/0`, plus M90A/B `QuadBvh3D`/`AoSoA`/`Cloth` kernels).

## 10. M91 2D Collision & Physics King Benchmarks (`--release`)

Measured on `2026-12-27` (Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P 4 vCPU, 15 GiB RAM, `blood 0.0.22` `--release`, warmed with `BENCH_SINK=117799`).

| Scenario | Configuration | Total Time | Per Step / Op | Notes |
|---|---|---:|---:|---|
| `1_active_512_tgs_vs_brute` | `512` dynamic boxes (`20`-step warm, `100` steps) | `23.860 ms` vs `148.646 ms` | **`0.239 ms/step`** vs `1.486 ms/step` | **`6.23×` faster** (`13,248` contacts, exact parity) |
| `2_sleep_1024` | `1,024` resting boxes (`34`-frame natural settle + `100` steps) | **`0.012 ms`** | **`121.48 ns/step`** | **`1,024/1,024` asleep**, `0` contacts |
| `3_chain_1000_aabb_10k` | `1,000`-seg `QuadBvh2D` vs linear scan (`10,000` AABB queries) | **`0.330 ms`** vs `3.260 ms` | **`33.0 ns/query`** | **`9.88×` faster** (`39,989` hits, exact parity) |
| `3b_chain_1000_ray_10k` | `1,000`-seg `QuadBvh2D` (`10,000` vertical ray queries) | **`0.361 ms`** | **`36.1 ns/query`** | `10,000` hits (axis-aligned `dx == 0`) |
| `4_char2d_10k` | `CharacterState2D.step` (`10,000` steps vs `TileGrid2D` + slope) | **`8.588 ms`** | **`0.859 µs/step`** | Zero-alloc plane-solving controller (`1.16M` steps/s) |
| `5_snap_128_rt100` | `PhysicsSnapshot2D` capture + zero-alloc restore (`128` bodies, `100` rt) | **`2.021 ms`** | **`20.21 µs/rt`** | Strict `"FPS2"` wire: **`15,621 B`**, `from_bytes` **`34.41 µs/decode`** |

**90/90 strict `--prove` kernels (`0 checked`)** across `linux`, `macos`, and `windows` CI (added 13 M91 2D kernels: `dyn_bvh2d_query_{aabb,ray}`, `quad_bvh2d_query_{aabb,ray}`, `ContactManifoldCache2D.{lookup,store}_point`, `physics2d_recycle_contacts_x8`, `physics2d_solve_aosoa_block_x8`, `physics2d_integrate_{vel,pos}`, `physics2d_solve_single_joint_vel`, `solve_planes_2d`, `clip_vector_2d`; standalone `physics2d_solve_joints` `17/0` and `physics2d_narrowphase_brute` `12/0` also verified).

## 11. M92 Shared Shims, Streaming Ogg, Voice Stealing & Vulkan 2D Ring Benchmarks (`--release`)

Measured on `2026-12-27` (Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P 4 vCPU, 15 GiB RAM, `blood 0.0.22` `--release`, warmed with `BENCH_SINK=6683820`).

| Scenario | Configuration | Total Time | Per Op / Footprint | Notes |
|---|---|---:|---:|---|
| `ogg_eager` vs `OggStream` | `8,820`-frame stereo fixture (`0.2 s` @ `44.1 kHz`) × `50` | `90.110 ms` vs `97.259 ms` | **`1.802 ms`** vs **`1.945 ms`** | Fixed **`32,768 B`** PCM frame buffer vs **`70,560 B`** eager (scales `O(1)` vs `~63.5 MB` for 3-min stereo) |
| `audio_select_steal_victim` | `64` voices × `200,000` selections | **`4.883 ms`** | **`24.4 ns/call`** | **`3 proved, 0 checked`** |
| `ogg_overlap_add_stereo` | `2,048`/`2,048` stereo overlap-add × `5,000` | **`0.588 ms`** | **`117.6 ns/call`** | **`39 proved, 0 checked`** |
| Vulkan 2D ring + readback | Lavapipe CPU Vulkan `320×240`, `500` quads/frame × `100` frames | **`30.161 ms`** | **`0.302 ms/frame`** | Zero-mutex 2D staging ring + 3-frame ring (incl. `offscreen_readback`) |

### Honest M90 Baseline Notes

Prior internal M90 3D targets missed on three workloads (to be re-evaluated head-to-head against native Box2D v3.1, Jolt 5.x, and Raylib binaries post-M92):
- `1_pile_512_mixed`: **`1.318 ms/step`** vs `0.55 ms` target
- `4_ragdoll_8x10`: **`0.623 ms/step`** vs `0.25 ms` target
- `5_cloth_16x16_4x4`: **`0.352 ms/frame`** vs `0.10 ms` target

**92/92 strict `--prove` kernels (`0 checked`)** across `linux`, `macos`, and `windows` CI (added `fletch.audio_select_steal_victim` `3/0` and `fletch.ogg_overlap_add_stereo` `39/0`).

## 12. Head-to-Head Local Benchmarks vs Box2D `v3.1.1`, Jolt Physics `v5.7.0` & Raylib `5.5` (Post-M92 Gate)

Measured on `2026-12-27` on the **exact same machine and ISA target** (no internal-only extrapolation):
- **Host:** Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P (4 vCPU, 15 GiB RAM)
- **Toolchain & ISA:** `Ubuntu clang 18.1.3` (`-O3 -march=x86-64-v3`, AVX2/FMA/F16C/BMI1/LZCNT, AVX-512 OFF) and `blood 0.0.22` (`--release`, default `x86-64-v3`)
- **Pinned sources (built strictly in `/tmp`, removed afterward):**
  - **Fletch:** `v0.1.0-beta.11` (`ad4e7bd34ff5a2dc4633be4164f4de18100427ab`), single-threaded
  - **Box2D:** `v3.1.1` (`8c661469c9507d3ad6fbd2fea3f1aa71669c2fe3`), `BOX2D_AVX2=ON`, `workerCount=1`, `subStepCount=4`
  - **Jolt Physics:** `v5.7.0` (`cf16769bb0ede9c45d57d06068ff0689e9702f5c`), CMake `Release` (`USE_AVX2=ON`, `USE_AVX512=OFF`, default `-DJPH_PROFILE_ENABLED` / `-DJPH_DEBUG_RENDERER`), `JobSystemSingleThreaded` (`1T`) and `JobSystemThreadPool(3)` (`4T`)
  - **Raylib:** `5.5` (`c1ab645ca298a2801097931d1079b10ff7eb9df8`), unmodified `CheckCollisionRecs`, `CheckCollisionCircleRec` (`src/rshapes.c`), `ImageClearBackground`, `ImageDrawRectangle`/`ImageDrawRectangleRec`/`ImageDrawPixel`/`GetPixelDataSize` (`src/rtextures.c`, RGBA8 path), plus a standalone C `Vertex2D` + `u32` index quad staging baseline
- **Methodology:** `1` warmup + `5` timed runs per workload; **median** reported with live checksum/hit/sleep sinks.

### Suite A — 2D Physics: Fletch `PhysicsWorld2D` / `CollisionWorld2D` vs Box2D `v3.1.1` (`1T`, `subStep=4`)

| Workload | Fletch `v0.1.0-beta.11` | Box2D `v3.1.1` (`1T`) | Ratio (`Fletch / Box2D`) | Parity / Notes |
|---|---:|---:|---:|---|
| `2D-1 pile_512` (`16×32` boxes, `120` steps) | `0.3183 ms/step` | **`0.1473 ms/step`** | `2.16×` slower | `512/512` awake in both (`sink` `7438655` vs `7261554`) |
| `2D-2 sleep_1024` (`1,024` resting, `1,000` steps) | **`76.3 ns/step`** | `335.7 ns/step` | **`4.40×` faster** | `1,024/1,024` asleep in both (`awake_dyn_count == 0` early-exit) |
| `2D-3 stack_10` (`10`-box tower, `180` steps) | `2.984 µs/step` | **`1.220 µs/step`** | `2.45×` slower | Top `(x, y)`: `(-0.0070, 9.4154)` vs `(0.0065, 9.4691)` |
| `2D-4a raycast_2000` (`Phys2D`, `256` boxes) | `1,444.1 µs` | **`482.1 µs`** | `3.00×` slower | Hits: `1,501` (incl. start overlap) vs `1,468` (Box2D ignores overlap) |
| `2D-4b raycast_2000` (`Coll2D` + `sync_broadphase`) | `673.7 µs` | **`482.1 µs`** | `1.40×` slower | Hits: `1,336` (`!start_solid`); `1,501 − 1,336 = 165` rays start inside boxes |

### Suite B — 3D Physics: Fletch `PhysicsWorld3D` / `CollisionWorld3D` vs Jolt Physics `v5.7.0`

| Workload | Fletch `v0.1.0-beta.11` (`1T`) | Jolt `v5.7.0` (`1T` / `4T`) | Ratio (`Fletch / Jolt 1T`) | Parity / Notes |
|---|---:|---:|---:|---|
| `3D-1a pile_256` (`8×4×8` boxes, `120` steps) | `0.1778 ms/step` (`4i`) / `0.1679` (`8i`) | **`0.0710 ms/step`** (`4v/2p`) / `0.0720` (`10v/2p`) | `2.50×` / `2.33×` slower | `0/256` awake at step `120` in both |
| `3D-1b pile_512` (`8×8×8` boxes, `120` steps) | `0.6978 ms/step` (`4i`) / `0.7475` (`8i`) | **`0.3720`** (`1T 4v/2p`) / **`0.3425`** (`1T 10v/2p`) / **`0.1677`** (`4T 10v/2p`) | `1.88×` / `2.04×` / `2.18×` slower (`4.16–4.46×` vs `4T`) | Awake at `120`: Fletch `512/512` vs Jolt `96/512` |
| `3D-2 sleep_512` (`512` resting, `1,000` steps) | **`2.443 ns/step`** | `247.6 ns/step` (`1T`) | **`101×` faster** | `512/512` asleep in both (`world_all_asleep` early-exit) |
| `3D-3 ragdoll_8x10` (`80` limbs, `72` joints, `180` steps) | `0.3461 ms/step` (`8i`) | **`0.1178 ms/step`** (`1T 10v/2p`) | `2.94×` slower | Asleep at `180`: Fletch `80/80` vs Jolt `10/80` |
| `3D-4a raycast_2000` (`Phys3D`, `256` boxes) | `209.5 µs` | **`180.7 µs`** | `1.16×` slower | **Exact parity:** `601/2,000` hits, `sink=282889` |
| `3D-4b raycast_2000` (`Coll3D` + `sync_broadphase`) | `728.6 µs` | **`180.7 µs`** | `4.03×` slower | `555/2,000` (`!start_solid`) |

*(Note: forgetting `CollisionWorld{2D,3D}.sync_broadphase()` after spawning static colliders forces `trace_ray` down the brute-force path: `18,526.6 µs` in 2D and `12,276.8 µs` in 3D.)*

### Suite C — 2D CPU Primitives: Fletch (Pure Blood) vs Raylib `5.5` (Clang 18 C)

| Workload | Fletch `v0.1.0-beta.11` | Raylib `5.5` / C Baseline | Ratio (`Fletch / C`) | Parity / Notes |
|---|---:|---:|---:|---|
| `RL-1 collision_100k` (`100k` rec-rec + `100k` circle-rec) | `933.6 µs` | **`842.2 µs`** | `1.11×` slower | **Exact parity:** `hits_rr=3798`, `hits_cr=5777` |
| `RL-2a image_800x600` (opaque clear + `600×400` rect) | `0.0446 ms/iter` | **`0.0270 ms/iter`** | `1.65×` slower | Matches Raylib `ImageDrawRectangleRec` overwrite semantics |
| `RL-2b image_800x600` (clear + `alpha=128` SIMD blend) | `0.0795 ms/iter` | N/A *(Raylib overwrites)* | — | Verified `sink=403` |
| `RL-3 batch_50k` (`50k` rotated/tinted quads × `100` f) | `0.5765 ms/frame` | **`0.1834 ms/frame`** *(C `Vertex2D`)* | `3.14×` slower | Checked bounds + `DrawCmd` coalescing + `Vec` push vs raw C loop |

### Honest Takeaways

- **Where Fletch is genuinely competitive:** `Phys3D` BVH raycasting (`1.16×` of Jolt `v5.7.0`, exact `601/2,000` hit parity), 2D shape collision checks (`1.11×` of Raylib `5.5` C, exact hit parity), `Coll2D` BVH raycasting (`1.40×` of Box2D `v3.1.1`), and `O(1)` sleeping-world early-exits (`76.3 ns/step` in 2D, `2.44 ns/step` in 3D).
- **Where mature C/C++ engines win decisively:** Box2D `v3.1.1` is **`2.16–2.45×` faster** on active 2D piles/stacks; Jolt `v5.7.0` is **`1.88–2.94×` faster single-threaded** (and **`4.16–4.46×` faster at `4T`**) on active 3D piles and ragdolls — even with Jolt's default `-DJPH_PROFILE_ENABLED` left on; raw Clang 18 C is **`1.65×` faster** on opaque CPU image fill and **`3.14×` faster** on unchecked `Vertex2D` quad staging.
- **Note on prior claims:** Older roadmap notes referencing "best collision engine in the market" or targets of `< 0.55 ms` / `< 0.25 ms` / `< 0.10 ms` are superseded by the measurements above. Physics feature expansion stays frozen; future optimization only happens when a real game workload requires it.
