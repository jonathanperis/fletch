#!/usr/bin/env bash
set -euo pipefail

VERSION="0.0.22"
BLOOD_BIN="${HOME}/.blood/bin/blood"

VER_REGEX="(^|[^0-9])${VERSION//./\.}([^0-9]|$)"
if [ -x "${BLOOD_BIN}" ] && "${BLOOD_BIN}" --version 2>/dev/null | grep -Eq "${VER_REGEX}"; then
  if [ -n "${GITHUB_PATH:-}" ]; then
    echo "${HOME}/.blood/bin" >> "${GITHUB_PATH}"
  fi
  "${BLOOD_BIN}" --version
  exit 0
fi

OS="$(uname -s)"
ARCH="$(uname -m)"
case "${OS}:${ARCH}" in
  Linux:x86_64)
    ASSET="blood-${VERSION}-linux-x86_64.tar.gz"
    EXPECTED="f2189452575967f00d754e8a9c67dc6a915f9d8e8110b65514dcf52547e20b7b"
    SHA_CMD=(sha256sum -c -)
    ;;
  Darwin:arm64)
    ASSET="blood-${VERSION}-macos-arm64.tar.gz"
    EXPECTED="c25990eff1787df0a1be04a66173f5f46c32d0c9c90766ec3b28a70d6f17d5c4"
    SHA_CMD=(shasum -a 256 -c -)
    ;;
  *)
    echo "error: unsupported platform ${OS}:${ARCH} for Blood ${VERSION}" >&2
    exit 1
    ;;
esac

URL="https://github.com/anomalyco/blood/releases/download/v${VERSION}/${ASSET}"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT

curl --retry 5 --retry-delay 2 --retry-all-errors -fsSL "${URL}" -o "${TMP_DIR}/blood.tar.gz"
echo "${EXPECTED}  ${TMP_DIR}/blood.tar.gz" | "${SHA_CMD[@]}"

DST="${HOME}/.blood/toolchains/v${VERSION}"
rm -rf "${DST}"
mkdir -p "${DST}" "${HOME}/.blood/bin" "${TMP_DIR}/extract"
tar -xzf "${TMP_DIR}/blood.tar.gz" -C "${TMP_DIR}/extract"
if [ -f "${TMP_DIR}/extract/blood" ]; then
  mv "${TMP_DIR}/extract"/* "${DST}/"
else
  mv "${TMP_DIR}/extract"/*/* "${DST}/"
fi
ln -sf "${DST}" "${HOME}/.blood/default"
ln -sf "${DST}/blood" "${BLOOD_BIN}"
if ! "${BLOOD_BIN}" --version 2>/dev/null | grep -Eq "${VER_REGEX}"; then
  echo "error: installed Blood binary does not match version ${VERSION}" >&2
  exit 1
fi

if [ -n "${GITHUB_PATH:-}" ]; then
  echo "${HOME}/.blood/bin" >> "${GITHUB_PATH}"
fi
"${BLOOD_BIN}" --version
