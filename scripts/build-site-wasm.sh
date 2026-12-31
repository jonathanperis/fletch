#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/site/public/wasm"
SIZES_JSON="${ROOT_DIR}/site/src/data/wasm-sizes.json"
CHECK_ONLY=0
CUSTOM_OUT=0

while [ "$#" -gt 0 ]; do
  case "$1" in
    --check)
      CHECK_ONLY=1
      shift
      ;;
    --out-dir)
      if [ "$#" -lt 2 ] || [ -z "$2" ]; then
        echo "error: --out-dir requires a directory argument" >&2
        exit 1
      fi
      OUT_DIR="$2"
      CUSTOM_OUT=1
      shift 2
      ;;
    *)
      echo "usage: $0 [--check | --out-dir <dir>]" >&2
      exit 1
      ;;
  esac
done

if [ "${CHECK_ONLY}" -eq 1 ] && [ "${CUSTOM_OUT}" -eq 1 ]; then
  echo "error: --check and --out-dir cannot be combined" >&2
  exit 1
fi

mkdir -p "${OUT_DIR}"
if [ "${CUSTOM_OUT}" -eq 0 ]; then
  mkdir -p "$(dirname "${SIZES_JSON}")"
fi

export PATH="$HOME/.blood/bin:$HOME/.local/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:/usr/local/opt/llvm/bin:/usr/local/opt/lld/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"

CC_BIN="${BLOOD_CC:-clang}"
LD_BIN="${BLOOD_WASM_LD:-wasm-ld}"
WASM_OPT_BIN="${WASM_OPT:-wasm-opt}"

if ! command -v "${WASM_OPT_BIN}" >/dev/null 2>&1; then
  echo "error: wasm-opt not found (run bash scripts/install_binaryen.sh)" >&2
  exit 1
fi
WASM_OPT_VER="$("${WASM_OPT_BIN}" --version | head -n 1)"
if ! printf '%s\n' "${WASM_OPT_VER}" | grep -Fq "version_133"; then
  echo "error: expected Binaryen version_133, got '${WASM_OPT_VER}'" >&2
  exit 1
fi

CC_VER="$("${CC_BIN}" --version | head -n 1)"
LD_VER="$("${LD_BIN}" --version | head -n 1)"
CC_MAJOR="$(printf '%s\n' "${CC_VER}" | sed -nE 's/.*version ([0-9]+)\..*/\1/p' | head -n 1)"
LD_MAJOR="$(printf '%s\n' "${LD_VER}" | sed -nE 's/.*LLD ([0-9]+)\..*/\1/p' | head -n 1)"

if [ -z "${CC_MAJOR}" ] || [ -z "${LD_MAJOR}" ]; then
  echo "error: failed to parse LLVM majors from ${CC_BIN} ('${CC_VER}') / ${LD_BIN} ('${LD_VER}')" >&2
  exit 1
fi
if [ "${CC_MAJOR}" != "${LD_MAJOR}" ]; then
  echo "error: mismatched LLVM majors: ${CC_BIN} (${CC_MAJOR}) vs ${LD_BIN} (${LD_MAJOR})" >&2
  exit 1
fi

cd "${ROOT_DIR}"

BLOOD_CC="${CC_BIN}" BLOOD_WASM_LD="${LD_BIN}" \
  blood build collision_arena_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/collision_arena_web.wasm"

BLOOD_CC="${CC_BIN}" BLOOD_WASM_LD="${LD_BIN}" \
  blood build fletch_web_demo.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/fletch_web.wasm"

BLOOD_CC="${CC_BIN}" BLOOD_WASM_LD="${LD_BIN}" \
  blood build nebula_drift_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/nebula_drift_web.wasm"

BLOOD_CC="${CC_BIN}" BLOOD_WASM_LD="${LD_BIN}" \
  blood build terra_bot_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/terra_bot_web.wasm"

BLOOD_CC="${CC_BIN}" BLOOD_WASM_LD="${LD_BIN}" \
  blood build lantern_hollow_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/lantern_hollow_web.wasm"

