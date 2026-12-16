"""Exhaustive checks of the lemmas in the paper on small boards.

For every position with up to N seeds (reachable or not) and every legal pick, the pick is played
one lap at a time (a lap = the seeds lifted from one pit, sown one by one) and these claims are tested:

  T  (termination)  a lap that does not reach the mover's store lowers D, the summed distance of all
                    seeds to the mover's store; a lap that reaches it lowers the number of seeds on the board
  Z  (no repetition) a pick that banks nothing leaves the opponent's side unchanged and lowers the
                    summed distance of the mover's own seeds to the mover's store
  E  (side kept)    if the opponent's side is not empty when the pick starts, it is not empty at the
                    end of any lap (claimed for P >= 2; P = 1 is shown to fail)
  A  (no adjacent empties) if no two neighbouring opponent pits are empty when the pick starts,
                    the same holds at the end of every lap

Default rules: relay on both sides, no skip of the origin pit.
Usage: python3 check_lemmas.py            (a few minutes; exit status 1 if any check fails)
"""
import itertools
import sys


def compositions(n, parts):
    """All tuples of `parts` non-negative integers summing to n."""
    for cuts in itertools.combinations(range(n + parts - 1), parts - 1):
        prev, out = -1, []
        for c in cuts:
            out.append(c - prev - 1)
            prev = c
        out.append(n + parts - 1 - prev - 1)
        yield tuple(out)


def check(p, max_seeds):
    cycle = 2 * p + 1
    # distance from each board index to the mover's store along the sowing cycle
    dist = [p - i for i in range(p)] + [2 * p - j for j in range(p)]
    counts = dict(picks=0, laps=0, E_tested=0, A_tested=0)
    failures = {"T": 0, "Z": 0, "E": 0, "A": 0}
    example = {}

    def opp_empty(b):
        return all(b[p + j] == 0 for j in range(p))

    def adj_empty(b):
        return any(b[p + j] == 0 and b[p + j + 1] == 0 for j in range(p - 1))

    for n in range(1, max_seeds + 1):
        for s in compositions(n, 2 * p):
            for pit in range(p):
                if not s[pit]:
                    continue
                counts["picks"] += 1
                b = list(s)
                e_pre = not opp_empty(b)
                a_pre = not adj_empty(b)
                counts["E_tested"] += e_pre
                counts["A_tested"] += a_pre
                phi0 = sum(b[i] * dist[i] for i in range(p))
                banked, pos, seeds = 0, pit, b[pit]
                b[pit] = 0
                D = sum(b[i] * dist[i] for i in range(2 * p)) + seeds * dist[pit]
                on_board = sum(b) + seeds
                while True:
                    counts["laps"] += 1
                    lap_banked = 0
                    while seeds:
                        pos = (pos + 1) % cycle
                        if pos == p:
                            lap_banked += 1
                        else:
                            b[pos if pos < p else pos - 1] += 1
                        seeds -= 1
                    banked += lap_banked
                    D2 = sum(b[i] * dist[i] for i in range(2 * p))
                    on_board2 = sum(b)
                    if lap_banked == 0 and not D2 < D:
                        failures["T"] += 1
                    if lap_banked > 0 and not on_board2 < on_board:
                        failures["T"] += 1
                    if e_pre and opp_empty(b):
                        failures["E"] += 1
                        example.setdefault("E", (s, pit + 1))
                    if a_pre and adj_empty(b):
                        failures["A"] += 1
                        example.setdefault("A", (s, pit + 1))
                    if pos == p:
                        break                       # last seed in own store: pick over, extra turn
                    i = pos if pos < p else pos - 1
                    if b[i] > 1:                    # relay: lifted seeds still count at pit i until sown
                        seeds, b[i] = b[i], 0
                        D, on_board = D2, on_board2
                        continue
                    break                           # last seed in an empty pit: turn over
                if banked == 0:
                    phi1 = sum(b[i] * dist[i] for i in range(p))
                    if tuple(b[p:]) != tuple(s[p:]) or not phi1 < phi0:
                        failures["Z"] += 1
    return counts, failures, example


if __name__ == "__main__":
    limits = {1: 30, 2: 30, 3: 22, 4: 16, 5: 13, 6: 12}
    if len(sys.argv) > 1:
        limits = {int(a.split(":")[0]): int(a.split(":")[1]) for a in sys.argv[1:]}
    all_ok = True
    for p, m in limits.items():
        counts, failures, example = check(p, m)
        line = (f"P={p} positions with 1..{m} seeds: {counts['picks']:,} picks, {counts['laps']:,} laps; "
                f"failures T={failures['T']} Z={failures['Z']} E={failures['E']} (of {counts['E_tested']:,}) "
                f"A={failures['A']} (of {counts['A_tested']:,})")
        if example:
            line += f"; first counterexamples (position, pit): {example}"
        print(line, flush=True)
        expected_E = 0 if p >= 2 else None
        if failures["T"] or failures["Z"] or failures["A"] or (expected_E == 0 and failures["E"]):
            all_ok = False
    print("ALL LEMMA CHECKS PASSED (E fails only for P = 1, as stated)" if all_ok else "SOME CHECK FAILED")
    sys.exit(0 if all_ok else 1)
