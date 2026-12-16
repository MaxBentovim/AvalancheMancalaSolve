#!/bin/sh
# Opening-turn statistics without solving the game (fast): the 6-pit boards with 5 and 6 seeds, and the
# standard game with relays on the mover's own side only. For Avalanche(6,6) this gives the 69-seed
# opening that ends the game 69-3.
# Usage: scripts/openings.sh [path-to-avalanche-binary] [output-directory]
set -e
BIN=${1:-./avalanche}
OUT=${2:-results}
mkdir -p "$OUT"
run() {
    f="$OUT/$1"; shift
    echo "# $BIN $*" > "$f"
    "$BIN" "$@" >> "$f"
}
run opening_p6_k5.txt -p 6 -k 5 -t 16 --no-solve --opening
run opening_p6_k6.txt -p 6 -k 6 -t 16 --no-solve --opening
run opening_p6_k4_relay_own.txt -p 6 -k 4 -t 16 --relay own --no-solve --opening
