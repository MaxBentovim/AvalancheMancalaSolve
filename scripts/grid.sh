#!/bin/sh
# Solves every board with 4, 5 or 6 pits a side and 1 to 6 seeds a pit under the default rules
# (relay on both sides, game ends when a turn ends with a side empty), with opening-turn statistics.
# Usage: scripts/grid.sh [path-to-avalanche-binary] [output-directory]
# Peak memory is about 3 GB (the 6-pit run with tables up to 24 seeds).
set -e
BIN=${1:-./avalanche}
OUT=${2:-results}
mkdir -p "$OUT"
stamp() { date -u +%Y-%m-%dT%H:%M:%SZ; }
run() {  # run <output-file> <args...>
    f="$OUT/$1"; shift
    echo "# started $(stamp): $BIN $*" > "$f"
    "$BIN" "$@" >> "$f"
    echo "# finished $(stamp)" >> "$f"
}
run grid_p6_k1-4.txt -p 6 -k 1,2,3,4 -t 20 --opening --pv
run grid_p4.txt      -p 4 -k 1,2,3,4,5,6 -t 40 --opening
run consistency_p4_t24.txt -p 4 -k 1,2,3,4,5,6 -t 24   # the same boards with smaller tables, for consistency
run grid_p5.txt      -p 5 -k 1,2,3,4,5,6 -t 28 --opening
run grid_p6_k5.txt   -p 6 -k 5 -t 24 --tt 26 --opening
run grid_p6_k6.txt   -p 6 -k 6 -t 24 --tt 26 --opening   # about an hour
