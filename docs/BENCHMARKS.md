# Fletch Benchmarks

All benchmarks run with release optimization (`--release`, LLVM `-O3`, ThinLTO for Wasm32) and live printed checksum sinks so dead-code elimination cannot drop work.

## 1. Test Environments & Methodology

- **Linux CPU / Head-to-Head Host:** Linux `6.8.0-155-generic x86_64`, AMD EPYC 9355P (4 vCPU, 15 GiB RAM), `Ubuntu clang 18.1.3` (`-O3 -march=x86-64-v3`, AVX2/FMA/F16C, AVX-512 off), `blood 0.0.22 --release`.
- **macOS GPU Host:** Apple M1 (`arm64`, 8 cores, 16 GiB RAM), Darwin `27.3.0`, Metal offscreen (`800×600`, zero-mutex 3-slot staging ring, all 3 slots warmed prior to timing, 20 timed iterations).
- **Methodology:** Head-to-head runs perform `1` warmup + `5` timed runs and report the **median**. External competitor binaries are pinned at exact commits and built from source on the same machine and ISA (the C/C++ reference harnesses are unvendored external builds reproducible from the documented commits and flags).

Pinned competitor baselines used in Section 2:
- **Box2D `v3.2.0`** (`178495ba35695aefe9c321e569d2277f06db3b90`), `BOX2D_AVX2=ON`, `workerCount=1`, `subStepCount=4`.
- **Jolt Physics `v5.7.0`** (`cf16769bb0ede9c45d57d06068ff0689e9702f5c`), CMake `Release` (`-DPROFILER_IN_DEBUG_AND_RELEASE=OFF -DDEBUG_RENDERER_IN_DEBUG_AND_RELEASE=OFF -DUSE_ASSERTS=OFF`, `USE_AVX2=ON`, `USE_AVX512=OFF`), `JobSystemSingleThreaded` (`1T`) and `JobSystemThreadPool(..., 3)` (`4T`).
- **Raylib `6.2`** (`02566453880e06bec97f5b8160fa6fe1e98397ca`), unmodified shape collision and RGBA8 image routines, plus a standalone C `sinf`/`cosf` `Vertex2D` + `u32` quad staging baseline. *(Section 3 compares Fletch direct-to-Metal BunnyMark against Raylib `6.2` on macOS OpenGL, which uses a different graphics API and unpinned build flags.)*

## 2. Head-to-Head vs Box2D, Jolt Physics & Raylib

Measured on AMD EPYC 9355P (4 distinct physical cores, `Thread(s) per core: 1`, `taskset -c 0-3` for MT runs, Fletch commit `c5193cae`, `2026-12-28`, pre-`v0.1.0-beta.15–beta.19` physics/BVH fixes).

### 2D Physics & Queries (`fletch_physics2d` vs Box2D `v3.2.0`)

| Workload | Fletch (`c5193cae`) | Box2D `v3.2.0` (`1T`) | Ratio (`Fletch / Box2D`) | Notes |
|---|---:|---:|---:|---|
| `2D-1 pile_512` (`16×32` boxes) | `0.5677 ms/step` | **`0.0954 ms/step`** | `5.95×` slower | `512/512` awake in both |
| `2D-2 sleep_1024` (`1,024` resting) | **`86.23 ns/step`** | `460.6 ns/step` | **`5.34×` faster** | `0/1024` awake (`O(1)` early-exit) |
| `2D-3 stack_10` (`10`-box tower) | `3.119 µs/step` | **`1.146 µs/step`** | `2.72×` slower | `top=-0.0063 vs 0.0062` |
| `2D-4a raycast_2000` (`PhysicsWorld2D`) | `1,533.9 µs` | **`407.3 µs`** | `3.77×` slower | Shared seeded ray-grid (`hits=1758 vs 1655`) |
| `2D-4b raycast_2000` (`CollisionWorld2D` BVH) | `643.8 µs` | **`407.3 µs`** | `1.58×` slower | Shared seeded ray-grid (`hits=1758 vs 1655`) |

### 3D Physics & Queries (`fletch_physics3d` vs Jolt Physics `v5.7.0`, profilers/asserts OFF)

