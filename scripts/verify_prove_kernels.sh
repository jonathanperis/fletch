#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
LIST="${ROOT}/ci/prove_kernels.txt"

if [ ! -f "$LIST" ]; then
  echo "error: missing ${LIST}" >&2
  exit 1
fi

kernels=()
exp_proved=()
exp_loop=()
while IFS= read -r raw_line || [ -n "$raw_line" ]; do
  comment=""
  case "$raw_line" in
    *"#"*) comment="${raw_line#*#}" ;;
  esac
  line="${raw_line%%#*}"
  line="$(printf '%s' "$line" | tr -d '\r' | sed -E 's/^[[:space:]]+//; s/[[:space:]]+$//')"
  [ -z "$line" ] && continue
  kernels+=("$line")
  ep="$(printf '%s' "$comment" | sed -nE 's/.*proved=([0-9]+).*/\1/p')"
  el="$(printf '%s' "$comment" | sed -nE 's/.*loop=([0-9]+(\.[0-9]+)?)%.*/\1/p')"
  exp_proved+=("$ep")
  exp_loop+=("$el")
done < "$LIST"

count="${#kernels[@]}"
if [ "$count" -lt 105 ]; then
  echo "::error::Expected >= 105 kernels in ${LIST}, found ${count}" >&2
  exit 1
fi

unique_count="$(printf '%s\n' "${kernels[@]}" | sort -u | wc -l | tr -d ' ')"
if [ "$unique_count" -ne "$count" ]; then
  echo "::error::Duplicate entries detected in ${LIST} (${unique_count} unique of ${count})" >&2
  exit 1
fi

echo "Verifying ${count} strict --prove kernels from ci/prove_kernels.txt"
for idx in "${!kernels[@]}"; do
  fn="${kernels[$idx]}"
  ep="${exp_proved[$idx]}"
  el="${exp_loop[$idx]}"
  out="$(blood profile "$fn" --prove)"
  echo "=== $fn ==="
  echo "$out"
  if echo "$out" | grep -Eqi '(^|[^0-9])[1-9][0-9]*[[:space:]]+(assumed|failed|unproved|unknown)\b'; then
    echo "::error::Non-zero assumed/failed/unproved/unknown checks in $fn"
    exit 1
  fi
  summary="$(echo "$out" | grep -Eo '[0-9]+ proved, [0-9]+ checked \([0-9]+(\.[0-9]+)?% loop-proved\)' | tail -n 1 || true)"
  if [ -z "$summary" ]; then
    echo "::error::Missing '<N> proved, <M> checked (<P>% loop-proved)' summary in $fn"
    exit 1
  fi
  proved_n="$(printf '%s' "$summary" | sed -nE 's/^([0-9]+) proved.*/\1/p')"
  checked_n="$(printf '%s' "$summary" | sed -nE 's/.*proved, ([0-9]+) checked.*/\1/p')"
  loop_pct="$(printf '%s' "$summary" | sed -nE 's/.*\(([0-9]+(\.[0-9]+)?)% loop-proved\).*/\1/p')"
  if [ "$proved_n" -lt 1 ]; then
    echo "::error::No proved checks reported in $fn"
    exit 1
  fi
  if [ "$checked_n" -ne 0 ]; then
    echo "::error::Proof regression (${checked_n} checked) in $fn"
    exit 1
  fi
  if printf '%s' "$loop_pct" | grep -Eq '^0(\.0+)?$' && [ "$proved_n" -lt 3 ]; then
    echo "::error::Likely trivial wrapper kernel in $fn (${proved_n} proved, ${loop_pct}% loop-proved)"
    exit 1
  fi
  if echo "$out" | grep -q '^\[LOOP\]' && [ "$loop_pct" != "100.0" ] && [ "$loop_pct" != "100" ]; then
    echo "::error::Loop-containing kernel not 100.0% loop-proved in $fn (${loop_pct}%)"
    exit 1
  fi
  if [ -n "$ep" ] && [ "$proved_n" != "$ep" ]; then
    echo "::error::Stale proved count in ci/prove_kernels.txt for $fn (expected proved=${ep}, got ${proved_n})"
    exit 1
  fi
  if [ -n "$el" ] && [ "$loop_pct" != "$el" ]; then
    echo "::error::Stale loop pct in ci/prove_kernels.txt for $fn (expected loop=${el}%, got ${loop_pct}%)"
    exit 1
  fi
done
echo "ok: ${count}/${count} kernels proved (0 checked, 0 assumed/failed, loop-proved & counts synced)"
