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

Blood's `blood profile <fn> --prove` pass statically verifies array/slice indexing inside a function (run standalone, never mixed with other flags). Fletch enforces **`105` platform-independent hot-loop kernels at `0 checked`** on Linux CI using the canonical list in `ci/prove_kernels.txt`:

```sh
export PATH="$HOME/.blood/bin:$PATH"
bash scripts/verify_prove_kernels.sh

# Or inspect one kernel directly:
blood profile fletch_physics3d.physics3d_sap_pairs --prove
```

Coverage spans physics solvers (`physics3d_solve_aosoa_block_x8`, `physics2d_solve_aosoa_block_x8`), broadphase BVHs (`quad_bvh3d_query_ray`, `dyn_bvh2d_query_aabb`), cloth (`cloth_xpbd_solve_color_x8`, `cloth_xpbd_solve_dihedral_bend`), rendering (`fb_blend_span_alpha_simd`, `agx_tonemap_buffer`, `eval_pbr_ggx_fog_batch`, `path2d_tessellate_stroke_quads`), animation (`skin_mesh_into`, `pack_skin_weights_into`, `pack_skin_palette_into`), audio (`audio_mix_accumulate_simd`, `ogg_overlap_add_stereo`, `audio_select_steal_victim`), UI (`ui_compute_virtual_row_rects`), and navigation (`GridAStar.find_path`, `FlowField2D.build_from_goals`, `nav3d_compute_poly_bounds`).

## Honest Head-to-Head Benchmarks

Measured on **AMD EPYC 9355P** (Ubuntu 24.04, Clang 18.1.3 `-O3 -march=x86-64-v3`, `blood 0.0.22 --release`, commit `c5193cae`, `2026-12-28`, pre-`v0.1.0-beta.15–beta.19` physics/BVH fixes), `1` warmup + `5` timed runs (median reported). External C/C++ reference harnesses are unvendored builds reproducible from the documented commits and flags in `docs/BENCHMARKS.md` §1. Jolt `v5.7.0` built with `-DPROFILER_IN_DEBUG_AND_RELEASE=OFF -DDEBUG_RENDERER_IN_DEBUG_AND_RELEASE=OFF -DUSE_ASSERTS=OFF`.

| Workload | Fletch (`c5193cae`) | Competitor | Ratio (`Fletch / Comp.`) |
|---|---:|---:|---:|
| `2D-1 pile_512` vs Box2D `v3.2.0` (`1T`, `subStep=4`) | `0.5677 ms/step` | **`0.0954 ms/step`** | `5.95×` slower |
| `2D-2 sleep_1024` vs Box2D `v3.2.0` (`1T`) | **`86.23 ns/step`** | `460.6 ns/step` | **`5.34×` faster** *(early-exit)* |
| `2D-3 stack_10` vs Box2D `v3.2.0` (`1T`) | `3.119 µs/step` | **`1.146 µs/step`** | `2.72×` slower |
| `2D-4a raycast_2000` (`PhysicsWorld2D`) vs Box2D `v3.2.0` | `1,533.9 µs` | **`407.3 µs`** | `3.77×` slower |
| `2D-4b raycast_2000` (`Coll2D` BVH) vs Box2D `v3.2.0` | `643.8 µs` | **`407.3 µs`** | `1.58×` slower |
| `3D-1a pile_256` vs Jolt `v5.7.0` (`1T`, asleep) | `0.827 ms` (`4i` active) | **`0.112 ms`** (asleep) | — *(Jolt asleep)* |
| `3D-1b pile_512` vs Jolt `v5.7.0` (`1T` / `4T`) | `1.490 ms` (`4i`) | **`0.616 ms`** (`1T`) / **`0.444 ms`** (`4T`) | `2.42×` slower `1T` |
| `3D-2 sleep_512` vs Jolt `v5.7.0` (`1T`) | **`106.42 ns/step`** | `321.3 ns/step` | **`3.02×` faster** *(early-exit)* |
| `3D-3 ragdoll_8x10` (`1T`) vs Jolt `v5.7.0` | `0.3616 ms` (`8i`) | **`0.1281 ms`** (`1T`) | `2.82×` slower (`1T`) |
| `3D-3b ragdoll_8x10` (`4T c=1`) vs Jolt `v5.7.0` | `0.218 ms` (`2.39×` solve) | **`0.111 ms`** (`4T`) | `1.96×` slower (`4T`, bit-exact) |
| `3D-1c pile_4x128` (`IslandJob3D` `4T c=1`, `4i`) | `0.959 ms` (`2.26×` solve) | **`0.623 ms`** (Jolt `4T`) | `1.54×` slower *(bit-exact)* |
| `3D-1c pile_4x128` (`IslandJob3D` `4T c=1`, `8i`) | `1.148 ms` (`2.19×` solve) | **`0.343 ms`** (Jolt `4T`, asleep) | `3.34×` slower *(bit-exact)* |
| `3D-4a raycast_2000` (`Phys3D`) vs Jolt `v5.7.0` | `394.1 µs` | **`331.2 µs`** | `1.19×` slower *(exact parity)* |
| `3D-4b raycast_2000` (`Coll3D`) vs Jolt `v5.7.0` | `478.5 µs` | **`331.2 µs`** | `1.44×` slower *(exact parity)* |
| `RL-1 collision_100k` vs Raylib `6.2` C | `332.67 µs` | **`151.9 µs`** | `2.19×` slower *(exact parity)* |
| `RL-2a image_800x600` (opaque) vs Raylib `6.2` C | `0.0542 ms/iter` | **`0.0388 ms/iter`** | `1.40×` slower *(exact parity)* |
| `RL-3 batch_50k` (`Batcher`) vs raw C `Vertex2D` | `0.7072 ms/frame` | **`0.4988 ms/frame`** | `1.42×` slower *(exact sink)* |