| Workload | Fletch (`1T`, `c5193cae`) | Jolt `v5.7.0` (`1T` / `4T`) | Ratio (`Fletch / Jolt 1T`) | Notes |
|---|---:|---:|---:|---|
| `3D-1a pile_256` (`8×4×8` boxes) | `0.827 ms` (`4i`) / `0.936 ms` (`8i`) | **`0.112 ms`** / **`0.110 ms`** (`1T`, asleep) | — | Jolt asleep vs active contacts `1303/1295` |
| `3D-1b pile_512` (`8×8×8` boxes) | `1.490 ms` (`4i`) / `2.818 ms` (`8i`) | **`0.616 ms`** (`4v/2p` awake) / **`0.663 ms`** (`10v/2p` asleep) / **`0.444 ms`** (`4T`) | `2.42×` slower (`4i`) | `contacts=2331/2604` |
| `3D-2 sleep_512` (`512` resting) | **`106.42 ns/step`** | `321.3 ns/step` (`1T`) | **`3.02×` faster** | `512/512` asleep (`O(1)` early-exit) |
| `3D-3 ragdoll_8x10` (`80` limbs, `72` joints) | `0.3616 ms/step` (`8i`) | **`0.1281 ms/step`** (`1T 10v/2p`) | `2.82×` slower | `asleep=0/80` exact |
| `3D-4a raycast_2000` (`PhysicsWorld3D`) | `394.1 µs` | **`331.2 µs`** | `1.19×` slower | Shared seeded ray-grid; exact `hits=1758, sink=127.9` |
| `3D-4b raycast_2000` (`CollisionWorld3D` BVH) | `478.5 µs` | **`331.2 µs`** | `1.44×` slower | Shared seeded ray-grid; `1.21×` of `Phys3D`; exact parity |

### Multi-Island 4T MT Scaling (`IslandJob3D` vs Jolt `v5.7.0`, `taskset -c 0-3`)

Fletch uses `begin_island_step` + solve loop (`1T`) vs `provide { std.tasks.PoolTasks }` with `par_for_chunks_mut` (`4T`, `chunk_len = 1` vs static adaptive chunking) + `finish_island_step`. Median of 5 runs after 1 warmup. All `1T` vs `4T` `state_checksum()` values match bit-for-bit.

| Workload | Fletch `1T` (begin / solve / finish) | Fletch `4T c=1` (begin / solve / finish) | Fletch `4T adapt` | Solve Speedup (`c=1`) | Total Speedup (`c=1`) | Jolt `1T` / `4T` | Ratio (`1T` / `4T c=1`) | Checksum |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| `3D-1c pile_4x128` (`4i` vs `4v/2p`) | `1.560 ms` (`0.573` / `0.867` / `0.069`) | `0.959 ms` (`0.518` / `0.383` / `0.061`) | `1.525 ms` (`solve=0.865`) | **`2.26×`** | `1.63×` | `1.319` / `0.623 ms` | `1.18×` / `1.54×` | `9282299817187259304` |
| `3D-1c pile_4x128` (`8i` vs `10v/2p`) | `1.757 ms` (`0.544` / `1.145` / `0.066`) | `1.148 ms` (`0.529` / `0.522` / `0.070`) | `1.509 ms` (`solve=0.743`) | **`2.19×`** | `1.53×` | `0.763` / `0.343 ms` | `2.30×` / `3.34×` | `13447037827676823624` |
| `3D-3b ragdoll_8x10` (`8i` vs `10v/2p`) | `0.399 ms` (`0.082` / `0.312` / `0.005`) | `0.218 ms` (`0.082` / `0.131` / `0.006`) | `0.282 ms` (`solve=0.172`) | **`2.39×`** | `1.83×` | `0.144` / `0.111 ms` | `2.77×` / `1.96×` | `12015123591022467863` |

`chunk_len = 1` work-stealing spreads the 4 heavy piles evenly across all 4 physical cores (`2.19–2.39×` solve speedup); remaining serial share in `pile_4x128` is `begin_island_step` (`~0.52–0.57 ms`). Note that Jolt `10v/2p` on `3D-1c pile_4x128 (8i)` drops from `1.319 ms` (`4v/2p`) to `0.763 ms` because its higher iteration count settles bodies to sleep (`awake=32/512`). On `2D-4` and `3D-4a`, the shared seeded ray-grid independently produces `1,758` hits on both workloads.

