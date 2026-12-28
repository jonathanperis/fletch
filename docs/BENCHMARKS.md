# Fletch Benchmarks

All benchmarks run with release optimization (`--release`, LLVM `-O3`, ThinLTO for Wasm32) and live printed checksum sinks so dead-code elimination cannot drop work.

## 1. Test Environments & Methodology

- **Linux CPU / Head-to-Head Host:** Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P (4 vCPU, 15 GiB RAM), `Ubuntu clang 18.1.3` (`-O3 -march=x86-64-v3`, AVX2/FMA/F16C, AVX-512 off), `blood 0.0.22 --release`.
- **macOS GPU Host:** Apple M1 (`arm64`, 8 cores, 16 GB RAM), Darwin `27.3.0`, Metal offscreen (`800×600`, zero-mutex 3-slot staging ring, all 3 slots warmed prior to timing, 20 timed iterations).
- **Methodology:** Head-to-head runs perform `1` warmup + `5` timed runs and report the **median**. External competitor binaries are pinned at exact commits and built from source on the same machine and ISA.

Pinned competitor baselines used in Section 2:
- **Box2D `v3.1.1`** (`8c661469c9507d3ad6fbd2fea3f1aa71669c2fe3`), `BOX2D_AVX2=ON`, `workerCount=1`, `subStepCount=4`.
- **Jolt Physics `v5.7.0`** (`cf16769bb0ede9c45d57d06068ff0689e9702f5c`), CMake `Release` (`USE_AVX2=ON`, `USE_AVX512=OFF`, default profiler/debug-renderer flags left on), `1T` and `4T`.
- **Raylib `5.5`** (`c1ab645ca298a2801097931d1079b10ff7eb9df8`), unmodified shape collision and RGBA8 image routines, plus a standalone C `Vertex2D` + `u32` quad staging baseline. *(Section 3 compares Metal BunnyMark against official Raylib `v6.2` numbers on Apple M1.)*

## 2. Head-to-Head vs Box2D, Jolt Physics & Raylib

Measured on AMD EPYC 9355P (`1T` for Fletch `v0.1.0-beta.11`). An updated matched-seed refresh (with Jolt profilers and asserts disabled and latest engine optimizations) is planned after the backend and batcher work completes.

### 2D Physics & Queries (`fletch_physics2d` vs Box2D `v3.1.1`)

| Workload | Fletch | Box2D `v3.1.1` (`1T`) | Ratio (`Fletch / Box2D`) | Notes |
|---|---:|---:|---:|---|
| `2D-1 pile_512` (`16×32` boxes, `120` steps) | `0.3183 ms/step` | **`0.1473 ms/step`** | `2.16×` slower | `512/512` awake in both |
| `2D-2 sleep_1024` (`1,024` resting, `1,000` steps) | **`76.3 ns/step`** | `335.7 ns/step` | **`4.40×` faster** | `1,024/1,024` asleep (`awake == 0` early-exit) |
| `2D-3 stack_10` (`10`-box tower, `180` steps) | `2.984 µs/step` | **`1.220 µs/step`** | `2.45×` slower | Comparable top settle height |
| `2D-4a raycast_2000` (`PhysicsWorld2D`, `256` boxes) | `1,444.1 µs` | **`482.1 µs`** | `3.00×` slower | Includes rays starting inside boxes |
| `2D-4b raycast_2000` (`CollisionWorld2D` BVH) | `673.7 µs` | **`482.1 µs`** | `1.40×` slower | `sync_broadphase()` active; `!start_solid` |

### 3D Physics & Queries (`fletch_physics3d` vs Jolt Physics `v5.7.0`)

