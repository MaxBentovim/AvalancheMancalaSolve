# A second threshold verifier

`threshold.cpp` comes, unchanged, from a third assessment of the paper, made on its revision 1.2 (see
the paper's statement on the use of AI tools). Like `external/review-verifier/verify.cpp`, it shares
no code with `src/avalanche.c` or `src/reference.py` and uses no endgame tables. On a fixed board
with both rows and both stores it asks whether the first player can force at least a given final
score, trying the first player's moves one at a time against every reply. Unlike the first verifier
it stores bounds: for each position, keyed by the full pit contents and the player to move, it keeps
a lower and an upper bound on the seeds that the first player can still win, which do not depend on
the stores. When either side is empty the game ends and each player banks their own side; this gives
the same values as our turn-end rule (Corollary 1 of the paper).

```sh
g++ -std=c++17 -O3 -o threshold threshold.cpp
./threshold draws        # all 18 boards: after one balancing opening per board, the first player
                         # can force exactly half the seeds, so each board is a pie-rule draw
./threshold witnesses    # Avalanche(6,5) and (6,6): openings that secure 57 and 69 seeds, which
                         # with Corollary 4 (the second player can secure 3) are the exact values
./threshold firsts M N   # every first move of Avalanche(M,N), for the 16 boards other than (6,5)
                         # and (6,6): the final margin in the paper, and not one seed more
./threshold standard     # Avalanche(6,4): all 26,286 opening-turn move sequences and their 24,347
                         # distinct endings, sorted into 23,832 wins, 106 draws and 409 losses for
                         # the first player, with 172 endings at the full 45 and none at 46
```

The margins, openings and counts that it tests are written into the source, transcribed from this
package's results; a claim that fails stops the program with a nonzero exit status. `standard` uses
about 1 GiB of memory and prints its progress to standard error. On the machine of
`results/machine.txt` the four checks take about 2½ minutes in all. `reproduce.sh` runs them (its
step 5b); the recorded outputs are `results/threshold_draws.txt`, `results/threshold_witnesses.txt`,
`results/threshold_firsts.txt` and `results/threshold_standard.txt`. Distributed with this package
under its MIT licence.
