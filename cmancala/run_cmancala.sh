#!/bin/sh
# Independent check with CMancala (https://github.com/LifesLight/CMancala, MIT licence), a mancala
# solver written by others. Its Avalanche mode follows our rules with the "immediate" end rule; by
# Corollary 1 of the paper it must give the same values as our default rules. The patch in this
# folder makes it use our turn-end rule instead, behind the compile-time flag USER_END_RULE.
#
# Usage: cmancala/run_cmancala.sh <work-dir> <output-dir> [seed counts...]   (default seeds: 1 2 3 4 5)
# Needs git, cmake and a C compiler. The game-value runs use CMancala's Avalanche endgame database for
# up to 20 stones ("egdb 20 --avalanche"), which it builds on first use and stores in an EGDB folder;
# each build runs in its own folder so the original and patched rules never share a database. The two
# end-rule tests start from hand-built positions with one side empty, which cannot arise in play; with
# the database loaded CMancala's values for them differ from its own search, so they run without it.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=$1; OUT=$2; shift 2
SEEDS=${*:-"1 2 3 4 5"}
COMMIT=1c8dbdae35ea5e1873271d54580486694f31390c
mkdir -p "$WORK" "$OUT"
OUT=$(cd "$OUT" && pwd)
cd "$WORK"
[ -d original ] || git clone https://github.com/LifesLight/CMancala original
git -C original checkout -q "$COMMIT"
[ -d patched ] || git clone -q original patched
git -C patched checkout -q "$COMMIT"
git -C patched diff --quiet || git -C patched checkout -q -- .
git -C patched apply "$HERE/user-end-rule.patch"
(mkdir -p original/build && cd original/build && cmake .. -DCMAKE_BUILD_TYPE=Release > /dev/null && make > /dev/null)
(mkdir -p patched/build && cd patched/build && cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-DUSER_END_RULE > /dev/null && make > /dev/null)

setup() {  # setup <seeds> <cache> [egdb]: CMancala's configuration commands, both players human
    printf "mode avalanche\nstones %s\nsolver local\ndepth 0\ntime 0\ncache %s\nbook false\n" "$1" "$2"
    [ "${3:-egdb}" = "egdb" ] && printf "egdb 20 --avalanche\n"
    printf "player 1 human\nplayer 2 human\nprogress false\nstart\nmenu\n"
}
for v in original patched; do
  (
    cd "$v"    # its EGDB folder is created here
    for k in $SEEDS; do   # value of every first move on the 6-pit board with k seeds a pit
        { setup "$k" 27; printf "analyze\nquit\n"; } | ./build/Mancala > "$OUT/cmancala_${v}_6x$k.txt"
    done
    # second player's moves after the balancing opening of the pie-rule analysis (P1 moves typed as pit numbers)
    { setup 4 27; printf "step\n2\n1\n1\n1\n2\n4\n6\n2\nmenu\nrender\nanalyze\nquit\n"; } | ./build/Mancala > "$OUT/cmancala_${v}_pie.txt"
    # a position where the end rules differ (opponent's side empty when the turn starts): first player to move
    { setup 1 20 none; printf "edit 1 1 0\nedit 1 2 0\nedit 1 3 0\nedit 1 4 0\nedit 1 5 3\nedit 1 6 1\n"
      printf "edit 2 1 0\nedit 2 2 0\nedit 2 3 0\nedit 2 4 0\nedit 2 5 0\nedit 2 6 0\nrender\nanalyze\nquit\n"; } \
        | ./build/Mancala > "$OUT/cmancala_${v}_endrule_p1.txt"
    # the same position mirrored, with the second player to move
    { setup 1 20 none; printf "edit 1 1 0\nedit 1 2 0\nedit 1 3 0\nedit 1 4 0\nedit 1 5 0\nedit 1 6 0\n"
      printf "edit 2 3 0\nedit 2 4 0\nedit 2 5 0\nedit 2 6 0\nedit 2 2 3\nedit 2 1 1\nswitch\nrender\nanalyze\nquit\n"; } \
        | ./build/Mancala > "$OUT/cmancala_${v}_endrule_p2.txt"
  )
done
echo "CMancala outputs written to $OUT"
