#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
LIST="${ROOT}/ci/prove_kernels.txt"

if [ ! -f "$LIST" ]; then
  echo "error: missing ${LIST}" >&2
  exit 1
fi

kernels=()
while IFS= read -r line || [ -n "$line" ]; do
  line="${line%%#*}"
  line="$(printf '%s' "$line" | tr -d '\r' | sed -E 's/^[[:space:]]+//; s/[[:space:]]+$//')"
  [ -z "$line" ] && continue
  kernels+=("$line")
done < "$LIST"

count="${#kernels[@]}"
if [ "$count" -lt 105 ]; then
  echo "::error::Expected >= 105 kernels in ci/prove_kernels.txt, found ${count}" >&2
  exit 1
fi

unique_count="$(printf '%s\n' "${kernels[@]}" | sort -u | wc -l | tr -d ' ')"
if [ "$unique_count" -ne "$count" ]; then
  echo "::error::Duplicate entries detected in ci/prove_kernels.txt (${unique_count} unique of ${count})" >&2
  exit 1
fi

echo "Verifying ${count} strict --prove kernels from ci/prove_kernels.txt"
for fn in "${kernels[@]}"; do
  out="$(blood profile "$fn" --prove)"
  echo "=== $fn ==="
  echo "$out"
  echo "$out" | grep -Eq '(^|[^0-9])[1-9][0-9]* proved([^0-9]|$)' || {
    echo "::error::No proved checks reported in $fn"
    exit 1
  }
  if echo "$out" | grep -Eq '(^|[^0-9])[1-9][0-9]* checked([^0-9]|$)'; then
    echo "::error::Proof regression (non-zero checked) in $fn"
    exit 1
  fi
  echo "$out" | grep -Eq '(^|[^0-9])0 checked([^0-9]|$)' || {
    echo "::error::Proof regression in $fn"
    exit 1
  }
done
echo "ok: ${count}/${count} kernels proved (>= 1 proved, 0 checked)"
