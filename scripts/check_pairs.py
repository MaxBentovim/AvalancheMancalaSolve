"""Exhaustive checks of the pair strategy (Proposition 1 of the paper) on small boards.

Pair each player's pits from their store outwards: (P, P-1), (P-2, P-3), ..., with pit 1 left over
when P is odd. A pair is covered when at least one of its pits holds a seed. Proposition 1: a player
whose store holds s seeds and whose row has c covered pairs can secure a final score of at least s + c
by always moving from the occupied pit nearest their store.

Part 1. For every position with up to N seeds (reachable or not) and every legal pick, the pick is
played one lap at a time (a lap = the seeds lifted from one pit, sown one by one) under the default
rules (relay on both sides), and two claims of the proof are tested:

  O (opponent's cover kept)  no pair of the opponent's that is covered when the pick starts is
                             uncovered at the end of any lap; tested for every pick, since the
                             opponent of the strategy's player may pick anything
  S (strategy)               when the mover picks the occupied pit nearest their store, the seeds the
                             pick banks plus the mover's covered pairs at its end are at least the
                             mover's covered pairs at its start

Over a game, O covers the opponent's picks and S the strategy's player's own, so s + c never falls;
when the game ends each covered pair holds a seed for its owner.

Part 2. Every position with up to M seeds and both sides occupied is solved exactly with the Python
reference (src/reference.py, default rules), and the value is compared with the guarantee: of the
seeds on the board, the player to move gains at least their covered pairs with perfect play, and so
does the opponent.

Usage: python3 -I check_pairs.py path/to/src        (about a minute; exit status 1 if any check fails)
"""
import itertools
import os
import sys

sys.path.insert(0, os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "src"))
from reference import Avalanche  # noqa: E402

LAP_LIMITS = {1: 20, 2: 24, 3: 16, 4: 12, 5: 10, 6: 9}     # part 1: most seeds on the board
VALUE_LIMITS = {2: 14, 3: 10, 4: 8}                         # part 2


def compositions(n, parts):
    """All tuples of `parts` non-negative integers summing to n."""
    for cuts in itertools.combinations(range(n + parts - 1), parts - 1):
        prev, out = -1, []
        for c in cuts:
            out.append(c - prev - 1)
            prev = c
        out.append(n + parts - 1 - prev - 1)
        yield tuple(out)


def pairs(row):
    """Covered flags of a row's pairs, the pair nearest the owner's store first.
    `row` holds the owner's pits 1..P in that order (pit P is next to the owner's store)."""
    return tuple(bool(row[q] or row[q - 1]) for q in range(len(row) - 1, 0, -2))


def check_laps(p, max_seeds):
    cycle = 2 * p + 1        # positions 0..p-1 mover's pits 1..p, p = mover's store, p+1..2p opponent's pits 1..p
    picks = laps = strategy_picks = 0
    fail_o = fail_s = 0
    example = {}
    for n in range(1, max_seeds + 1):
        for s in compositions(n, 2 * p):
            nearest = max((i for i in range(p) if s[i]), default=None)   # the strategy's pit
            for pit in range(p):
                if not s[pit]:
                    continue
                picks += 1
                b = list(s)
                opp0 = pairs(s[p:])
                own0 = sum(pairs(s[:p]))
                banked, pos, seeds = 0, pit, b[pit]
                b[pit] = 0
                while True:
                    laps += 1
                    while seeds:
                        pos = (pos + 1) % cycle
                        if pos == p:
                            banked += 1
                        else:
                            b[pos if pos < p else pos - 1] += 1
                        seeds -= 1
                    opp = pairs(b[p:])
                    if any(c0 and not c for c0, c in zip(opp0, opp)):
                        fail_o += 1
                        example.setdefault("O", (s, pit + 1))
                    if pos == p:
                        break                        # last seed in own store: pick over, extra turn
                    i = pos if pos < p else pos - 1
                    if b[i] > 1:                     # relay (default rules: on either side)
                        seeds, b[i] = b[i], 0
                        continue
                    break                            # last seed in an empty pit: turn over
                if pit == nearest:
                    strategy_picks += 1
                    if banked + sum(pairs(b[:p])) < own0:
                        fail_s += 1
                        example.setdefault("S", (s, pit + 1))
    return dict(picks=picks, laps=laps, strategy_picks=strategy_picks, O=fail_o, S=fail_s, example=example)


def check_values(p, max_seeds):
    value = Avalanche(p).solver()
    positions = violations = 0
    example = None
    for n in range(1, max_seeds + 1):
        for s in compositions(n, 2 * p):
            if not sum(s[:p]) or not sum(s[p:]):
                continue
            positions += 1
            v = value(s)
            assert (n + v) % 2 == 0, (s, v)
            mover_gain, opponent_gain = (n + v) // 2, (n - v) // 2
            if mover_gain < sum(pairs(s[:p])) or opponent_gain < sum(pairs(s[p:])):
                violations += 1
                example = example or (s, v)
    return positions, violations, example


if __name__ == "__main__":
    ok = True
    total_picks = 0
    for p, m in LAP_LIMITS.items():
        r = check_laps(p, m)
        total_picks += r["picks"]
        line = (f"P={p} positions with 1..{m} seeds: {r['picks']:,} picks, {r['laps']:,} laps; "
                f"opponent pairs uncovered (O): {r['O']}; strategy picks {r['strategy_picks']:,}, "
                f"seeds banked plus covered pairs fell (S): {r['S']}")
        if r["example"]:
            line += f"; first counterexamples (position, pit): {r['example']}"
        print(line, flush=True)
        ok &= r["O"] == 0 and r["S"] == 0
    print(f"Part 1: {total_picks:,} picks in all")
    for p, m in VALUE_LIMITS.items():
        positions, violations, example = check_values(p, m)
        line = (f"P={p} values of all {positions:,} positions with 1..{m} seeds and both sides occupied: "
                f"guarantee violated in {violations}")
        if example:
            line += f"; first counterexample (position, value): {example}"
        print(line, flush=True)
        ok &= violations == 0
    print("ALL PAIR CHECKS PASSED" if ok else "SOME PAIR CHECK FAILED")
    sys.exit(0 if ok else 1)
