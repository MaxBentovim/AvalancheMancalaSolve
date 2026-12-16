# A separate threshold verifier

`verify.cpp` comes, unchanged, from an independent review of an earlier draft of the paper (see the
paper's statement on the use of AI tools). It shares no code with `src/avalanche.c` or
`src/reference.py`, and uses neither endgame tables nor a transposition table. On a fixed 14-slot
board (both rows and both stores) it asks whether a named player can force at least a given score,
trying that player's moves one at a time against every reply of the opponent. When either side is
empty the game ends and each player banks their own side; on six-pit boards this end rule gives the
same values as ours (Corollary 1 of the paper).

```sh
g++ -std=c++17 -O3 -o verify verify.cpp
./verify 4    # Avalanche(6,4): the pie-rule draw after the opening 2 1 1 1 2 4 6 2 (24 each),
              # the 45-seed bound after the 26-move opening that banks 43, and 3 seeds for the
              # second player from the start: 45 to 3
./verify 6    # Avalanche(6,6): the pie-rule draw after the 15-move certificate opening (36 each),
              # and 69 seeds for the first player after the 35-move opening that ends the game 69-3
```

A failed claim stops the program with a nonzero exit status. Recorded outputs are
`results/review_verifier_6x4.txt` and `results/review_verifier_6x6.txt`. Distributed with this
package under its MIT licence.
