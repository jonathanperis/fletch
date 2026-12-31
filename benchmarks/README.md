# Reproducible Benchmarks

This directory documents how to reproduce Fletch's published build, binary-size, prover, CPU subsystem, Wasm32 frame-time, and GPU benchmark numbers from a clean checkout.

## Quick Run

```bash
export PATH="$HOME/.blood/bin:$PATH"
bash benchmarks/run_benchmarks.sh
```

Supported flags:

- `--all` (default): runs all sections below.
- `--cpu-only`: builds and runs `examples/bench_cpu` (`--release`) only.
- `--wasm-only`: builds release Wasm32 modules, prints raw/gzip-9 sizes, and runs `benchmarks/bench_wasm_cpu.mjs`.
- `--sizes-only`: prints release Wasm32 + JS host sizes and runs `scripts/verify_prove_kernels.sh`.

By default, `run_benchmarks.sh` measures:

1. **Release Wasm32 ThinLTO binary sizes** (raw + Node `zlib.gzipSync(..., { level: 9 })`), built via `scripts/build-site-wasm.sh --out-dir`.
2. **JS web host sizes** (`bridge.mjs`, `host.mjs`, `wgsl.mjs`, `webgl2.mjs`, `demos.mjs`, `audio_worklet.js`).
3. **Wasm32 steady-state CPU frame times** (`benchmarks/bench_wasm_cpu.mjs`, `1280x720`, Node V8, reporting `cold0`, `median`, `avg`, `p95`, `cpu_fps`, and `warmTexBytes`).
4. **Cross-platform CPU benchmarks** (`examples/bench_cpu`, `--release`, selectable via `FLETCH_BENCH_SUITE=core|extra|all`), covering physics piles, 4T multi-island scaling, CCD, BVH raycasts, 2D collision/framebuffer/batcher primitives, Path2D AA, env prefiltering, SDF font baking and text layout, Ogg Vorbis/MP3 decode and seek, and mixer DSP/denormal tails.
5. **Static proof verification** (`scripts/verify_prove_kernels.sh`, confirming zero remaining `checked` bounds checks across `ci/prove_kernels.txt`).

Run `blood test --skip-tag display` separately for pure-package tests and determinism checks.

## Optional Native GPU Microbenchmarks

To run the headless Linux Vulkan/Software parity render and print PNG byte sizes, visible chunks, and mismatched pixel counts:

```bash
blood build terra_bot_linux.main --release
TERRA_HEADLESS_PNG=/tmp/bench_terra_vk.png ./terra_bot_linux
rm -f ./terra_bot_linux /tmp/bench_terra_vk.png /tmp/bench_terra_vk.png.sw.png
```

On macOS arm64, replace `terra_bot_linux.main` with `terra_bot.main` to measure native Metal offscreen rendering and `showcase.main` for the warmed ABBA interleaved multi-scene offscreen benchmarks (`FLETCH_BENCH_BUNNIES`, `FLETCH_BENCH_GPUMESH`, and `FLETCH_BENCH_ENGINE=1`, which delegates to `bench_cpu`).

## Cross-Engine Comparisons

Comparisons against Box2D, Jolt Physics, and Raylib in [docs/BENCHMARKS.md](../docs/BENCHMARKS.md) are measured externally (the head-to-head C/C++ harness is not vendored in this repository) on identical hardware, resolution, solver iteration counts, and release flags (`--release` / `-O3`), recording:

- CPU model, core count, RAM, OS, and compiler versions (`blood --version`, `clang --version`, `wasm-ld --version`).
- Warmup iterations discarded before sampling and median / p95 / p99 step or frame time in milliseconds.
- Peak RSS and raw + gzip-9 Wasm32 module byte sizes.
