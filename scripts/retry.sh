#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 3 ]; then
  echo "usage: retry.sh <attempts> <delay_seconds> <command> [args...]" >&2
  exit 2
fi

attempts="$1"
delay="$2"
shift 2

if ! [[ "$attempts" =~ ^[1-9][0-9]*$ ]] || ! [[ "$delay" =~ ^[0-9]+$ ]]; then
  echo "error: attempts must be >= 1 and delay_seconds must be >= 0" >&2
  exit 2
fi

i=1
while true; do
  if "$@"; then
    exit 0
  fi
  rc=$?
  if [ "$i" -ge "$attempts" ]; then
    echo "error: command failed after ${attempts} attempts (exit ${rc}): $*" >&2
    exit "$rc"
  fi
  sleep_s=$((delay * i))
  echo "warning: attempt ${i}/${attempts} failed (exit ${rc}); retrying in ${sleep_s}s: $*" >&2
  sleep "$sleep_s"
  i=$((i + 1))
done