Fletch is close to C/C++ libraries on BVH raycasts (`1.19–1.58×`), CPU image fills/batcher (`1.40–1.42×`), `O(1)` sleeping-world early-exits, and bit-exact `4T` `IslandJob3D` solve scaling (`2.19–2.39×`), while trailing Box2D `3.2.0` and Jolt `5.7.0` on active rigid-body piles.

## GPU & Web Payload Summary

- **Metal 2D BunnyMark (Apple M1 `--release`, 3-slot warmed):** `50k` bunnies in `0.71 ms` (`1,410 fps`), `100k` in `1.57 ms` (`637 fps`), `250k` (`1M` verts/frame) in `4.69 ms` bulk / `8.15 ms` per-quad (`213 fps`). *(Compared directionally against Raylib `6.2` macOS OpenGL `16.86 ms` — different graphics API, unpinned build flags.)*
- **Retained 3D `GpuMeshId` (Apple M1 Metal `--release`):** `256k` static + `51.2k` shadow = `307.2k` tris/frame in `0.87 ms` (`1,151 fps`, `1.17×` vs streaming).
- **Shared Web JS Host Payload:** Initial WebGPU host (`bridge.mjs` + `host.mjs` + `wgsl.mjs` + `audio_worklet.js`) is `243,926 B` raw / `56,161 B` gz (`458,398 B` / `99,917 B` gz incl. lazy `webgl2.mjs` + `demos.mjs`). All 5 Wasm32 demos instantiate with `0` imports.

## CI Hardware-Runner Boundaries

GitHub Actions executes every required check automatically, with explicit boundaries between software emulation and physical hardware:

- **Linux Vulkan (`ubuntu-24.04`):** Runs on Mesa Lavapipe (software Vulkan) with Xvfb and headless Weston for X11/Wayland swapchain tests — no physical GPU.
- **Windows D3D11 (`windows-2022`):** Runs on Microsoft WARP (software D3D11 rasterizer) plus MSVC `/W3 /WX` — no physical GPU.
- **Browser WebGL2 / Canvas2D (`verify_browser.mjs --ci-software`):** Runs Chromium SwiftShader software WebGL2, Canvas2D, AudioWorklet, and resilience checks in CI (skipping `webgpu` and `parity-*`, which execute on hardware Metal/GPU release gates). Release gates additionally run read-only Apple Silicon hardware Metal Chrome CDP verification.
- **macOS (`macos-15` arm64):** Runs live Metal GPU checks and builds `fletch_ios` device/simulator staticlibs.
- **iOS & Android (Tier 2 Experimental):** Verified by compile, link, staticlib/NDK symbol export, and host stub checks only; no Simulator or Emulator runtime CI runs yet.

## Reproduce Locally

```sh
# macOS-only: showcase.main targets fletch_mac / Metal
blood build showcase.main --release -o /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=250000 /tmp/showcase_rel
FLETCH_BENCH_ENGINE=1 /tmp/showcase_rel
FLETCH_BENCH_GPUMESH=1 /tmp/showcase_rel
rm -f /tmp/showcase_rel
```

Full methodology and subsystem tables live in `docs/BENCHMARKS.md` in the repository.
