#!/bin/sh
# The standard game, Avalanche(6,4), under each alternative rule (the rule-variant table of the paper).
# Usage: scripts/variants.sh [path-to-avalanche-binary] [output-directory]
set -e
BIN=${1:-./avalanche}
OUT=${2:-results}
mkdir -p "$OUT"
stamp() { date -u +%Y-%m-%dT%H:%M:%SZ; }
run() {
    f="$OUT/$1"; shift
    echo "# started $(stamp): $BIN $*" > "$f"
    "$BIN" "$@" >> "$f"
    echo "# finished $(stamp)" >> "$f"
}
run variant_end_mover.txt     -p 6 -k 4 -t 20 --end mover --pv
run variant_end_immediate.txt -p 6 -k 4 -t 20 --end immediate --pv
run variant_relay_own.txt     -p 6 -k 4 -t 20 --relay own --pv
run variant_skip_origin.txt   -p 6 -k 4 -t 20 --skip-origin --pv
