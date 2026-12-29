#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

bash scripts/sync_shims.sh --check

LIST="ci/prove_kernels.txt"
if [ ! -f "$LIST" ]; then
  echo "::error::Missing ${LIST}" >&2
  exit 1
fi

kernel_count="$(grep -vE '^[[:space:]]*(#|$)' "$LIST" | wc -l | tr -d ' ')"
unique_count="$(grep -vE '^[[:space:]]*(#|$)' "$LIST" | sed -E 's/^[[:space:]]+//; s/[[:space:]]+$//' | sort -u | wc -l | tr -d ' ')"
if [ "$kernel_count" -lt 92 ]; then
  echo "::error::Expected >= 92 kernels in ${LIST}, found ${kernel_count}" >&2
  exit 1
fi
if [ "$unique_count" -ne "$kernel_count" ]; then
  echo "::error::Duplicate entries in ${LIST} (${unique_count} unique of ${kernel_count})" >&2
  exit 1
fi
echo "ok: ${LIST} has ${kernel_count} unique kernels"

expected_ver=""
for manifest in pkg/*/package.blood; do
  ver="$(sed -nE 's/^[[:space:]]*version:[[:space:]]*"([^"]+)".*/\1/p' "$manifest" | head -n 1)"
  if [ -z "$ver" ]; then
    echo "::error::Missing version in ${manifest}" >&2
    exit 1
  fi
  if [ -z "$expected_ver" ]; then
    expected_ver="$ver"
  elif [ "$ver" != "$expected_ver" ]; then
    echo "::error::Version mismatch in ${manifest}: got ${ver}, expected ${expected_ver}" >&2
    exit 1
  fi
done
echo "ok: all pkg/*/package.blood manifests match version ${expected_ver}"

pure_pkgs=(
  fletch
  fletch_core
  fletch_2d
  fletch_3d
  fletch_physics2d
  fletch_physics3d
  fletch_audio
  fletch_ui
  fletch_vk
  fletch_metal_core
)
for pkg in "${pure_pkgs[@]}"; do
  manifest="pkg/${pkg}/package.blood"
  if [ ! -f "$manifest" ]; then
    echo "::error::Missing pure package manifest ${manifest}" >&2
    exit 1
  fi
  grep -Eq '^[[:space:]]*caps:[[:space:]]*\[\][[:space:]]*$' "$manifest" || {
    echo "::error::Pure package ${manifest} must declare caps: []" >&2
    exit 1
  }
  grep -Eq '^[[:space:]]*test_caps:[[:space:]]*\[\][[:space:]]*$' "$manifest" || {
    echo "::error::Pure package ${manifest} must declare test_caps: []" >&2
    exit 1
  }
  if grep -Eq '^[[:space:]]*ffi:' "$manifest"; then
    echo "::error::Pure package ${manifest} must not declare an ffi: block" >&2
    exit 1
  fi
done
echo "ok: all ${#pure_pkgs[@]} pure packages enforce caps: [], test_caps: [], zero ffi:"

bash -n scripts/sync_shims.sh scripts/build-site-wasm.sh scripts/verify_prove_kernels.sh scripts/check_ci_invariants.sh
echo "ok: shell script syntax verified"

if ls docs/ADVERSARIAL-REVIEW-*.md docs/GAP-AUDIT-*.md docs/RAYLIB-PARITY-SPIKE.md >/dev/null 2>&1; then
  echo "::error::Internal audit/progress-note docs are forbidden under docs/" >&2
  exit 1
fi
echo "ok: no internal audit/progress-note docs in docs/"

# Guard against stale/fabricated doc symbols re-entering README, docs, or authored site sources.
if grep -rnE --exclude='api-*.json' 'CollisionFilter\.SOLID|source:[[:space:]]*\.Std\b|PulseAudio\(|CapsuleMover|307k tri gpu|spawn_body|TerraGame|draw_casters|: mut [A-Z]|fletch_audio\.Headless\.Audio([^ (A-Za-z0-9_]|$)' README.md docs/ site/src/ >/dev/null 2>&1; then
  echo "::error::Stale/non-existent API token found in documentation:" >&2
  grep -rnE --exclude='api-*.json' 'CollisionFilter\.SOLID|source:[[:space:]]*\.Std\b|PulseAudio\(|CapsuleMover|307k tri gpu|spawn_body|TerraGame|draw_casters|: mut [A-Z]|fletch_audio\.Headless\.Audio([^ (A-Za-z0-9_]|$)' README.md docs/ site/src/ >&2
  exit 1
fi
echo "ok: no stale/fabricated API tokens in docs or site"

# Verify verification.md and BENCHMARKS.md stay synced with site/src/data/web-host-sizes.json.
if command -v node >/dev/null 2>&1; then
  node --input-type=module -e '
    import fs from "node:fs";
    const sz = JSON.parse(fs.readFileSync("site/src/data/web-host-sizes.json", "utf8"));
    const fmt = (n) => n.toLocaleString("en-US");
    const initStr = fmt(sz.initialWebGpuBytes) + " B";
    const totStr = fmt(sz.totalBytes) + " B";
    for (const p of ["site/src/content/docs/verification.md", "docs/BENCHMARKS.md"]) {
      const txt = fs.readFileSync(p, "utf8");
      if (!txt.includes(initStr) || !txt.includes(totStr)) {
        console.error(`::error::${p} out of sync with web-host-sizes.json (expected ${initStr} and ${totStr})`);
        process.exit(1);
      }
    }
    console.log(`ok: verification.md and BENCHMARKS.md match web-host-sizes.json (${initStr} / ${totStr})`);
  '
fi

# Verify every fletch_win_* FFI symbol declared in win_ffi.blood has a C declaration in fletch_win.h.
missing_win_syms="$(grep -oE '"fletch_win_[a-z0-9_]+"' pkg/fletch_win/win_ffi.blood | tr -d '"' | sort -u | while read -r sym; do
  grep -qE "\\b${sym}\\s*\\(" pkg/fletch_win/win/fletch_win.h || echo "$sym"
done)"
if [ -n "$missing_win_syms" ]; then
  echo "::error::Missing declarations in pkg/fletch_win/win/fletch_win.h: ${missing_win_syms}" >&2
  exit 1
fi
echo "ok: fletch_win.h declares every win_ffi.blood symbol"

if command -v node >/dev/null 2>&1; then
  node site/scripts/gen-api-docs.mjs --check --require-type-docs
elif [ -n "${CI:-}" ]; then
  echo "::error::node is required in CI to verify API docs and web-host-sizes.json" >&2
  exit 1
fi