| Workload | Fletch (`1T`) | Jolt `v5.7.0` (`1T` / `4T`) | Ratio (`Fletch / Jolt 1T`) | Notes |
|---|---:|---:|---:|---|
| `3D-1a pile_256` (`8×4×8` boxes, `120` steps) | `0.1778 ms` (`4i`) / `0.1679` (`8i`) | **`0.0710 ms`** (`4v/2p`) / `0.0720` (`10v/2p`) | `2.50×` / `2.33×` slower | `0/256` awake at step 120 in both |
| `3D-1b pile_512` (`8×8×8` boxes, `120` steps) | `0.6978 ms` (`4i`) / `0.7475` (`8i`) | **`0.3720`** (`1T 4v/2p`) / **`0.3425`** (`1T 10v/2p`) / **`0.1677`** (`4T`) | `1.88–2.18×` slower (`4.16–4.46×` vs `4T`) | Awake at 120: Fletch `512/512`, Jolt `96/512` |
| `3D-2 sleep_512` (`512` resting, `1,000` steps) | **`2.443 ns/step`** | `247.6 ns/step` (`1T`) | **`101×` faster** | `512/512` asleep (`world_all_asleep` early-exit) |
| `3D-3 ragdoll_8x10` (`80` limbs, `72` joints, `180` steps) | `0.3461 ms/step` (`8i`) | **`0.1178 ms/step`** (`1T 10v/2p`) | `2.94×` slower | Asleep at 180: Fletch `80/80`, Jolt `10/80` |
| `3D-4a raycast_2000` (`PhysicsWorld3D`, `256` boxes) | `209.5 µs` | **`180.7 µs`** | `1.16×` slower | Exact `601/2,000` hit parity (`sink=282889`) |
| `3D-4b raycast_2000` (`CollisionWorld3D` BVH) | `728.6 µs` | **`180.7 µs`** | `4.03×` slower | `555/2,000` (`!start_solid`) |

### 2D CPU Primitives (Pure Blood vs Raylib `5.5` C)

| Workload | Fletch | Raylib `5.5` / C | Ratio (`Fletch / C`) | Notes |
|---|---:|---:|---:|---|
| `RL-1 collision_100k` (`100k` rec-rec + `100k` circle-rec) | `933.6 µs` | **`842.2 µs`** | `1.11×` slower | Exact hit parity (`3798` / `5777`) |
| `RL-2a image_800x600` (opaque clear + `600×400` rect) | `0.0446 ms/iter` | **`0.0270 ms/iter`** | `1.65×` slower | Matches overwrite semantics |
| `RL-2b image_800x600` (clear + `alpha=128` SIMD blend) | `0.0795 ms/iter` | — | — | Raylib overwrites instead of blending |
| `RL-3 batch_50k` (`50k` rotated/tinted quads) | `0.5765 ms/frame` | **`0.1834 ms/frame`** *(C `Vertex2D`)* | `3.14×` slower | Checked bounds + `DrawCmd` coalescing |

**Summary:** Fletch is competitive with mature C/C++ libraries on BVH raycasts (`1.16×` of Jolt, `1.40×` of Box2D), 2D shape collision (`1.11×` of Raylib C), and sleeping-world early-exits. Mature C/C++ solvers remain `1.9–2.9×` faster single-threaded (and `4.2–4.5×` at `4T`) on active rigid-body piles and ragdolls, and unchecked C leads on raw CPU fills and quad staging.

## 3. GPU Throughput

### Metal 2D BunnyMark (Apple M1, `--release`, 3-slot warmed ring)

| Bunnies | Vertices | `step` | `per_quad` | `bulk` | `bulk` FPS | Raylib `v6.2` |
|---:|---:|---:|---:|---:|---:|---:|
| 50,000 | 200,000 | 0.138 ms | 2.733 ms | 2.199 ms | 454 | 4.49 ms (223 fps) |
| 100,000 | 400,000 | 0.299 ms | 4.664 ms | 4.048 ms | 247 | 7.64 ms (131 fps) |
| 250,000 | 1,000,000 | 0.832 ms | **10.702 ms** | **9.933 ms** | **100** | 16.86 ms (59 fps) |

### Retained 3D Static Mesh & Vulkan 2D Ring

| Workload | Host / Backend | Result | Notes |
|---|---|---|---|
| `gpumesh_307k` (`256k` static + `51.2k` shadow tris, `800×600`) | Apple M1 Metal `--release` | **`1.176 ms` (`850 fps`)** vs `1.367 ms` streaming | `1.16×` faster, matching checksums |
| Vulkan 2D ring + readback (`500` quads/frame, `320×240`) | Linux Lavapipe CPU Vulkan | **`0.302 ms/frame`** | Zero-mutex 2D staging ring + 3-frame ring |

## 4. Web Payload & Frame Times (`--release --opt z`, ThinLTO)

Always account for **total transfer** (`.wasm` plus shared modular JS host modules). Every `.wasm` artifact instantiates with **zero JS host imports** (`WebAssembly.instantiate(bytes, {})`).

