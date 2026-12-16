# Changes from version 1.3 to 1.4

The first public release, as the GitHub repository MaxBentovim/AvalancheMancalaSolve. No program or
result changes.

* The repository now holds the paper: `paper/` has the PDF, its LaTeX source, the generated table
  bodies, Fig. 2 and a README on building it.
* Authorship: the paper and `CITATION.cff` name the authors as "Claude Opus 5.5, as prompted by Max
  Bentovim". The paper's statement on the use of AI tools says who did what; it has no affiliation or
  email.
* The paper's data statement points to the repository.
* `README.md` is now the repository's front page: results, authorship, contents, how to reproduce,
  the index of `results/` and the history of the versions.
* `CITATION.cff`: the new authorship, version 1.4.0, the repository's address and the paper as the
  preferred citation; Zenodo takes the release's metadata from it.
* `.gitignore` (new): the programs that `reproduce.sh` builds, its outputs and LaTeX build files.

# Changes from version 1.2 to 1.3

A third assessment of the paper, of revision 1.2, found no error in its values or counts. It supplied a
second separate verifier and proposed narrower wording for several claims. The solver is unchanged.

## Checks

* `external/review-threshold/threshold.cpp` (new): the third assessment's threshold verifier,
  unchanged, with a README. It shares no code with the solver or the Python reference, uses no endgame
  tables, and stores lower and upper bounds on the seeds still to be won under full keys (the pit
  contents and the player to move). It confirms every pie-rule draw of the 18-board grid from one
  balancing opening per board; the values of Avalanche(6,5) and (6,6) from openings that secure 57 and
  69 seeds, with Corollary 4 for the upper bound; every first-move value of the other 16 boards; and,
  for the standard game, 26,286 opening move sequences, 24,347 distinct endings and their outcomes:
  23,832 wins, 106 draws and 409 losses for the first player, 172 endings at the full 45 and none at 46.
  Its four outputs, `results/threshold_draws.txt`, `threshold_witnesses.txt`, `threshold_firsts.txt` and
  `threshold_standard.txt`, are identical to those that came with the assessment.
* `reproduce.sh`: builds the verifier and runs its four checks (new step 5b, about 2.5 minutes).

## Tables and descriptions

* `scripts/make_tables.py`: the last column of the board-size table now gives each board's value when
  the swap is offered only after an opening turn that leaves the game unfinished ("Live swap"), in
  place of the pie-rule values, all 0, which the table's caption now states. The script stops if a
  pie-rule value is not 0, and checks the new column against the opening statistics.
* `scripts/check_openings.py`: its description now says that it visits every distinct decision position
  of the opening turn, since it merges paths that reach the same position; it said that it walks every
  move sequence. The program is otherwise unchanged.
* `reproduce.sh` and `README.md` no longer claim to regenerate every number in the paper: they reproduce
  its game values, opening statistics, tables and figure, CMancala's outputs only with the third option
  of `reproduce.sh`, and the failures of the version 1.0 solver are archived only. The default run of
  `reproduce.sh` now takes about 20 minutes.
* `README.md` describes version 1.3, both verifiers and the new outputs; `CITATION.cff` gives version
  1.3.0.

## Results

No value, count or node count changes. The outputs in `results/` are those of version 1.2, plus the
four `threshold_*.txt` files.

# Changes from version 1.1 to 1.2

A second review of the paper, of revision 1.1, found that the opening-turn counts were off on two boards.

## Solver (`src/avalanche.c`)

* **Opening endings counted once.** An opening turn can end in two ways: a pass, after which the board
  is turned round to the next player's view, or a store landing that leaves the first player's side
  empty, after which it keeps the first player's view. Both traversals of the opening turn
  (`open_stats_dfs` for the opening statistics, `open_dfs` for the pie rule) keyed the two orientations
  differently, so a board reached both ways counted twice: 4 boards of Avalanche(5,6) and 150 of
  Avalanche(6,6). Every end board now has one key (`new_ending`). The fix follows the review's patch;
  under the mover end rule, where the two ways of ending differ in substance, they stay apart.
  Avalanche(5,6) now has 96,944 distinct endings (96,948 in 1.1) and Avalanche(6,6) 5,239,137
  (5,239,287). No game value changes: the boards counted twice had identical outcomes.
* **No decision points at finished games.** The pie-rule traversal counted a state at which the first
  player could no longer move as a decision point (9,591 for Avalanche(6,4), against the 9,583 of the
  opening statistics). Both traversals now count 9,583.
* **The pie rule without a swap after a finished game.** With `--pie`, the solver also prints the first
  player's margin when no swap is offered once the opening turn has ended the game, the number of
  endings that finish the game and the best of them, and an opening that achieves the value. With
  `--opening`, it prints the number of endings that finish the game and the best of their margins.
