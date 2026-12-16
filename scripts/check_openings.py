"""Recounts the opening turn of every board in the results with an enumerator of its own, and compares.

For each board whose opening statistics appear in an output of avalanche.c, this program visits every
distinct decision position of the first player's opening turn with the independent Python reference
(src/reference.py), keying boards physically (the first player's pits, then the second player's), so
that a board reached by a pass and by a store landing counts once. It compares with the C outputs:

  OPENING lines (grid_*, opening_*, standard_game): decision points, distinct turn endings, largest
      bank, and the endings that finish the game with the best final margin among them
  PIE lines (pie_*): mid-opening positions and distinct endings, and the value under the pie rule when
      no swap is offered once the opening turn has ended the game. That value is the better of the best
      game-ending margin and the ordinary pie-rule value, since the second player's choice of seat holds
      every other ending to at most a draw for the first player; the ordinary pie-rule value comes from
      the C output (it needs the solver)

Only the turn-end rule is supported (the rule of every such output). Usage:
    python3 -I check_openings.py path/to/src path/to/results      (exit status 1 on any mismatch)
"""
import glob
import os
import re
import sys

sys.path.insert(0, os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "src"))
from reference import Avalanche  # noqa: E402

RES = sys.argv[2] if len(sys.argv) > 2 else "results"


def enumerate_opening(p, k, relay="both", skip_origin=False):
    g, n = Avalanche(p, relay, "turn", skip_origin), 2 * p * k
    start = (k,) * (2 * p)
    mid, endings, stack = {start}, set(), [start]
    finished = set()
    while stack:
        s = stack.pop()
        for i in range(p):
            if not s[i]:
                continue
            _, t, extra = g.pick(s, i)
            if extra and sum(t[:p]):              # another decision in the same turn
                if t not in mid:
                    mid.add(t)
                    stack.append(t)
                continue
            phys = t if extra else t[p:] + t[:p]  # back to the first player's view
            endings.add(phys)
            if sum(phys[:p]) == 0 or sum(phys[p:]) == 0:   # a side is empty: the game is over
                finished.add(phys)
    bank = lambda b: n - sum(b)                   # the second player has banked nothing yet
    best_fin = None
    for b in finished:                            # each player banks their own side
        margin = bank(b) + sum(b[:p]) - sum(b[p:])
        best_fin = margin if best_fin is None else max(best_fin, margin)
    return dict(mid=len(mid), endings=len(endings), maxbank=max(bank(b) for b in endings),
                nfin=len(finished), bestfin=best_fin)


def blocks(text):
    return [b for b in re.split(r"(?m)^(?=RESULT )", text) if b.startswith("RESULT ")]


cache, lines, fails = {}, [], 0


def compare(label, got, want):
    global fails
    ok = got == want
    fails += not ok
    lines.append(f"{label}: C {got}, Python {want} {'MATCH' if ok else 'MISMATCH'}")


for f in sorted(glob.glob(os.path.join(RES, "*.txt"))):
    name = os.path.basename(f)
    for b in blocks(open(f).read()):
        m = re.match(r"RESULT P=(\d) K=(\d) seeds=\d+ relay=(\w+) end=(\w+) skip_origin=(\d)", b)
        if not m or m.group(4) != "turn":
            continue
        p, k, relay, skip = int(m.group(1)), int(m.group(2)), m.group(3), m.group(5) == "1"
        key = (p, k, relay, skip)
        o = re.search(r"OPENING: (\d+) decision points, (\d+) distinct turn endings; largest bank (\d+)", b)
        pie = re.search(r"PIE: (\d+) distinct mid-opening positions, (\d+) distinct ways", b)
        if not o and not pie:
            continue
        if key not in cache:
            cache[key] = enumerate_opening(p, k, relay, skip)
        py = cache[key]
        tag = f"{name} P={p} K={k}" + ("" if (relay, skip) == ("both", False) else f" relay={relay} skip_origin={int(skip)}")
        if o:
            compare(f"{tag} opening (decision points, endings, largest bank)", tuple(map(int, o.groups())),
                    (py["mid"], py["endings"], py["maxbank"]))
            fin = re.search(r"endings that finish the game: (\d+)(?:; the best of them has final margin ([+-]\d+))?", b)
            if not fin:
                compare(f"{tag} game-ending openings", "missing line", (py["nfin"], py["bestfin"]))
            else:
                compare(f"{tag} game-ending openings (count, best margin)",
                        (int(fin.group(1)), int(fin.group(2)) if fin.group(2) else None), (py["nfin"], py["bestfin"]))
        if pie:
            compare(f"{tag} pie enumeration (mid-opening positions, endings)", tuple(map(int, pie.groups())),
                    (py["mid"], py["endings"]))
            v = re.search(r"PIE RESULT: with pie rule, first player's margin = ([+-]\d+)", b)
            alt = re.search(r"PIE RESULT if no swap is offered once the opening turn has ended the game: "
                            r"first player's margin = ([+-]\d+) \([^)]*\); (\d+) of the endings finish the game"
                            r"(?:, the best of them with final margin ([+-]\d+))?", b)
            if not v or not alt:
                compare(f"{tag} value without a swap after the end", "missing line", "present")
                continue
            pv = int(v.group(1))
            want = pv if py["bestfin"] is None else max(py["bestfin"], pv)
            got = (int(alt.group(1)), int(alt.group(2)), int(alt.group(3)) if alt.group(3) else None)
            compare(f"{tag} value without a swap after the end (value, game-ending openings, best of them)", got,
                    (want, py["nfin"], py["bestfin"]))

print("\n".join(lines))
print(f"{len(lines)} comparisons on {len(cache)} boards")
print("OPENING CHECK PASSED" if fails == 0 and lines else f"OPENING CHECK FAILED: {fails} mismatches")
sys.exit(0 if fails == 0 and lines else 1)