| Artifact | Raw Bytes | Gzip (`-9`) | Imports | Notes |
|---|---:|---:|---:|---|
| `nebula_drift_web.wasm` | `300,976 B` | — | **0** | Playable 3D canyon flyer |
| `terra_bot_web.wasm` | `767,062 B` | — | **0** | Playable 3D sandbox |
| `collision_arena_web.wasm` | `916,269 B` | — | **0** | 4-scenario 3D physics & CCD showcase |
| `fletch_web.wasm` | `1,448,407 B` | — | **0** | PBR diorama + GPU skeletal skinning demo |
| `bridge.mjs` *(initial WebGPU host)* | `145,153 B` | `32,600 B` | — | Core WebGPU + input + audio host |
| `wgsl.mjs` *(initial WebGPU shaders)* | `52,771 B` | `11,703 B` | — | WGSL shader modules |
| `audio_worklet.js` *(initial audio)* | `3,695 B` | `1,058 B` | — | `1024`-frame low-water AudioWorklet ring |
| `webgl2.mjs` *(lazy fallback)* | `131,513 B` | `26,877 B` | — | Loaded only when WebGPU is unavailable |
| `demos.mjs` *(demo harness)* | `35,382 B` | `6,065 B` | — | Site demo switcher & UI glue |

**Shared initial WebGPU JS payload:** `201,619 B` raw / `45,361 B` gzip (excludes lazy `webgl2.mjs` and site-only `demos.mjs`). Exact live sizes are regenerated in `site/src/data/web-host-sizes.json` by `site/scripts/gen-api-docs.mjs`.

### Steady-State Wasm32 CPU Frame Timing (`1280×720`, Node V8, 5 warmup + 50 frames)

| Demo | Median (Avg) | CPU FPS | Steady-State Texture Upload |
|---|---:|---:|---:|
| `nebula_drift_web` | **`0.75 ms`** (`1.32 ms`) | `1,333` | `0 B/frame` (`6` cached) |
| `collision_arena_web` | **`1.55 ms`** (`1.94 ms`) | `643` | `0 B/frame` (`11` cached) |
| `terra_bot_web` | **`3.03 ms`** (`3.79 ms`) | `330` | `0 B/frame` (`10` cached) |
| `fletch_web` diorama | **`3.10 ms`** (`3.85 ms`) | `323` | `0 B/frame` (`6` cached) |

## 5. Pure-Blood Subsystem Microbenchmarks (`--release`)

### Physics (`fletch_physics2d`, `fletch_physics3d`)

| Workload | Host | Time | Note |
|---|---|---:|---|
| `PhysicsWorld2D.step_broadphase` (512 active TGS boxes) | EPYC 9355P | **`0.239 ms/step`** | `6.23×` vs brute (`13,248` contacts) |
| `PhysicsWorld2D` sleep (1,024 boxes) | EPYC 9355P | **`121.48 ns/step`** | `1,024/1,024` asleep by frame 34 |
| `PhysicsWorld2D` + 128 joints | Apple M1 | **`39.3 µs/step`** | Zero alloc |
| `PhysicsSnapshot2D` capture + restore (128 bodies) | EPYC 9355P | **`20.21 µs/rt`** | `"FPS2"` wire: `15,621 B` |
| `PhysicsWorld3D.step` (512 mixed pile) | EPYC 9355P | **`1.318 ms/step`** | `120,291` contacts |
| `PhysicsWorld3D` sleep (512 boxes) | EPYC 9355P | **`63.5 ns/step`** | `512/512` asleep (`0` contacts) |
| `PhysicsWorld3D` + 64 mixed joints | Apple M1 | **`123.0 µs/step`** | 8×8-link chains |
| `PhysicsWorld3D.step_on_terrain` (64 bodies) | Apple M1 | **`78.5 µs/step`** | Zero alloc |
| `PhysicsSnapshot3D` capture + restore (128 bodies) | EPYC 9355P | **`0.050 ms/rt`** | `"FPS3"` wire |
| `Ragdoll3D` (`8×10` humanoids = 80 limbs, 72 joints) | EPYC 9355P | **`0.623 ms/step`** | `80/80` asleep by frame 360 |
| `Cloth3D` (16×16 XPBD, dihedral bend) | EPYC 9355P | **`0.352 ms/frame`** | 8-wide SIMD colored solve |
| `world_synergy_3d_64x100` (unified world tick) | Apple M1 | **`0.978 ms/frame`** | Bodies, joints, mover, particles, cloth, decals |

### Collision (`fletch_physics2d`, `fletch_physics3d`)