* **A full hash set is a failure.** When the hash set of the opening analysis fills up, the solver now
  prints `CHECK FAILED` and exits with status 3; in 1.1 it printed that the analysis was skipped and
  exited with status 0 (`-p 4 -k 3 -t 9 --tt 5 --hash 4 --pie --opening`, the review's example). No
  archived output was affected.
* New self-checks: the value without a swap after a finished game lies between the pie-rule value and
  the game's value, and no game-ending opening beats the game's value.

## Checks

* `scripts/check_openings.py` (new): an enumerator of the opening turn written independently of the
  solver, over physical boards, compared with every opening count in the outputs (decision points,
  endings, largest bank, game-ending openings and the best of them) and with the value without a swap
  after a finished game. Exit status 1 on any mismatch. The review's own enumerator, which is not in
  this package, gives the same counts on all 18 boards.
* `scripts/verify_openings.py`: replays a game-ending opening of Avalanche(6,4) that banks 41 and ends
  the game 41-7.
* `reproduce.sh`: runs `check_openings.py`.

## Results

* Every output in `results/` except CMancala's transcripts and `crosscheck_release-1.0-solver.txt`
  was produced anew with version 1.2. Against version 1.1: the endings of Avalanche(5,6) and (6,6)
  change as above, wherever they are printed (`grid_p5.txt`, `pie_p5.txt`, `grid_p6_k6.txt`,
  `opening_p6_k6.txt`); the pie-rule runs print the decision points of the opening statistics; the new
  lines appear; one 5x6 pie-rule distribution loses the 4 duplicates. Every value, first-move value,
  pie-rule value and search node count is as in 1.1. Only run times differ otherwise.
* New output: `opening_check.txt`.

# Changes from version 1.0 to 1.1

## Solver (`src/avalanche.c`)

* **Transposition-table defect corrected.** In `ab()`, a node wrote its bounds through a pointer to the
  slot it had found on entry. When the search below the node had reused that slot for another position,
  the bounds were filed under that position's key. The node now looks its key up again before it
  writes. A review of an earlier draft of the paper found the defect, with this example:
  `./avalanche -p 4 -k 3 -t 9 --tt 5` printed +27 in version 1.0, more than the 24 seeds allow, and
  prints +20 now, as the Python reference does.
* **Self-checks.** On every board the solver now checks that the value equals the best first-move value,
  that every margin lies within the number of seeds and has its parity, that a principal variation ends
  with the value as its score, that no largest-bank opening beats the value, and, under the pie rule, that
  the best of all the opening-turn endings has exactly the game's value. A failed check prints `CHECK FAILED` and sets exit status 3; a passed set prints a
  `checks:` line.
* **`--pv` final stores.** At the end of a principal variation each player is now credited with their
  own side under every end rule. Under the immediate rule version 1.0 could print wrong final stores
  when the mover's side was not empty; no number in the paper came from such a line.

## Checks

* `scripts/crosscheck.py`: 576 comparisons instead of 192. It adds the rule that long sowings skip
  their starting pit, and a stress setting with tables of at most 2 seeds and a 16-entry transposition
  table. Exit status 1 on any failure. Version 1.1 passes all 576; the version 1.0 solver fails 15, all
  in the stress setting (`results/crosscheck_release-1.0-solver.txt`).
* `scripts/check_pairs.py` (new): exhaustive checks of Proposition 1, the pair strategy, lap by lap on
  1,718,140 picks and against the solved values of 22,139 positions.
* `scripts/verify_openings.py`: replays the two new certificates (the 25-move opening behind the
  search-free proof of 45-3, and the pie-rule certificate of Avalanche(6,6)), checks the board each
  opening leaves and its covered pairs, says when an opening ends the game, and exits with status 1 on
  any failure.
* `scripts/check_lemmas.py`: exit status 1 on any failure.
* `cmancala/compare.py`: exit status 1 on any failure, including a missing or unfinished output.
* `external/review-verifier/` (new): the review's separate threshold verifier in C++, unchanged.
* `scripts/grid.sh`: adds `consistency_p4_t24.txt`, the four-pit boards with smaller tables.
* `scripts/make_figure.py`: the x axis of Fig. 2 starts at -44 instead of -41, so that the tick labels
  at its lower left corner no longer touch.
* `scripts/make_tables.py`: shows the pie-rule value of Avalanche(6,6), 0, from its certificate, marked
  with a dagger, once `verify_openings.py` has replayed the certificate.
* `reproduce.sh`: runs under bash with `set -euo pipefail`, so a failed check stops it; runs the new
  checks and the separate verifier; runs CMancala with 1 to 5 seeds a pit, as the paper reports.

## Results

* Every output in `results/` was produced anew with version 1.1, apart from CMancala's outputs in
  `results/cmancala/`, which do not depend on our solver. Every value, first-move value, opening
  statistic and pie-rule value, and the node count of every search, is the same as in version 1.0;
  only run times differ. `machine.txt` records the machine, a 2.1 GHz Xeon; version 1.0 ran on a
  2.3 GHz one.
* Every result block now ends with the solver's `checks:` line.
* The `grid_*.txt` files now include the largest-bank lines that version 1.0 printed only in the
  `pie_*.txt`, `opening_*.txt` and `standard_game.txt` files, since its grid outputs came from an
  earlier build.
* New outputs: `pair_checks.txt`, `review_verifier_6x4.txt`, `review_verifier_6x6.txt`,
  `crosscheck_release-1.0-solver.txt`, `consistency_p4_t24.txt` and `machine.txt`.
* `crosscheck.txt` now holds 576 comparisons, `verify_openings.txt` adds the two certificates, and
  `cmancala_check.txt` compares CMancala's outputs with the version 1.1 results.

## Documentation

* `README.md`: the defect, the new files, and an index of the new outputs.
* `CITATION.cff`: version 1.1.0.