### 2D CPU Primitives (Pure Blood vs Raylib `6.2` C)

| Workload | Fletch (`c5193cae`) | Raylib `6.2` / C | Ratio (`Fletch / C`) | Notes |
|---|---:|---:|---:|---|
| `RL-1 collision_100k` | `332.67 µs` | **`151.9 µs`** | `2.19×` slower | `hits_rr=723, hits_cr=886` exact |
| `RL-2a image_800x600` (opaque) | `0.0542 ms/iter` | **`0.0388 ms/iter`** | `1.40×` slower | `sink=1320` exact |
| `RL-2b image_800x600_a128` (SIMD blend) | `0.0873 ms/iter` | — | — | `sink=714` |
| `RL-3 batch_50k` (`50k` rotated/tinted quads) | `0.7072 ms/frame` | **`0.4988 ms/frame`** *(raw C `sinf`/`cosf`)* | `1.42×` slower | `sink=300000000.0` |

**Summary:** Fletch stays close to mature C/C++ libraries on BVH raycasts (`1.19×` of Jolt `5.7.0`, `1.44×` `Coll3D`, `1.58×` of Box2D `3.2.0` `Coll2D`), raw CPU fills/batcher (`1.40–1.42×`), `O(1)` sleeping-world early-exits (`3.02–5.34×`), and bit-exact `4T` multi-island scaling (`2.19–2.39×` solve speedup). Active rigid-body piles remain `2.42–5.95×` behind Box2D `3.2.0` and Jolt `5.7.0` (`1T`, profilers/asserts OFF), and `1.54–3.34×` behind Jolt `4T`.

## 3. GPU Throughput

### Metal 2D BunnyMark (Apple M1, `--release`, 3-slot warmed ring)

> *Note:* Captured on `v0.1.0-beta.14–15` / `c5193cae` baselines. The directional Raylib `v6.2` footnote below compares a macOS **OpenGL** build with unpinned commit/flags against Fletch direct-to-**Metal**; treat it as directional rather than an apples-to-apples cross-API benchmark.

| Bunnies | Vertices | `step` | `per_quad` | `bulk` | `bulk` FPS |
|---:|---:|---:|---:|---:|---:|
| 50,000 | 200,000 | 0.138 ms | 2.733 ms | 2.199 ms | 454 |
| 100,000 | 400,000 | 0.299 ms | 4.664 ms | 4.048 ms | 247 |
| 250,000 | 1,000,000 | 0.832 ms | **10.702 ms** | **9.933 ms** | **100** |

*Directional cross-API footnote:* An unpinned Raylib `v6.2` macOS **OpenGL** build measured `4.49 ms` (`223 fps`), `7.64 ms` (`131 fps`), and `16.86 ms` (`59 fps`) at `50k` / `100k` / `250k` bunnies respectively. Because the graphics API and compiler flags differ, it is excluded from the Metal table above.

### Retained 3D Static Mesh & Vulkan 2D Ring

| Workload | Host / Backend | Result | Notes |
|---|---|---|---|
| `gpumesh_307k` (`256k` static + `51.2k` shadow tris, `800×600`) | Apple M1 Metal `--release` | **`1.176 ms` (`850 fps`)** vs `1.367 ms` streaming | `1.16×` faster, matching checksums |
| Vulkan 2D ring + readback (`500` quads/frame, `320×240`) | Linux Lavapipe CPU Vulkan | **`0.302 ms/frame`** | Zero-mutex 2D staging ring + 3-frame ring |

## 4. Web Payload & Frame Times (`--release --opt z`, ThinLTO)

Always account for **total transfer** (`.wasm` plus shared modular JS host modules). Sizes use decimal SI units (`1 KB = 1,000 B`), matching `site/src/data/wasm-sizes.json` and `site/src/data/web-host-sizes.json`. Byte counts track `HEAD` CI builds; steady-state frame times below were captured on `v0.1.0-beta.20` (`15743081`). Every `.wasm` artifact instantiates with **zero JS host imports** (`WebAssembly.instantiate(bytes, {})`).

