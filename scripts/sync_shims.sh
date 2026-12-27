#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MODE="sync"
if [ "${1:-}" = "--check" ]; then
  MODE="check"
elif [ "${1:-}" != "" ]; then
  echo "usage: $0 [--check]" >&2
  exit 2
fi

pairs=(
  "c_shared/fletch_vk_core.inc:pkg/fletch_linux/linux/fletch_vk_core.inc"
  "c_shared/fletch_vk_core.inc:pkg/fletch_android/android/fletch_vk_core.inc"
  "c_shared/fletch_metal_core.inc:pkg/fletch_mac/mac/fletch_metal_core.inc"
  "c_shared/fletch_metal_core.inc:pkg/fletch_ios/ios/fletch_metal_core.inc"
  "c_shared/fletch_spsc_audio.h:pkg/fletch_mac/mac/fletch_spsc_audio.h"
  "c_shared/fletch_spsc_audio.h:pkg/fletch_ios/ios/fletch_spsc_audio.h"
  "c_shared/fletch_spsc_audio.h:pkg/fletch_linux/linux/fletch_spsc_audio.h"
  "c_shared/fletch_spsc_audio.h:pkg/fletch_android/android/fletch_spsc_audio.h"
  "c_shared/fletch_spsc_audio.h:pkg/fletch_win/win/fletch_spsc_audio.h"
)

status=0
checked=0
for pair in "${pairs[@]}"; do
  src="$ROOT/${pair%%:*}"
  dst="$ROOT/${pair#*:}"
  if [ ! -f "$src" ]; then
    echo "error: missing canonical shared shim ${pair%%:*}" >&2
    status=1
    continue
  fi
  checked=$((checked + 1))
  if [ "$MODE" = "check" ]; then
    if [ ! -f "$dst" ] || ! cmp -s "$src" "$dst"; then
      echo "DRIFT: ${pair#*:} does not match ${pair%%:*} (run ./scripts/sync_shims.sh)" >&2
      status=1
    fi
  else
    cp "$src" "$dst"
  fi
done

if [ "$checked" -eq 0 ]; then
  echo "error: no shared shims found under c_shared/" >&2
  exit 1
fi

if [ "$MODE" = "check" ]; then
  if [ "$status" -eq 0 ]; then
    echo "ok: $checked shared shim mirrors match c_shared/"
  fi
  exit "$status"
else
  echo "ok: synced $checked shared shim mirrors from c_shared/"
fi