| Workload | Host | Time | Note |
|---|---|---:|---|
| `CollisionWorld2D` (256 static + 32 dyn, 2k rays + hulls + movers) | Apple M1 | **`1.201 ms`** | `28.02×` vs brute (`902/902` parity) |
| `QuadBvh2D` (1,000-seg chain, 10k AABB / ray queries) | EPYC 9355P | **`33.0 / 36.1 ns/query`** | `9.88×` vs linear AABB scan |
| `CharacterState2D.step` (10k steps) | EPYC 9355P | **`0.859 µs/step`** | Zero alloc plane-solving mover |
| `CollisionWorld3D` (256 static + 32 dyn, 2k rays + hulls + movers) | Apple M1 | **`1.971 ms`** | `11.10×` vs brute (`hull500=3.043 ms`) |
| `wide_support_x8` (64-vert hull × 100k) | EPYC 9355P | **`1.283 ms`** | `5.82×` vs scalar support |
| `gjk_collide_hulls_sat` (50k separated near-pairs) | EPYC 9355P | **`2.211 ms`** | `20.41×` vs raw GJK+EPA |
| `DynamicBvh3D` AABB query (512 boxes × 10k) | EPYC 9355P | **`0.980 ms`** | `1.79×` vs linear scan |
| `TriMesh` ghost-free sliding (20 flat tris, `10 m/s`) | EPYC 9355P | `100.00%` vel retained | Zero seam snagging |
| Bullet CCD thin-wall stop (`240 m/s` vs `0.05 m`) | EPYC 9355P | `100/100` stopped | Zero tunneling |

### Rendering, Paths, Text & Animation (`fletch_2d`, `fletch_3d`)

| Workload | Host | Time | Note |
|---|---|---:|---|
| `Framebuffer.clear` (SIMD, `800×600`) | EPYC 9355P | **`0.036 ms/frame`** | `53.1 GB/s` |
| `Framebuffer.fill_rect` (SIMD alpha, `640×480`) | EPYC 9355P | **`0.051 ms/rect`** | `6.02 Gpx/s` |
| `Framebuffer.blit_image` (SIMD tinted alpha, `256×256`) | EPYC 9355P | **`0.027 ms/sprite`** | `2.46 Gpx/s` |
| `image_blur_gaussian_into` (`256×256`, `sigma=8 / 32`) | EPYC 9355P | **`0.568 / 0.581 ms`** | `O(1)` radius triple-box SIMD |
| `PngEncoder.encode_rgba_into` (`512×512`, level `1 / 6`) | EPYC 9355P | **`0.938 / 2.614 ms`** | `279 MPix/s` at level 1 |
| `path2d_tessellate_fill_into` / `stroke_into` (rounded rect) | EPYC 9355P | **`5.97 / 4.03 µs`** | Warm scratch, zero alloc |
| `Framebuffer.fill_path_aa` (`128×128` analytic AA) | EPYC 9355P | **`57.8 µs`** | Warm scratch |
| `glyph_scanline_accumulate_band` (200k bands) | EPYC 9355P | **`73.9 ns/band`** | Exact analytic coverage |
| `step_sprite_animators` (4,096 × 200) | Apple M1 | **`7.9 ns/animator`** | Intra-frame fast path |
| `ParticleEmitter2D / 3D.update` (4,096 cap) | Apple M1 | **`12.14 / 14.80 µs/tick`** | Zero alloc swap-remove |
| `ribbon3d_build_mesh_into` (128-pt ribbon) | Apple M1 | **`3.52 µs/rebuild`** | Zero alloc |
| `skin_mesh_into` (1,024 verts, 4-bone LBS) | Apple M1 | **`81.15 µs/mesh`** | Cofactor normals |
| `blend_morph_targets_into` (1,024 verts, 2 targets) | Apple M1 | **`10.21 µs/mesh`** | Zero alloc |
| `blend_skeleton_poses_into` (64-bone masked) | Apple M1 | **`5.29 µs/blend`** | `82.7 ns/bone` |
| `simplify_mesh_3d` (QEM LOD, 2,304 → 1,152 → 576) | Apple M1 | **`5.002 ms`** | Crack-free UV seams |
| `fletch_3d.cull_boxes` (10,000 AABBs) | Apple M1 | **`0.070 ms/pass`** | Gribb-Hartmann ZO `[0,1]` |
| `eval_pbr_ggx_fog_batch` (4,096 verts) | Apple M1 | **`204.3 µs/pass`** | CPU reference kernel |
| `agx_tonemap_buffer` (`256×256` HDR → RGBA8) | Apple M1 | **`8.85 ms/frame`** | CPU fallback (GPU runs in shader) |

### World, Terrain, Navigation & AI (`fletch_core`, `fletch_2d`, `fletch_3d`)

