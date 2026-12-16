#!/bin/sh
# Pie-rule values (every distinct ending of the opening turn, solved) for the boards where this is
# feasible, plus opening-turn statistics. The 6-pit output feeds Fig. 2 and Sect. 5.2 of the paper.
# Usage: scripts/pie.sh [path-to-avalanche-binary] [output-directory]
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
run pie_p6.txt -p 6 -k 1,2,3,4 -t 20 --pie --opening
run pie_p4.txt -p 4 -k 1,2,3,4,5,6 -t 40 --pie --opening
run pie_p5.txt -p 5 -k 1,2,3,4,5,6 -t 28 --pie --opening
run pie_p6_k5.txt -p 6 -k 5 -t 22 --tt 25 --hash 22 --pie