| Artifact | Raw Bytes | Gzip (`-9`, Node `zlib`) | Imports | Notes |
|---|---:|---:|---:|---|
| `nebula_drift_web.wasm` | `266,696 B` | `118,809 B` | **0** | Playable 3D canyon flyer (CI harness) |
| `terra_bot_web.wasm` | `860,903 B` | `360,354 B` | **0** | Playable 3D alpine sandbox (flagship) |
| `collision_arena_web.wasm` | `934,467 B` | `397,291 B` | **0** | 4-scenario 3D physics & CCD showcase (flagship) |
| `lantern_hollow_web.wasm` | `811,724 B` | `338,217 B` | **0** | 2D craft showcase: ShaderQuad2D, stencil, sample_screen, sample_aux (flagship) |
| `fletch_web.wasm` | `1,503,595 B` | `580,075 B` | **0** | PBR diorama + GPU skeletal skinning harness (CI harness) |
| `bridge.mjs` *(initial WebGPU host)* | `126,595 B` | `29,129 B` | — | Core WebGPU renderer & backend dispatcher |
| `host.mjs` *(initial host helpers)* | `30,453 B` | `7,765 B` | — | AudioWorklet streamer, DOM input & web host helpers |
| `wgsl.mjs` *(initial WebGPU shaders)* | `81,484 B` | `17,760 B` | — | WGSL shader modules & pipeline/layout builders |
| `audio_worklet.js` *(initial audio)* | `4,686 B` | `1,296 B` | — | `1024`-frame low-water AudioWorklet ring (buffer recycling) |
| `webgl2.mjs` *(lazy fallback)* | `161,303 B` | `35,245 B` | — | Loaded only when WebGPU is unavailable |
| `demos.mjs` *(demo harness)* | `51,957 B` | `8,392 B` | — | Site demo switcher & UI glue |

**Shared initial WebGPU JS payload:** `243,218 B` raw / `55,950 B` gzip (`456,478 B` / `99,587 B` gzip incl. lazy `webgl2.mjs` and site-only `demos.mjs`). All gzip-9 figures use Node `zlib.gzipSync({ level: 9 })`, matching `site/scripts/gen-api-docs.mjs` and `site/src/data/web-host-sizes.json`.

### Steady-State Wasm32 CPU Frame Timing (`1280×720`, Node V8, `10` warmup [`12` arena] + `50` frames)

| Demo | Median (Avg) | p95 | CPU FPS | Steady-State Texture Upload |
|---|---:|---:|---:|---:|
| `nebula_drift_web` | **`0.967 ms`** (`1.012 ms`) | `1.302 ms` | `1,034` | `0 B/frame` (`warmTexBytes=0`) |
| `collision_arena_web` | **`0.729 ms`** (`0.735 ms`) | `0.896 ms` | `1,372` | `0 B/frame` (`warmTexBytes=0`) |
| `terra_bot_web` (`v2`) | **`1.420 ms`** (`1.473 ms`) | `1.887 ms` | `704` | `0 B/frame` (`warmTexBytes=0`) |
| `terra_bot_session_v2` *(persistent)* | **`1.274 ms`** (`1.283 ms`) | `1.434 ms` | `785` | `0 B/frame` (`warmTexBytes=0`) |
| `fletch_web` diorama | **`2.951 ms`** (`3.105 ms`) | `3.819 ms` | `339` | `0 B/frame` (`warmTexBytes=0`) |
| `lantern_hollow_web` | **`2.537 ms`** (`2.593 ms`) | `2.873 ms` | `394` | `0 B/frame` (`warmTexBytes=0`) |
| `lantern_hollow_session` *(persistent)* | **`1.322 ms`** (`1.323 ms`) | `1.409 ms` | `756` | `0 B/frame` (`warmTexBytes=0`) |

## 5. Pure-Blood Subsystem Microbenchmarks (`--release`)

> *Note:* Subsystem microbenchmarks below are `v0.1.0-beta.10–14` milestone captures on mixed-shape/earlier revisions and differ in iteration count and scene setup from the matched-seed head-to-head workloads in Section 2.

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

### `v0.1.0-beta.20` Quiet Linux Suite (`examples/bench_cpu` & `bench_wasm_cpu.mjs`, EPYC 9355P)

