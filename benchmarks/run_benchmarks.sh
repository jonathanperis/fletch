#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PATH="$HOME/.blood/bin:$PATH"

RUN_SIZES=1
RUN_PROVE=1
RUN_CPU=1
RUN_WASM_CPU=1

for arg in "$@"; do
  case "$arg" in
    --all)
      RUN_SIZES=1; RUN_PROVE=1; RUN_CPU=1; RUN_WASM_CPU=1 ;;
    --cpu-only)
      RUN_SIZES=0; RUN_PROVE=0; RUN_CPU=1; RUN_WASM_CPU=0 ;;
    --wasm-only)
      RUN_SIZES=1; RUN_PROVE=0; RUN_CPU=0; RUN_WASM_CPU=1 ;;
    --sizes-only)
      RUN_SIZES=1; RUN_PROVE=1; RUN_CPU=0; RUN_WASM_CPU=0 ;;
    *)
      echo "usage: $0 [--all | --cpu-only | --wasm-only | --sizes-only]" >&2
      exit 2 ;;
  esac
done

OUT_DIR="$(mktemp -d)"
trap 'rm -rf "${OUT_DIR}"' EXIT

echo "=== Fletch Benchmark Harness ==="
echo "Date (UTC): $(date -u +%Y-%m-%dT%H:%M:%SZ)"
echo "Commit:     $(git -C "${ROOT_DIR}" rev-parse --short HEAD)"
echo "OS:         $(uname -srm)"
if command -v lscpu >/dev/null 2>&1; then
  echo "CPU:        $(lscpu | awk -F: '/Model name/ {sub(/^[ \t]+/, "", $2); print $2; exit}')"
elif command -v sysctl >/dev/null 2>&1; then
  echo "CPU:        $(sysctl -n machdep.cpu.brand_string 2>/dev/null || uname -p)"
fi
echo "Blood:      $(blood --version)"
if [ -n "${BLOOD_CC:-}" ]; then
  echo "BLOOD_CC:   ${BLOOD_CC} ($("${BLOOD_CC}" --version | head -n 1))"
elif command -v clang >/dev/null 2>&1; then
  echo "clang:      $(clang --version | head -n 1)"
fi
if [ -n "${BLOOD_WASM_LD:-}" ]; then
  echo "WASM_LD:    ${BLOOD_WASM_LD} ($("${BLOOD_WASM_LD}" --version | head -n 1))"
elif command -v wasm-ld >/dev/null 2>&1; then
  echo "wasm-ld:    $(wasm-ld --version | head -n 1)"
fi

cd "${ROOT_DIR}"

if [ "${RUN_SIZES}" -eq 1 ]; then
  echo ""
  echo "--- Wasm32 Release ThinLTO Sizes (raw / gzip -9) ---"
  bash scripts/build-site-wasm.sh --out-dir "${OUT_DIR}" >/dev/null
  node -e '
const fs = require("node:fs");
const path = require("node:path");
const zlib = require("node:zlib");
const dir = process.argv[1];
for (const name of ["collision_arena_web.wasm", "fletch_web.wasm", "nebula_drift_web.wasm", "terra_bot_web.wasm", "lantern_hollow_web.wasm"]) {
  const buf = fs.readFileSync(path.join(dir, name));
  const gz = zlib.gzipSync(buf, { level: 9 });
  console.log(`${name.padEnd(28)} raw=${String(buf.length).padStart(9)} B  gz=${String(gz.length).padStart(9)} B`);
}
' "${OUT_DIR}"

  echo ""
  echo "--- Web Host JS Sizes (raw / gzip -9) ---"
  node -e '
const fs = require("node:fs");
const path = require("node:path");
const zlib = require("node:zlib");
const dir = process.argv[1];
for (const name of ["bridge.mjs", "host.mjs", "wgsl.mjs", "webgl2.mjs", "demos.mjs", "audio_worklet.js"]) {
  const buf = fs.readFileSync(path.join(dir, name));
  const gz = zlib.gzipSync(buf, { level: 9 });
  console.log(`${name.padEnd(28)} raw=${String(buf.length).padStart(9)} B  gz=${String(gz.length).padStart(9)} B`);
}
' "${ROOT_DIR}/pkg/fletch_web/web"
fi

if [ "${RUN_WASM_CPU}" -eq 1 ]; then
  echo ""
  echo "--- Wasm32 Steady-State CPU Frame Timing (1280x720, Node V8) ---"
  node benchmarks/bench_wasm_cpu.mjs "${OUT_DIR}"
fi

if [ "${RUN_CPU}" -eq 1 ]; then
  echo ""
  echo "--- Cross-Platform CPU Benchmarks (examples/bench_cpu, --release) ---"
  blood build bench_cpu.main --release -o "${OUT_DIR}/bench_cpu" >/dev/null
  "${OUT_DIR}/bench_cpu"
fi

if [ "${RUN_PROVE}" -eq 1 ]; then
  echo ""
  echo "--- Static Prover Kernels ---"
  bash scripts/verify_prove_kernels.sh
fi
