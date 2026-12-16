#!/usr/bin/env bash
# Reproduces the game values, opening statistics, tables and figure of the paper "Solving Avalanche
# Mancala" into ./results-new, for comparison with the archived outputs in ./results. CMancala's
# outputs are reproduced only with the third option below; the failures of the version 1.0 solver
# (results/crosscheck_release-1.0-solver.txt) are archived only.
#
#   ./reproduce.sh            checks, the standard game and opening statistics (about 20 minutes on one core)
#   ./reproduce.sh full       also the board-size grid, pie-rule runs and rule variants (about two hours more)
#   ./reproduce.sh cmancala   also the third-party check with CMancala (needs git, cmake, network)
#
# Needs a C compiler, a C++17 compiler (for the two separate verifiers) and Python 3, with matplotlib for the
# figure only. Peak memory about 4 GB. Every check exits nonzero when it fails, and so does the solver
# when one of its self-checks fails; the script then stops at once.
set -euo pipefail
cd "$(dirname "$0")"
OUT=results-new
mkdir -p "$OUT"
gcc -O3 -march=native -Wall -o avalanche src/avalanche.c -lpthread
g++ -std=c++17 -O3 -o verify external/review-verifier/verify.cpp
g++ -std=c++17 -O3 -o threshold external/review-threshold/threshold.cpp

echo "== 1. Lemma checks (exhaustive, small boards)"
python3 -I scripts/check_lemmas.py | tee "$OUT/lemma_checks.txt"

echo "== 2. Pair-strategy checks: Proposition 1 (exhaustive, small boards)"
python3 -I scripts/check_pairs.py src | tee "$OUT/pair_checks.txt"

echo "== 3. C solver against the independent Python reference (small boards, all rule variants, stress settings)"
python3 -I scripts/crosscheck.py ./avalanche src | tee "$OUT/crosscheck.txt"

echo "== 4. Every opening and certificate quoted in the paper, replayed by the Python reference"
python3 -I scripts/verify_openings.py src | tee "$OUT/verify_openings.txt"

echo "== 5. The separate threshold verifier (45-3, the pie-rule draws of 6x4 and 6x6, the 69-seed opening)"
./verify 4 | tee "$OUT/review_verifier_6x4.txt"
./verify 6 | tee "$OUT/review_verifier_6x6.txt"

echo "== 5b. The second threshold verifier (every value and pie-rule draw, the first moves of 16 boards,"
echo "       the 6x4 opening endings; about 2.5 minutes)"
./threshold draws | tee "$OUT/threshold_draws.txt"
./threshold witnesses | tee "$OUT/threshold_witnesses.txt"
for m in 4 5 6; do
    for n in 1 2 3 4 5 6; do
        if [ "$m" = 6 ] && [ "$n" -gt 4 ]; then break; fi
        ./threshold firsts "$m" "$n" || exit 1
    done
done | tee "$OUT/threshold_firsts.txt"
./threshold standard | tee "$OUT/threshold_standard.txt"

echo "== 6. The standard game: value, first moves, principal variation, opening statistics"
./avalanche -p 6 -k 4 -t 20 --opening --pv | tee "$OUT/standard_game.txt"

echo "== 6b. The position after the pie-rule balancing opening (second player to move, 17 seeds banked)"
./avalanche -p 6 -k 4 -t 20 --pos "1 8 4 1 5 2 0 0 6 2 1 1" | tee "$OUT/pie_position.txt"

echo "== 7. Opening-turn statistics for the large boards (fast, no solving)"
scripts/openings.sh ./avalanche "$OUT"
python3 -I scripts/check_openings.py src "$OUT" | tee "$OUT/opening_check.txt"

if [ "${1:-}" = "full" ] || [ "${1:-}" = "cmancala" ]; then
    echo "== 8. Board-size grid"
    scripts/grid.sh ./avalanche "$OUT"
    echo "== 9. Pie rule and opening statistics"
    scripts/pie.sh ./avalanche "$OUT"
    python3 scripts/make_figure.py "$OUT/pie_p6.txt" "$OUT/figure2.pdf"
    echo "== 10. Rule variants of the standard game"
    scripts/variants.sh ./avalanche "$OUT"
    python3 scripts/make_tables.py "$OUT" "$OUT"
    python3 -I scripts/check_openings.py src "$OUT" | tee "$OUT/opening_check.txt"
fi
if [ "${1:-}" = "cmancala" ]; then
    echo "== 11. CMancala"
    cmancala/run_cmancala.sh cmancala-work "$OUT/cmancala" 1 2 3 4 5
    python3 -I cmancala/compare.py "$OUT/cmancala" "$OUT" 1,2,3,4,5 | tee "$OUT/cmancala_check.txt"
fi
echo "Done. Compare $OUT with results/."
