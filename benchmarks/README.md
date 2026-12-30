# Reproducible Benchmarks

This directory documents how to reproduce Fletch's published build, binary-size, prover, and runtime benchmark numbers from a clean checkout.

## Quick Run

```bash
export PATH="$HOME/.blood/bin:$PATH"
bash benchmarks/run_benchmarks.sh
```

By default, `run_benchmarks.sh` measures:

1. **Release Wasm32 ThinLTO binary sizes** (raw + Node `zlib.gzipSync(..., { level: 9 })`), built via `scripts/build-site-wasm.sh --out-dir`.
2. **JS web host sizes** (`bridge.mjs`, `wgsl.mjs`, `webgl2.mjs`, `demos.mjs`, `audio_worklet.js`).
3. **Static proof verification** (`scripts/verify_prove_kernels.sh`, confirming zero remaining `checked` bounds checks across `ci/prove_kernels.txt`).

Run `blood test --skip-tag display` separately for pure-package tests and determinism checks.

## Optional Native Microbenchmarks

To run the headless Linux Vulkan/Software parity render and print PNG byte sizes, visible chunks, and mismatched pixel counts:

```bash
blood build terra_bot_linux.main --release
TERRA_HEADLESS_PNG=/tmp/bench_terra_vk.png ./terra_bot_linux
rm -f ./terra_bot_linux /tmp/bench_terra_vk.png /tmp/bench_terra_vk.png.sw.png
```

On macOS arm64, replace `terra_bot_linux.main` with `terra_bot.main` to measure native Metal offscreen rendering and `showcase.main` for the multi-scene offscreen benchmark.

## Cross-Engine Comparisons

Comparisons against Box2D, Jolt Physics, and Raylib in [docs/BENCHMARKS.md](../docs/BENCHMARKS.md) are measured externally (the head-to-head C/C++ harness is not vendored in this repository) on identical hardware, resolution, solver iteration counts, and release flags (`--release` / `-O3`), recording:

- CPU model, core count, RAM, OS, and compiler versions (`blood --version`, `clang --version`, `wasm-ld --version`).
- Warmup iterations discarded before sampling and median / p95 / p99 step or frame time in milliseconds.
- Peak RSS and raw + gzip-9 Wasm32 module byte sizes.
