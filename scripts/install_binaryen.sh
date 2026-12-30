#!/usr/bin/env bash
set -euo pipefail

VERSION="version_133"
BIN_DIR="${HOME}/.local/bin"
WASM_OPT_BIN="${BIN_DIR}/wasm-opt"

matches_version() {
  local bin="$1"
  [ -x "${bin}" ] && "${bin}" --version 2>/dev/null | grep -Fq "${VERSION}"
}

if matches_version "${WASM_OPT_BIN}"; then
  if [ -n "${GITHUB_PATH:-}" ]; then
    echo "${BIN_DIR}" >> "${GITHUB_PATH}"
  fi
  "${WASM_OPT_BIN}" --version
  exit 0
fi

if command -v wasm-opt >/dev/null 2>&1 && matches_version "$(command -v wasm-opt)"; then
  "$(command -v wasm-opt)" --version
  exit 0
fi

OS="$(uname -s)"
ARCH="$(uname -m)"
case "${OS}:${ARCH}" in
  Linux:x86_64)
    ASSET="binaryen-${VERSION}-x86_64-linux.tar.gz"
    EXPECTED="2dc9c7813f5375db93d96ead4b78222fcc3e2677bbb832297af4797782a37489"
    SHA_CMD=(sha256sum -c -)
    ;;
  Darwin:arm64)
    ASSET="binaryen-${VERSION}-arm64-macos.tar.gz"
    EXPECTED="ad66da82ac13f163e424b1643f16c6dfcccc98b5966296b43e52d3cab04f84a8"
    SHA_CMD=(shasum -a 256 -c -)
    ;;
  *)
    echo "error: unsupported platform ${OS}:${ARCH} for Binaryen ${VERSION}" >&2
    exit 1
    ;;
esac

URL="https://github.com/WebAssembly/binaryen/releases/download/${VERSION}/${ASSET}"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT

curl --retry 5 --retry-delay 2 --retry-all-errors -fsSL "${URL}" -o "${TMP_DIR}/binaryen.tar.gz"
echo "${EXPECTED}  ${TMP_DIR}/binaryen.tar.gz" | "${SHA_CMD[@]}"

DST="${HOME}/.local/binaryen-${VERSION}"
rm -rf "${DST}"
mkdir -p "${DST}" "${BIN_DIR}" "${TMP_DIR}/extract"
tar -xzf "${TMP_DIR}/binaryen.tar.gz" -C "${TMP_DIR}/extract"
mv "${TMP_DIR}/extract"/binaryen-"${VERSION}"/* "${DST}/"
ln -sf "${DST}/bin/wasm-opt" "${WASM_OPT_BIN}"
if ! matches_version "${WASM_OPT_BIN}"; then
  echo "error: installed wasm-opt does not match ${VERSION}" >&2
  exit 1
fi

if [ -n "${GITHUB_PATH:-}" ]; then
  echo "${BIN_DIR}" >> "${GITHUB_PATH}"
fi
"${WASM_OPT_BIN}" --version
