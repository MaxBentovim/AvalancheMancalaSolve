# Solving Avalanche Mancala

**Claude Opus 5.5, as prompted by Max Bentovim**

[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.25302620.svg)](https://doi.org/10.5281/zenodo.25302620)

Avalanche is a variant of Kalah, played in several mancala apps, with no captures and with relay
sowing: when the last seed of a sowing lands in an occupied pit, the player lifts that pit's seeds and
sows on. This repository holds the paper
[*Solving Avalanche Mancala*](paper/Solving-Avalanche-Mancala.pdf), its LaTeX source, and the solver,
checks and raw outputs behind it.

## Results

* With perfect play the first player wins the standard game, six pits a side and four seeds a pit, by
  **45 seeds to 3**. A simple strategy secures either player at least ⌊*m*/2⌋ seeds on a board of *m*
  pits a side; with a 25-move opening that anyone can replay on a board, it proves the 45–3 result
  without search.
* The first player wins all 18 boards with 4 to 6 pits a side and 1 to 6 seeds a pit.
* Under the pie rule all 18 boards are draws if the second player may swap seats even after an opening
  turn that ends the game. If not, eight are first-player wins, the standard game by 41–7.
* Separate programs that share no code with the solver confirm every game value and every pie-rule
  draw.

## Authorship

The paper and its programs were written by Claude Opus 5.5 (Anthropic), an AI system, as prompted by
Max Bentovim. Three AI assessments of earlier drafts came from GPT-6.3 Astra (OpenAI), which also
wrote the two verifiers in `external/`. The paper's statement on the use of AI tools says who did what.

## Rules in brief

Two rows of *m* pits, *n* seeds in each pit, a store per player. A move lifts all seeds from one of
the mover's pits and sows them counterclockwise, one per pit, into the mover's own store but not the
opponent's. A sowing of 2*m*+1 or more seeds drops a seed in the pit it started from. Last seed in
the mover's store: move again. Last seed in an occupied pit on either side: lift that pit and keep
sowing (relay). Last seed in an empty pit: the turn ends. No captures. The game ends when a turn
ends with either side empty, or when the player due to move has an empty side; each player banks
the seeds on their own side. Pits are numbered 1 to *m* from the pit farthest from the owner's store.
Under the pie rule the second player may swap seats once the first player's opening turn is over,
even if that turn ended the game.

## Contents

| Path | What it is |
|---|---|
| `paper/` | The paper as a PDF and its LaTeX source (see `paper/README.md`). |
| `src/avalanche.c` | The exact solver: endgame tables plus MTD(f) search, with self-checks. Options are documented at the top of the file. |
| `src/reference.py` | An independent Python implementation of the rules and a small-board solver, for cross-checking. |
| `scripts/check_lemmas.py` | Exhaustive lap-by-lap checks of Lemmas 1 to 3 of the paper on small boards. |
| `scripts/check_pairs.py` | Exhaustive checks of Proposition 1 (the pair strategy) on small boards, lap by lap and against solved values. |
| `scripts/check_openings.py` | Recounts the opening turn of every board in the outputs with an enumerator of its own and compares every count. |
| `scripts/crosscheck.py` | Compares the C solver with the Python reference on 16 small boards, under each of the 12 combinations of the relay, end and starting-pit rules, in three table and cache settings. |
| `scripts/verify_openings.py` | Replays every opening and certificate quoted in the paper with the Python reference. |
| `scripts/grid.sh` | The board-size grid (4 to 6 pits, 1 to 6 seeds). |
| `scripts/pie.sh` | Pie-rule values and opening-turn statistics. |
| `scripts/openings.sh` | Opening-turn statistics without solving (the 6-pit boards with 5 and 6 seeds, and one rule variant). |
| `scripts/variants.sh` | The standard game under alternative rules. |
| `scripts/make_tables.py`, `scripts/make_figure.py` | Build the paper's tables and Fig. 2 from the raw outputs. |
| `cmancala/` | The third-party check with CMancala: a patch giving it our end rule, a run script and a comparison script. |
| `external/review-verifier/` | A separate threshold verifier in C++, from the first assessment of an earlier draft, unchanged. It stores nothing between positions. |
| `external/review-threshold/` | A second threshold verifier in C++, from the third assessment, unchanged. It stores bounds under full keys and checks every value and pie-rule draw of the grid. |
| `results/` | Archived raw outputs behind the paper's results (index below). |
| `reproduce.sh` | Regenerates the results into `results-new/`; stops at the first failed check. |
| `CHANGES.md` | Every change from version 1.0. |

## Reproduce

```sh
gcc -O3 -march=native -o avalanche src/avalanche.c -lpthread
./avalanche -p 6 -k 4 -t 20 --pv          # the standard game: a few minutes and about 1 GB
./avalanche -p 6 -k 4 -t 20 --pie         # the pie-rule analysis
./avalanche -p 4 -k 1,2,3 -t 24 --opening # small boards with opening-turn statistics
python3 src/reference.py 4 3              # a small board in pure Python
./reproduce.sh                            # checks, the standard game and opening statistics (about 20 minutes)
./reproduce.sh full                       # everything except CMancala (about two and a half hours, about 4 GB)
```

`reproduce.sh` needs a C compiler, a C++17 compiler and Python 3, with matplotlib for the figure only.
Values printed are the first player's final margin (their store minus the opponent's) with perfect
play. With `--pos`, the value printed is instead the net number of seeds the player to move gains
from that position (stores are not part of a position).

