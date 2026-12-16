"""Reference implementation of Avalanche mancala and a small-board exact solver.

Written independently of avalanche.c, for cross-checking it on small boards.

Board convention (same as avalanche.c): the board is seen from the player to move.
Cycle positions 0..P-1 are the mover's pits (pit 1 = position 0 = farthest from the mover's store),
position P is the mover's store, positions P+1..2P are the opponent's pits. The opponent's store is
not on the cycle, so it is skipped. A state is a tuple of 2P pit counts: mover's pits, then
opponent's pits, both in sowing order.

Rule options:
  relay   'both' (default) or 'own': relay when the last seed lands in an occupied pit on either
          side, or only on the mover's own side
  end     'turn' (default): the game ends when a turn ends with either side empty, or when the
                 player to move has an empty side; each player banks the seeds on their own side
          'mover': the game ends only when the player to move has an empty side
          'immediate': the game ends at any decision point where either side is empty
  skip_origin  a sowing that comes back round skips the pit it started from (default False)

Values are the net number of seeds the player to move gains from here on with perfect play.
"""
import sys
from functools import lru_cache

sys.setrecursionlimit(1_000_000)


class Avalanche:
    def __init__(self, p, relay="both", end="turn", skip_origin=False):
        assert relay in ("both", "own") and end in ("turn", "mover", "immediate")
        self.p, self.relay, self.end, self.skip_origin = p, relay, end, skip_origin
        self.cycle = 2 * p + 1

    def pick(self, state, pit):
        """Play one pick from the mover's pit `pit` (0-based).
        Returns (banked, next_state, extra_turn). next_state is seen from whoever moves next."""
        p = self.p
        b = list(state)
        banked, pos, seeds, origin = 0, pit, b[pit], pit
        b[pit] = 0
        while True:
            while seeds:
                pos = (pos + 1) % self.cycle
                if self.skip_origin and pos == origin:
                    continue
                if pos == p:
                    banked += 1
                else:
                    b[pos if pos < p else pos - 1] += 1
                seeds -= 1
            if pos == p:
                return banked, tuple(b), True
            i = pos if pos < p else pos - 1
            if b[i] > 1 and (pos < p or self.relay == "both"):
                seeds, b[i], origin = b[i], 0, pos
                continue
            return banked, tuple(b[p:] + b[:p]), False

    def solver(self):
        p = self.p

        @lru_cache(maxsize=None)
        def value(s):
            mine, theirs = sum(s[:p]), sum(s[p:])
            if self.end == "immediate":
                if mine == 0 or theirs == 0:
                    return mine - theirs
            elif mine == 0:
                return -theirs                    # player to move cannot move; opponent banks own side
            best = None
            for m in range(p):
                if not s[m]:
                    continue
                g, t, extra = self.pick(s, m)
                if extra:
                    v = g + value(t)
                elif self.end == "turn" and sum(t[p:]) == 0:
                    v = g - sum(t[:p])            # the turn ended with the mover's side empty
                else:
                    v = g - value(t)
                best = v if best is None else max(best, v)
            return best

        return value

    def solve(self, k):
        """Value of the start position with k seeds a pit, first-move values, and value under the pie rule."""
        p, n = self.p, 2 * self.p * k
        value = self.solver()
        start = (k,) * (2 * p)
        first = []
        for m in range(p):
            g, t, extra = self.pick(start, m)
            if extra:
                first.append(g + value(t))
            elif self.end == "turn" and sum(t[p:]) == 0:
                first.append(g - sum(t[:p]))
            else:
                first.append(g - value(t))
        # pie rule: after the first player's whole opening turn the second player may swap seats
        margins, seen = [], set()

        def opening(s):
            if s in seen:
                return
            seen.add(s)
            banked = n - sum(s)
            if sum(s[:p]) == 0 or (self.end == "immediate" and sum(s[p:]) == 0):
                margins.append(banked + value(s))
                return
            for m in range(p):
                if not s[m]:
                    continue
                g, t, extra = self.pick(s, m)
                if extra:
                    opening(t)
                    continue
                b2 = n - sum(t)
                if self.end == "turn" and sum(t[p:]) == 0:
                    margins.append(b2 - sum(t[:p]))
                else:
                    margins.append(b2 - value(t))

        opening(start)
        return value(start), first, -min(abs(x) for x in margins)


if __name__ == "__main__":
    import argparse
    ap = argparse.ArgumentParser(description="Solve small Avalanche boards in Python.")
    ap.add_argument("p", type=int)
    ap.add_argument("k", type=int)
    ap.add_argument("--relay", default="both")
    ap.add_argument("--end", default="turn")
    ap.add_argument("--skip-origin", action="store_true")
    a = ap.parse_args()
    v, first, pie = Avalanche(a.p, a.relay, a.end, a.skip_origin).solve(a.k)
    print(f"P={a.p} K={a.k} relay={a.relay} end={a.end}: first-player margin {v:+d}; "
          f"first moves {' '.join(f'{i + 1}:{x:+d}' for i, x in enumerate(first))}; with pie rule {pie:+d}")