| Workload | Host | Time | Note |
|---|---|---:|---|
| `Bvh3D.raycast` (2,000 rays vs 2,304-tri torus) | Apple M1 | **`3.373 ms`** | `22.50×` vs brute (`75.870 ms`) |
| `TerrainField.raycast` (8,192 tris, 2k DDA rays) | Apple M1 | **`337 ns/ray`** | `2,000/2,000` hits |
| `CharacterState3D.step_on_terrain` (2k steps) | Apple M1 | **`1.72 µs/step`** | Direct heightfield |
| `gen_prop_scatter` (128 props) | Apple M1 | **`51.2 µs/rebuild`** | Slope/spacing filtered |
| `decal_build_terrain_mesh_into` (64 decals) | Apple M1 | **`45.4 µs/rebuild`** | Zero alloc |
| `solve_fabrik_3d` (4-bone chain) | Apple M1 | **`243 ns/solve`** | Warm-started |
| `TransformGraph3D.update_world_transforms` (4,096 nodes) | Apple M1 | **`47.1 ns/node`** | Dirty-pruned hierarchy |
| `TileMap2D.move_and_slide` (100k moves) | Apple M1 | **`17.7 ns/move`** | Swept AABB |
| `GridAStar.find_path` (64×64 maze) | Apple M1 | **`0.163 ms/search`** | Indexed binary min-heap |
| `FlowField2D.build_from_goals` (64×64 maze) | Apple M1 | **`60.5 µs/rebuild`** | `2.70×` faster than single A* |
| `step_flock_2d` (512 boids) | Apple M1 | **`187.9 µs/tick`** | Spatial grid + flow field |
| `NavMesh3D` (`NavQuery3D.find_path_into`, 932 polys) | Apple M1 | **`23.9 µs/query`** | Zero alloc A* + SSFA funnel |

### Audio, Replays & UI (`fletch_audio`, `fletch_core`, `fletch_ui`)

| Workload | Host | Time | Note |
|---|---|---:|---|
| `Mixer.render_interleaved` (8×3D + QOA, `48,128` frames) | Apple M1 | **`1.972 ms`** | `508.5×` realtime |
| `Mixer` (`Reverb` + `Chorus` + `SoftClip`, `48,128` frames) | Apple M1 | **`4.023 ms`** | `249.3×` realtime |
| `audio_mix_accumulate_simd` (`96,000` f32) | EPYC 9355P | **`0.0105 ms`** | `94,800×` realtime |
| `audio_select_steal_victim` (64 voices) | EPYC 9355P | **`24.4 ns/call`** | Constant-bound scan |
| `ogg_overlap_add_stereo` (`2,048` frames) | EPYC 9355P | **`117.6 ns/call`** | Guarded overlap-add |
| `OggStream` vs eager decode (`8,820` frames) | EPYC 9355P | `1.945` vs `1.802 ms` | Fixed **`32,768 B`** buffer vs `70,560 B` |
| `InputReplay.to_bytes` / `from_bytes` (1,000 frames) | Apple M1 | **`0.012 / 0.013 ms`** | `"FRPL"` v1 (`44,020 B`) |
| `ui_studio_virtual_list_100k_1000` (100k rows) | Apple M1 | **`14.8 ns/pass`** | Zero alloc visible range |

## 6. Static Loop & Bounds Proofs (`--prove`)

Fletch maintains a canonical list of `92` hot-loop kernels in [ci/prove_kernels.txt](../ci/prove_kernels.txt). Linux, macOS, and Windows CI execute `blood profile <fn> --prove` standalone on every entry and assert `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`).

Run the entire suite locally via:

```sh
export PATH="$HOME/.blood/bin:$PATH"
bash scripts/verify_prove_kernels.sh
```

## 7. How to Reproduce

```sh
export PATH="$HOME/.blood/bin:$PATH"

# Native GPU & subsystem harnesses
blood build showcase.main --release -o /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=50000 /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=100000 /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=250000 /tmp/showcase_rel
FLETCH_BENCH_ENGINE=1 /tmp/showcase_rel
FLETCH_BENCH_GPUMESH=1 /tmp/showcase_rel
rm -f /tmp/showcase_rel

# Wasm32 zero-import builds & Node/browser verification
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build fletch_web_demo.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/fletch_web.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build nebula_drift_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/nebula_drift_web.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build terra_bot_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/terra_bot_web.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build collision_arena_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/collision_arena_web.wasm

node pkg/fletch_web/web/verify.mjs /tmp/fletch_web.wasm \
  --nebula /tmp/nebula_drift_web.wasm \
  --terra /tmp/terra_bot_web.wasm \
  --arena /tmp/collision_arena_web.wasm
```
