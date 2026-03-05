#!/usr/bin/env bash
set -euo pipefail

usage() {
  cat <<'EOF'
Usage:
  scripts/find-unused-code.sh [--locals] [--summary] [mapfile]

Reads an OpenWatcom .map file and reports symbols marked as:
  * unreferenced symbol
  + symbol only referenced locally

Examples:
  scripts/find-unused-code.sh target/f99.map
  scripts/find-unused-code.sh --summary target/f99.map
  scripts/find-unused-code.sh --locals --summary target/f99.map
EOF
}

include_locals=0
summary=0
mapfile="target/f99.map"

for arg in "$@"; do
  case "$arg" in
    -h|--help)
      usage
      exit 0
      ;;
    --locals)
      include_locals=1
      ;;
    --summary)
      summary=1
      ;;
    *)
      mapfile="$arg"
      ;;
  esac
done

if [[ ! -f "$mapfile" ]]; then
  echo "Map file not found: $mapfile" >&2
  exit 2
fi

awk -v include_locals="$include_locals" -v summary="$summary" '
BEGIN {
  module = "(unknown)";
  total = 0;
}

# Track current module header
/^Module: / {
  module = substr($0, 9);
  next;
}

# Match symbol lines (address in field 1, optional * or + suffix)
$1 ~ /^[0-9A-Fa-f]{4}:[0-9A-Fa-f]{4}[*+]?$/ {
  addr = $1;
  mark = "";
  last = substr(addr, length(addr), 1);
  if (last == "*" || last == "+") {
    mark = last;
    addr = substr(addr, 1, length(addr) - 1);
  }

  if (mark == "*" || (include_locals == 1 && mark == "+")) {
    sym = "";
    for (i = 2; i <= NF; i++) {
      sym = sym $i (i < NF ? OFS : "");
    }

    if (summary == 1) {
      counts[module]++;
      total++;
    } else {
      print module "\t" addr "\t" mark "\t" sym;
    }
  }
  next;
}

END {
  if (summary == 1) {
    print "Unused symbol summary:";
    for (m in counts) {
      printf "%5d  %s\n", counts[m], m;
    }
    print "-----";
    printf "%5d  total\n", total;
  }
}
' "$mapfile" | {
  if [[ "$summary" -eq 1 ]]; then
    cat
  else
    # Stable-ish output: group by module then address
    sort -k1,1 -k2,2 |  grep target
  fi
}