Measured standalone on AMD EPYC 9355P (`blood 0.0.22 --release`, `clang 18.1.3`, `wasm-ld 18.1.3`, `2026-12-31`), comparing `v0.1.0-beta.19` (`87677472`) against `v0.1.0-beta.20` (`24110a08` CPU, `15743081` Wasm32):

| Workload | `beta.19` (`87677472`) | `beta.20` (`24110a08`) | Delta |
|---|---:|---:|---:|
| `mixer_sfx_unity_32v_48k` | `16.788 ms` (`59.7×` RT) | **`0.536 ms`** (`1,870×` RT) | **`31.3×` faster** |
| `mp3 open_ms` | `0.0346 ms` | **`0.00255 ms`** | **`13.6×` faster** |
| `3d_pile_512x40_4i` | `116.473 ms` (`2.912 ms/step`) | **`18.258 ms`** (`0.456 ms/step`) | **`6.38×` faster** |
| `prefilter_env_64x32` | `28.732 ms` | **`4.947 ms`** | **`5.81×` faster** |
| `3d_pile_4x128x40_4t` | `112.020 ms` (`1.02×` MT) | **`21.484 ms`** (`1.92×` MT) | **`5.21×` faster** |
| `agx_tonemap_256x256_50` | `611.026 ms` | **`170.299 ms`** | **`3.59×` faster** |
| `mixer_8x3d_qoa_48k` | `4.073 ms` (`246×` RT) | **`1.148 ms`** (`873×` RT) | **`3.55×` faster** |
| `character3d_2000` | `4.871 ms` | **`1.801 ms`** | **`2.70×` faster** |
| `mixer_reverb_denormal_tail_48k` | `2.723 ms` (`368×` RT) | **`1.174 ms`** (`854×` RT) | **`2.32×` faster** |
| `physics3d_joints_64x100` | `12.947 ms` | **`5.593 ms`** | **`2.31×` faster** |
| `pbr_ggx_fog_4096_100` | `46.189 ms` | **`24.364 ms`** | **`1.90×` faster** |
| `collision2d_mixed_trace_2000` | `0.923 ms` (`32.7×` brute) | **`0.496 ms`** (`51.5×` brute) | **`1.86×` faster** |
| `physics2d_512x100_grid` | `39.780 ms` (`5.12×` brute) | **`21.676 ms`** (`8.79×` brute) | **`1.84×` faster** |
| `mixer_dsp_reverb_chorus_48k` | `3.175 ms` (`316×` RT) | **`1.747 ms`** (`574×` RT) | **`1.82×` faster** |
| `terrain_raycast_2000` | `0.694 ms` | **`0.396 ms`** | **`1.75×` faster** |
| `rl3_batch_50k` | `1.622 ms` | **`0.953 ms`** | **`1.70×` faster** |
| `font_sdf_bake_ms` | `0.382 ms` | **`0.249 ms`** | **`1.54×` faster** |
| `ragdoll_8x10_100` | `63.421 ms` | **`42.663 ms`** | **`1.49×` faster** |
| `physics2d_128x200` | `24.958 ms` | **`17.851 ms`** | **`1.40×` faster** |
| `mp3 decode_ms` | `0.209 ms` | **`0.158 ms`** | **`1.33×` faster** |
| `3d_bullet_ccd_256x60` | `75.008 ms` | **`56.424 ms`** | **`1.33×` faster** |
| `path2d_fill_aa_128x128` | `97.5 µs` | **`73.9 µs`** | **`1.32×` faster** |
| `ogg_vorbis decode_ms` / `seek_ms` | `0.378 ms` / `74.4 µs` | **`0.305 ms` / `57.3 µs`** | **`1.24×` / `1.30×` faster** |
| `nebula_drift_web_v2` (Wasm32 Node V8) | `1.790 ms` (`559 fps`) | **`0.967 ms`** (`1,034 fps`) | **`1.85×` faster** |
| `collision_arena_web` (Wasm32 Node V8) | `1.468 ms` (`681 fps`) | **`0.729 ms`** (`1,372 fps`) | **`2.01×` faster** |
| `terra_bot_web_v2` (Wasm32 Node V8) | `2.975 ms` (`336 fps`) | **`1.420 ms`** (`704 fps`, **`1.274 ms`** session) | **`2.10×` / `2.34×` faster** |
| `fletch_web_diorama` (Wasm32 Node V8) | `7.870 ms` (`127 fps`) | **`2.951 ms`** (`339 fps`) | **`2.67×` faster** |
| `lantern_hollow_web` (Wasm32 Node V8) | `4.685 ms` (`213 fps`) | **`2.537 ms`** (`394 fps`, **`1.322 ms`** session) | **`1.85×` / `3.54×` faster** |

