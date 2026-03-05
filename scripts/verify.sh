#!/usr/bin/env bash
set -euo pipefail

# Phase-0 verification script.
# Runs a stable baseline set of checks so refactor phases can be validated
# incrementally.

usage() {
  cat <<'EOF'
Usage: scripts/verify.sh [--no-build] [--no-unit] [--e2e]

Default: build + unit tests.

Options:
  --no-build   Skip scripts/build-f99.sh
  --no-unit    Skip scripts/run-tests.sh
  --e2e        Also run scripts/run-e2e-tests.sh (slow)
EOF
}

do_build=1
do_unit=1
do_e2e=0

for arg in "$@"; do
  case "$arg" in
    -h|--help)
      usage
      exit 0
      ;;
    --no-build)
      do_build=0
      ;;
    --no-unit)
      do_unit=0
      ;;
    --e2e)
      do_e2e=1
      ;;
    *)
      echo "Unknown arg: $arg" >&2
      usage >&2
      exit 2
      ;;
  esac
done

root_dir="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root_dir"

if [[ "$do_build" == "1" ]]; then
  echo "== Build F99 =="
  scripts/build-f99.sh
fi

if [[ "$do_unit" == "1" ]]; then
  echo "== Unit tests =="
  scripts/run-tests.sh
fi

if [[ "$do_e2e" == "1" ]]; then
  echo "== E2E tests =="
  scripts/run-e2e-tests.sh
fi

echo "OK"