for wasm_name in collision_arena_web.wasm fletch_web.wasm nebula_drift_web.wasm terra_bot_web.wasm lantern_hollow_web.wasm; do
  opt_tmp="${OUT_DIR}/${wasm_name}.opt"
  "${WASM_OPT_BIN}" -Oz \
    --enable-simd --enable-bulk-memory --enable-sign-ext --enable-nontrapping-float-to-int \
    --converge --strip-debug --strip-producers \
    "${OUT_DIR}/${wasm_name}" -o "${opt_tmp}"
  mv "${opt_tmp}" "${OUT_DIR}/${wasm_name}"
done

if [ "${CUSTOM_OUT}" -eq 1 ]; then
  ls -lh "${OUT_DIR}/collision_arena_web.wasm" "${OUT_DIR}/fletch_web.wasm" "${OUT_DIR}/nebula_drift_web.wasm" "${OUT_DIR}/terra_bot_web.wasm" "${OUT_DIR}/lantern_hollow_web.wasm"
  exit 0
fi

cp "${ROOT_DIR}/pkg/fletch_web/web/bridge.mjs" "${OUT_DIR}/bridge.mjs"
cp "${ROOT_DIR}/pkg/fletch_web/web/host.mjs" "${OUT_DIR}/host.mjs"
cp "${ROOT_DIR}/pkg/fletch_web/web/wgsl.mjs" "${OUT_DIR}/wgsl.mjs"
cp "${ROOT_DIR}/pkg/fletch_web/web/webgl2.mjs" "${OUT_DIR}/webgl2.mjs"
cp "${ROOT_DIR}/pkg/fletch_web/web/demos.mjs" "${OUT_DIR}/demos.mjs"
cp "${ROOT_DIR}/pkg/fletch_web/web/audio_worklet.js" "${OUT_DIR}/audio_worklet.js"

if [ "${CHECK_ONLY:-0}" -eq 1 ]; then
  ls -lh "${OUT_DIR}/collision_arena_web.wasm" "${OUT_DIR}/fletch_web.wasm" "${OUT_DIR}/nebula_drift_web.wasm" "${OUT_DIR}/terra_bot_web.wasm" "${OUT_DIR}/lantern_hollow_web.wasm"
fi

ARENA_BYTES="$(wc -c < "${OUT_DIR}/collision_arena_web.wasm" | tr -d ' ')"
M15_BYTES="$(wc -c < "${OUT_DIR}/fletch_web.wasm" | tr -d ' ')"
NEBULA_BYTES="$(wc -c < "${OUT_DIR}/nebula_drift_web.wasm" | tr -d ' ')"
TERRA_BYTES="$(wc -c < "${OUT_DIR}/terra_bot_web.wasm" | tr -d ' ')"
LANTERN_BYTES="$(wc -c < "${OUT_DIR}/lantern_hollow_web.wasm" | tr -d ' ')"

GENERATED_JSON="$(cat <<EOF
{
  "arena": ${ARENA_BYTES},
  "m15": ${M15_BYTES},
  "nebula": ${NEBULA_BYTES},
  "terra": ${TERRA_BYTES},
  "lantern": ${LANTERN_BYTES},
  "clangMajor": "${CC_MAJOR:-unknown}",
  "lldMajor": "${LD_MAJOR:-unknown}"
}
EOF
)"

if [ "${CHECK_ONLY}" -eq 1 ]; then
  if [ ! -f "${SIZES_JSON}" ]; then
    echo "::error::Missing committed ${SIZES_JSON}" >&2
    exit 1
  fi
  EXPECTED_JSON="$(tr -d '\r' < "${SIZES_JSON}")"
  if [ "${GENERATED_JSON}" != "${EXPECTED_JSON}" ]; then
    echo "::error::site/src/data/wasm-sizes.json is out of date with built Wasm32 artifacts" >&2
    diff -u "${SIZES_JSON}" <(printf '%s\n' "${GENERATED_JSON}") || true
    exit 1
  fi
  echo "ok: site/src/data/wasm-sizes.json matches freshly built Wasm32 artifacts"
else
  printf '%s\n' "${GENERATED_JSON}" > "${SIZES_JSON}"
fi

ls -lh "${OUT_DIR}/collision_arena_web.wasm" "${OUT_DIR}/fletch_web.wasm" "${OUT_DIR}/nebula_drift_web.wasm" "${OUT_DIR}/terra_bot_web.wasm" "${OUT_DIR}/lantern_hollow_web.wasm"
cat "${SIZES_JSON}"
