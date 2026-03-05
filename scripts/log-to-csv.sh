#!/usr/bin/env bash
set -euo pipefail

usage() {
  cat <<'EOF'
Usage:
  scripts/log-to-csv.sh [INPUT_LOG|-] [OUTPUT_CSV|-]

Converts F99 logs to CSV by keeping only FPS lines and emitting:
  fps,min,max

Examples:
  scripts/log-to-csv.sh target/F99.LOG > target/fps.csv
  scripts/log-to-csv.sh target/F99.LOG target/fps.csv
  cat target/F99.LOG | scripts/log-to-csv.sh - -
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  usage
  exit 0
fi

input="${1:-}"; output="${2:-}"

src="/dev/stdin"
if [[ -n "$input" && "$input" != "-" ]]; then
  src="$input"
fi

if [[ "$src" != "/dev/stdin" && ! -f "$src" ]]; then
  echo "error: input file not found: $src" >&2
  exit 2
fi

if [[ -n "$output" && "$output" != "-" ]]; then
  exec >"$output"
fi

# Keep only FPS lines, strip optional [xxxx] prefix, and output as CSV: fps,min,max
# Handles variations in whitespace around ':' and commas.
sed -nE \
  -e 's/\r$//' \
  -e 's/^([[:space:]]*\[[0-9]+\][[:space:]]*)?FPS:[[:space:]]*([0-9]+(\.[0-9]+)?)\s*\(min:[[:space:]]*([0-9]+(\.[0-9]+)?),[[:space:]]*max:[[:space:]]*([0-9]+(\.[0-9]+)?)\).*/\2,\4,\6/p' \
  "$src"
