"""Compares CMancala's analyses (from run_cmancala.sh) with our solver's results.

CMancala's "analyze" shows, in each pit of the player to move, the final margin for that player if
they move from that pit (values include stores, which are empty at the start). The first player's row
is printed left to right as pits 1..6; the second player's row is printed left to right as their
pits 6..1 in our numbering (pit 1 = farthest from the player's own store).

Every expected output must be there and agree: a missing file, a run that did not finish or a value
that differs is a failure, and the exit status is then 1.

Usage: python3 compare.py <cmancala-output-dir> <our-results-dir> [seed counts, default 1,2,3,4,5]
"""
import glob
import os
import re
import sys

cm_dir, our_dir = sys.argv[1], sys.argv[2]
seeds = [int(x) for x in (sys.argv[3] if len(sys.argv) > 3 else "1,2,3,4,5").split(",")]


def analyzed_row(path, player):
    """Values in the analyzed row of the given player (1 or 2), as printed left to right."""
    text = open(path, encoding="utf-8", errors="replace").read()
    after = text.split("<< analyze", 1)[1]
    for line in after.splitlines():
        if f"Player {player}" in line:
            cells = re.findall(r"│\s*(-?\d+|X)\s*(?=│|├)", line.replace("┤", "│"))
            row = [None if c == "X" else int(c) for c in cells][:6]
            if len(row) == 6:
                return row
    raise ValueError(f"no analyzed row for player {player} in {path}")


def our_first_moves(k):
    for f in sorted(glob.glob(os.path.join(our_dir, "grid_p6*.txt"))):
        text = open(f).read()
        m = re.search(rf"RESULT P=6 K={k} .*\n  first moves[^:]*\):(.*)", text)
        if m:
            return [int(v) for v in re.findall(r"\d+:([+-]\d+)", m.group(1))]
    return None


fails = 0
lines = []


def report(ok, text):
    global fails
    fails += not ok
    lines.append(f"{text} {'MATCH' if ok else 'MISMATCH'}")


def missing(text):
    global fails
    fails += 1
    lines.append(f"{text} FAILED")


for version in ("original", "patched"):
    for k in seeds:
        f = os.path.join(cm_dir, f"cmancala_{version}_6x{k}.txt")
        if not os.path.exists(f):
            missing(f"{version} 6x{k}: no CMancala output")
            continue
        try:
            cm = analyzed_row(f, 1)
        except (ValueError, IndexError):
            missing(f"{version} 6x{k}: no result (run did not finish)")
            continue
        ours = our_first_moves(k)
        if ours is None:
            missing(f"{version} 6x{k}: no result of ours in {our_dir}/grid_p6*.txt")
            continue
        report(cm == ours, f"{version} 6x{k}: CMancala {cm} ours {ours}")
    # second player's moves after the balancing opening 2 1 1 1 2 4 6 2
    f = os.path.join(cm_dir, f"cmancala_{version}_pie.txt")
    pos = os.path.join(our_dir, "pie_position.txt")
    try:
        cm = list(reversed(analyzed_row(f, 2)))           # now pits 1..6 in our numbering
        # our values: avalanche.c on the same position gives the second player's net gain per first move;
        # their final margin subtracts the 17 seeds already banked
        fm = re.search(r"first moves[^:]*\):(.*)", open(pos).read()).group(1)
        ours = [int(v) - 17 for v in re.findall(r"\d+:([+-]\d+)", fm)]
        report(cm == ours, f"{version} pie position, second player's pits 1-6: CMancala {cm} ours {ours}")
    except (OSError, ValueError, IndexError, AttributeError) as e:
        missing(f"{version} pie position: {type(e).__name__}")
    # positions where the end rules differ: original should follow the immediate rule (+4), patched ours (+2)
    expect = {"original": 4, "patched": 2}[version]
    for side, player in (("p1", 1), ("p2", 2)):
        f = os.path.join(cm_dir, f"cmancala_{version}_endrule_{side}.txt")
        try:
            row = analyzed_row(f, player)
        except (OSError, ValueError, IndexError) as e:
            missing(f"{version} end-rule test, player {player} to move: {type(e).__name__}")
            continue
        if player == 2:
            row = list(reversed(row))
        report(row[4] == 0 and row[5] == expect,
               f"{version} end-rule test, player {player} to move, pits 5 and 6: CMancala {row[4]:+d} {row[5]:+d} "
               f"expected +0 {expect:+d}")
print("\n".join(lines))
print("CMANCALA CHECK PASSED" if fails == 0 else f"CMANCALA CHECK FAILED: {fails} problems")
sys.exit(0 if fails == 0 else 1)