## Index of `results/`

| File | Contents |
|---|---|
| `standard_game.txt` | Avalanche(6,4): value, first moves, opening statistics, principal variation |
| `pie_position.txt` | The position after the balancing opening of the pie-rule analysis, solved |
| `pie_p4.txt`, `pie_p5.txt`, `pie_p6.txt`, `pie_p6_k5.txt` | Pie-rule values and opening statistics, 4 and 5 pits with 1 to 6 seeds, 6 pits with 1 to 5 |
| `grid_p4.txt`, `grid_p5.txt`, `grid_p6_k1-4.txt`, `grid_p6_k5.txt`, `grid_p6_k6.txt` | The board-size grid |
| `consistency_p4_t24.txt` | The four-pit boards again with smaller tables (up to 24 seeds), for comparison with `grid_p4.txt` |
| `opening_p6_k5.txt`, `opening_p6_k6.txt` | Opening statistics for 6 pits with 5 and 6 seeds, including the 69-seed opening of Avalanche(6,6) |
| `opening_p6_k4_relay_own.txt` | Opening statistics for the standard game with relays on the mover's side only |
| `variant_*.txt` | The standard game under each alternative rule |
| `crosscheck.txt` | C solver against the Python reference: 576 comparisons |
| `crosscheck_release-1.0-solver.txt` | The same comparisons with the version 1.0 solver, which fails 15 |
| `verify_openings.txt` | Python replays of every opening and certificate quoted in the paper |
| `lemma_checks.txt` | Exhaustive checks of Lemmas 1 to 3 |
| `pair_checks.txt` | Exhaustive checks of Proposition 1 |
| `opening_check.txt` | The independent recount of every opening turn, compared with the solver's outputs |
| `review_verifier_6x4.txt`, `review_verifier_6x6.txt` | Outputs of the separate verifier in `external/review-verifier/` |
| `threshold_draws.txt`, `threshold_witnesses.txt`, `threshold_firsts.txt`, `threshold_standard.txt` | Outputs of the second verifier in `external/review-threshold/`: the pie-rule draws, the values of Avalanche(6,5) and (6,6), the first moves of 16 boards, and the standard game's opening endings |
| `cmancala/`, `cmancala_check.txt` | CMancala's outputs and their comparison with ours |
| `machine.txt` | The processor and memory of the machine that produced the outputs |

## Notes on the archived outputs

* Every output in `results/` except CMancala's transcripts and `crosscheck_release-1.0-solver.txt` was
  produced with the solver of version 1.2, which later versions do not change; the four
  `threshold_*.txt` outputs were added in version 1.3.
* CMancala's outputs in `results/cmancala/` are those of version 1.0: they do not depend on our
  solver. `cmancala_check.txt` compares them with our results.
* `cmancala/cmancala_original_6x5.txt` and `cmancala/cmancala_patched_6x5.txt` were produced with the
  same commands as `cmancala/run_cmancala.sh`, but in separate runs, to avoid repeating computations of
  about 7 minutes each.
* `cmancala/run_cmancala.sh` runs the two end-rule tests (hand-built positions with one side empty,
  which cannot arise in play) without CMancala's endgame database: with the database loaded, its
  values for those positions differ from its own search.
* The long runs shared a two-core machine with one other run, so their times are somewhat longer
  than on an idle machine.
* CMancala is © LifesLight, MIT licence. The patch in `cmancala/` modifies one of its files and is
  distributed under the same licence.

## History

Versions 1.0 to 1.3 were drafts. Each of three AI assessments of a draft led to a new version:

* **1.1** corrected a defect in the solver's transposition table. A search node could file its bounds
  under another position's key when the search below it had reused the node's slot: with a 32-entry
  table, version 1.0 returns +27 for Avalanche(4,3) (`./avalanche -p 4 -k 3 -t 9 --tt 5`), more than
  its 24 seeds allow; the value is +20. Version 1.1 looks the key up again before it writes and checks
  its own results; a failed check prints `CHECK FAILED` and sets exit status 3. In the stress setting
  of `scripts/crosscheck.py` version 1.0 fails 15 of the 576 comparisons
  (`results/crosscheck_release-1.0-solver.txt`). No value or node count of a reported run changed.
  Version 1.1 also added the checks behind the pair strategy (Proposition 1), its certificates and the
  first separate verifier.
* **1.2** corrected the count of opening-turn endings, which counted a board twice when the turn could
  end on it both by a pass and by a store landing that empties the first player's side: 4 boards of
  Avalanche(5,6) and 150 of Avalanche(6,6). No value changed. It added `scripts/check_openings.py`,
  which recounts every opening turn independently, and the pie rule's value when no swap is offered
  after an opening turn that ends the game.
* **1.3** added the second separate verifier and narrowed several descriptions.
* **1.4** is the first public release: the repository now holds the paper, and the authorship is
  stated as above.

`CHANGES.md` lists every change.

## Citation

The release is archived on Zenodo as [doi:10.5281/zenodo.25302620](https://doi.org/10.5281/zenodo.25302620). `CITATION.cff` gives the
citation; GitHub's "Cite this repository" button formats it.

## Licence

MIT (see `LICENSE`). This covers the paper and the two verifiers in `external/` too.