## 6. Production Application Workload (`Super Mango Whimsy`)

Measured on **Apple M1** (Google Chrome 159 hardware Metal, `1280×720`, Super Mango Whimsy PR `#118` @ `78039a22`, `2026-12-30`, pinned to Fletch `v0.1.0-beta.18` @ `a9c21238`):

| Metric | Value | Notes |
|---|---|---|
| WebGPU frame rate | **`60.15 fps`** (`16.63 ms` avg, `18.6 ms` p95) | `35/35` stages, `4/4` portraits, `0` errors, `Δpipelines = 0` across 240-frame walk + 8 switches |
| WebGL2 frame rate | **`55.1 fps`** (`18.15 ms` avg) | Fallback path, `Δshaders = 0` |
| Wasm32 payload (`--release --opt z`, ThinLTO) | `3.75 MB` raw / `1.43 MB` gz | `beta.16` PR `#76` (`3,753,473 B` / `1,434,416 B` gz); `0` JS imports, `43` exports (`1 KB = 1,000 B`) |
| Native Metal (`mango_mac` release) | `7/7` worlds pass (`m_fail = 0`, `t_fail = 0`) | `w5_p1` (`y >= 90`) luminance parity: `|ΔmeanY| = 0.46` vs WebGPU, `0.06` vs WebGL2 (with PR `#117` DAG `bloom_up`) |

## 7. Static Loop & Bounds Proofs (`--prove`)

Fletch maintains a canonical list of `105` hot-loop kernels in [ci/prove_kernels.txt](../ci/prove_kernels.txt). Linux CI executes `blood profile <fn> --prove` standalone on every entry and asserts both non-vacuous proof output (`'(^|[^0-9])[1-9][0-9]* proved([^0-9]|$)'`) and zero residual checks (`'(^|[^0-9])0 checked([^0-9]|$)'`).

Run the entire suite locally via:

```sh
export PATH="$HOME/.blood/bin:$PATH"
bash scripts/verify_prove_kernels.sh
```

## 8. How to Reproduce

```sh
export PATH="$HOME/.blood/bin:$PATH"

# Native GPU & subsystem harnesses (macOS-only; requires fletch_mac/Metal)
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
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build lantern_hollow_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/lantern_hollow_web.wasm

node pkg/fletch_web/web/verify.mjs /tmp/fletch_web.wasm \
  --nebula /tmp/nebula_drift_web.wasm \
  --terra /tmp/terra_bot_web.wasm \
  --arena /tmp/collision_arena_web.wasm \
  --lantern /tmp/lantern_hollow_web.wasm

node pkg/fletch_web/web/verify_browser.mjs /tmp/fletch_web.wasm \
  --nebula /tmp/nebula_drift_web.wasm \
  --terra /tmp/terra_bot_web.wasm \
  --arena /tmp/collision_arena_web.wasm \
  --lantern /tmp/lantern_hollow_web.wasm \
  --ci-software /tmp/fletch_ci_browser
```

- **Section 2 head-to-head harness:** Built externally with pinned upstream commits listed in Section 1 (Box2D `v3.2.0` `BOX2D_AVX2=ON`, Jolt `v5.7.0` with profilers/debug/asserts OFF, Raylib `6.2` unmodified C collision/image routines) and run under `taskset -c 0-3` for `4T` runs, reporting the median of `5` runs after `1` warmup.
- **Section 5 microbenchmarks:** Captured via `blood build showcase.main --release` (`FLETCH_BENCH_ENGINE=1`) and package-level release drivers; individual rows reflect mixed-shape/earlier revisions noted in Section 5 and are separate from the matched-seed head-to-head comparisons in Section 2.
