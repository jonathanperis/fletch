---
title: Testing, Proofs & Benchmarks
description: Test games deterministically with Headless.Software, FRPL replays, std.Tape properties, zero-alloc budgets, static --prove verification, and reproducible benchmarks.
section: Audio, Platform & Proof
order: 11
---

Fletch ships first-class tools to verify gameplay correctness, memory safety, zero-allocation loops, and performance before touching a real GPU.

## Testing Your Game Without a GPU

1. **Golden-frame tests:** run your frame function inside `provide { fletch.Headless.Software(w, h) }` and assert `fletch.Headless.checksum()` or compare pixels with Blood's SIMD `image.diff`.
2. **Input replay regression tests:** record real gameplay with `InputRecorder` (`"FRPL"` v1) and replay it deterministically via `fletch_core.Headless.Replay(decoded)` in CI.
3. **Property-based fuzzing:** write `test "property: ..."` tests driven by `std.Tape` and run `blood test --seeds 0:64 -k property:` to catch edge cases in parsers, collision queries, and gameplay invariants.
4. **Zero-allocation assertions:** decorate steady-state frame test wrappers with `@budget(max_heap_allocs: 0)` to guarantee zero heap allocations per tick.
5. **Native sanitizer checks:** when writing or modifying FFI shims, run `blood test <pkg> --asan` to catch memory errors and leaks under ASan+LSan.

## Static Bounds-Check Proofs (`--prove`)

Blood's `blood profile <fn> --prove` pass statically verifies array/slice indexing inside a function (run standalone, never mixed with other flags). Fletch enforces **`92` hot-loop kernels at `0 checked`** on Linux, macOS, and Windows CI using the canonical list in `ci/prove_kernels.txt`:

```sh
export PATH="$HOME/.blood/bin:$PATH"
bash scripts/verify_prove_kernels.sh

# Or inspect one kernel directly:
blood profile fletch_physics3d.physics3d_sap_pairs --prove
```

Coverage spans physics solvers (`physics3d_solve_aosoa_block_x8`, `physics2d_solve_aosoa_block_x8`), broadphase BVHs (`quad_bvh3d_query_ray`, `dyn_bvh2d_query_aabb`), cloth (`cloth_xpbd_solve_color_x8`, `cloth_xpbd_solve_dihedral_bend`), rendering (`fb_blend_span_alpha_simd`, `agx_tonemap_buffer`, `eval_pbr_ggx_fog_batch`, `path2d_tessellate_stroke_quads`), animation (`skin_mesh_into`, `pack_skin_weights_into`, `pack_skin_palette_into`), audio (`audio_mix_accumulate_simd`, `ogg_overlap_add_stereo`, `audio_select_steal_victim`), UI (`ui_compute_virtual_row_rects`), and navigation (`GridAStar.find_path`, `FlowField2D.build_from_goals`, `nav3d_compute_poly_bounds`).

## Honest Head-to-Head Benchmarks

Measured on **AMD EPYC 9355P** (Ubuntu 24.04, Clang 18.1.3 `-O3 -march=x86-64-v3`, `blood 0.0.22 --release`), `1` warmup + `5` timed runs (median reported).

| Workload | Fletch | Competitor | Ratio (`Fletch / Comp.`) |
|---|---:|---:|---:|
| `2D-1 pile_512` vs Box2D `v3.1.1` (`1T`, `subStep=4`) | `0.3183 ms/step` | **`0.1473 ms/step`** | `2.16×` slower |
| `2D-2 sleep_1024` vs Box2D `v3.1.1` (`1T`) | **`76.3 ns/step`** | `335.7 ns/step` | **`4.40×` faster** *(early-exit)* |
| `2D-3 stack_10` vs Box2D `v3.1.1` (`1T`) | `2.984 µs/step` | **`1.220 µs/step`** | `2.45×` slower |
| `2D-4b raycast_2000` (`Coll2D` BVH) vs Box2D `v3.1.1` | `673.7 µs` | **`482.1 µs`** | `1.40×` slower |
| `3D-1a pile_256` vs Jolt `v5.7.0` (`1T 4v/2p`) | `0.1778 ms/step` (`4i`) | **`0.0710 ms/step`** | `2.50×` slower |
| `3D-1b pile_512` vs Jolt `v5.7.0` (`1T` / `4T`) | `0.6978 ms` (`4i`) | **`0.3425 ms`** (`1T`) / **`0.1677 ms`** (`4T`) | `2.04×` slower `1T` (`4.16×` vs `4T`) |
| `3D-2 sleep_512` vs Jolt `v5.7.0` (`1T`) | **`2.443 ns/step`** | `247.6 ns/step` | **`101×` faster** *(early-exit)* |
| `3D-3 ragdoll_8x10` vs Jolt `v5.7.0` (`1T`) | `0.3461 ms/step` (`80/80` asleep) | **`0.1178 ms/step`** (`10/80` asleep) | `2.94×` slower |
| `3D-4a raycast_2000` (`Phys3D`) vs Jolt `v5.7.0` | `209.5 µs` (`601` hits) | **`180.7 µs`** (`601` hits) | `1.16×` slower *(exact parity)* |
| `RL-1 collision_100k` vs Raylib `5.5` C | `933.6 µs` | **`842.2 µs`** | `1.11×` slower *(exact parity)* |
| `RL-2a image_800x600` (opaque) vs Raylib `5.5` C | `0.0446 ms/iter` | **`0.0270 ms/iter`** | `1.65×` slower |
| `RL-3 batch_50k` (`Batcher`) vs C `Vertex2D` | `0.5765 ms/frame` | **`0.1834 ms/frame`** | `3.14×` slower |

Fletch is competitive with C/C++ libraries on BVH raycasts, 2D shape collision checks, and `O(1)` sleeping-world early-exits, while trailing Box2D, Jolt, and raw C on active rigid-body piles, ragdolls, and unchecked CPU image/batch loops.

## GPU & Web Payload Summary

- **Metal 2D BunnyMark (Apple M1 `--release`, 3-slot warmed):** `50k` bunnies in `2.20 ms` (`454 fps`), `100k` in `4.05 ms` (`247 fps`), `250k` (`1M` verts/frame) in `9.93 ms` (`100 fps`, vs Raylib `v6.2` OpenGL `16.86 ms`).
- **Retained 3D `GpuMeshId` (Apple M1 Metal `--release`):** `256k` static + `51.2k` shadow = `307.2k` tris/frame in `1.18 ms` (`850 fps`, `1.16×` vs streaming).
- **Wasm32 `--release --opt z` (`0` imports):** `nebula_drift_web` `300,976 B`, `terra_bot_web` `767,062 B`, `collision_arena_web` `916,269 B`, `fletch_web` `1,448,407 B`. Shared initial WebGPU JS host (`bridge.mjs` + `wgsl.mjs` + `audio_worklet.js`): `201,619 B` raw / `45,361 B` gz (`368,514 B` / `78,303 B` gz incl. lazy `webgl2.mjs` + `demos.mjs`).

## Reproduce Locally

```sh
blood build showcase.main --release -o /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=250000 /tmp/showcase_rel
FLETCH_BENCH_ENGINE=1 /tmp/showcase_rel
FLETCH_BENCH_GPUMESH=1 /tmp/showcase_rel
rm -f /tmp/showcase_rel
```

Full methodology and subsystem tables live in `docs/BENCHMARKS.md` in the repository.
