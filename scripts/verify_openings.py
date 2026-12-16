"""Replays every opening quoted in the paper with the independent Python reference (src/reference.py).

For each it checks the seeds banked and, where the paper gives it, the board left. The final margin
with perfect play afterwards is checked when the game is over or at most 14 seeds are left (solved in
Python, not by avalanche.c); otherwise the opening is a replay only. For the certificates of Sect. 5 it
also counts covered pairs (Proposition 1): the seeds a player has banked plus their covered pairs is a
score that player can secure.

Usage: python3 -I verify_openings.py path/to/src      (exit status 1 if any check fails)
"""
import os
import sys

sys.path.insert(0, os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "src"))
from reference import Avalanche  # noqa: E402

MAX_SOLVE = 14   # most seeds left on the board for a pure-Python solve

# board: the position after the opening turn, seen by the second player: their pits 1..P, then the
# first player's pits 1..P (each in its owner's numbering, pit P next to the owner's store)
OPENINGS = [
    dict(label="6x4 principal variation", p=6, k=4,
         moves=[6, 3, 2, 5, 3, 6, 6, 2, 1, 2, 3, 6, 6, 2, 6, 1, 6, 5, 6, 6, 5, 6, 4], bank=39, margin=42),
    dict(label="6x4 largest bank, optimal", p=6, k=4,
         moves=[6, 3, 2, 5, 1, 1, 5, 5, 6, 1, 3, 4, 6, 2, 6, 6, 5, 2, 6, 2, 6, 4, 6, 5, 6, 1], bank=43, margin=42),
    dict(label="6x4 largest bank, other ending", p=6, k=4,
         moves=[6, 3, 2, 5, 1, 1, 5, 5, 6, 1, 3, 4, 6, 2, 6, 6, 5, 2, 6, 1, 6, 3, 6, 5, 6, 4], bank=43, margin=40),
    dict(label="6x4 pie-rule balancing opening", p=6, k=4,
         moves=[2, 1, 1, 1, 2, 4, 6, 2], bank=17, board=(1, 8, 4, 1, 5, 2, 0, 0, 6, 2, 1, 1)),
    dict(label="6x4 certificate for 45-3 (Sect. 5.1)", p=6, k=4,
         moves=[6, 3, 2, 5, 3, 6, 6, 2, 1, 2, 1, 2, 5, 4, 6, 6, 6, 4, 1, 3, 1, 6, 5, 6, 1], bank=42,
         board=(1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0), first_pairs=3, margin=42),
    dict(label="6x4 best game-ending opening (Sect. 5.2)", p=6, k=4,
         moves=[6, 3, 2, 5, 1, 6, 1, 6, 5, 6, 5, 2, 5, 1, 3, 4, 5, 4, 6, 6, 5, 6, 1, 6, 3, 6, 5, 6], bank=41, margin=34),
    dict(label="5x6 largest bank, ends the game", p=5, k=6,
         moves=[2, 2, 1, 4, 5, 2, 5, 3, 3, 1, 4, 4, 2, 5, 5, 2, 5, 1, 2, 4, 2, 5, 4, 3, 5, 1, 5, 2, 5, 4, 5],
         bank=58, margin=56),
    dict(label="6x5 largest bank", p=6, k=5,
         moves=[3, 6, 6, 4, 4, 6, 6, 5, 3, 5, 4, 2, 2, 5, 2, 6, 1, 4, 6, 6, 6, 5, 6, 1, 4, 5, 6, 4, 2, 6, 4, 6, 2,
                6, 4], bank=54, margin=50),
    dict(label="6x6 largest bank, ends the game", p=6, k=6,
         moves=[1, 5, 2, 5, 1, 5, 6, 4, 4, 3, 4, 2, 5, 3, 3, 2, 1, 5, 6, 1, 3, 4, 5, 1, 5, 4, 2, 6, 6, 2, 6, 3, 6, 5,
                6], bank=69, margin=66),
    dict(label="6x6 pie-rule certificate (Sect. 5.3)", p=6, k=6,
         moves=[1, 5, 1, 3, 2, 3, 5, 2, 3, 1, 6, 1, 3, 5, 2], bank=33,
         board=(3, 1, 2, 3, 18, 0, 4, 0, 4, 1, 1, 2), first_pairs=3,
         reply=[4, 5, 1, 5, 6, 2, 2, 6, 1, 6, 4, 6, 5, 1, 6, 5, 6, 4, 6, 2], reply_bank=33,
         reply_board=(1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0), second_pairs=3, margin=0),
]


def covered(row):
    """Covered pairs of a row given as its owner's pits 1..P."""
    return sum(1 for q in range(len(row) - 1, 0, -2) if row[q] or row[q - 1])


def play(g, s, moves):
    """One whole turn: returns (banked, state seen by whoever moves next, extra) or an error string."""
    banked, extra = 0, True
    for i, m in enumerate(moves):
        if not extra:
            return f"the turn ended before move {i + 1}"
        if not 1 <= m <= g.p or not s[m - 1]:
            return f"move {i + 1} is from an empty or missing pit"
        b, s, extra = g.pick(s, m - 1)
        banked += b
    return banked, s, extra


def settle(g, value, s, extra):
    """(net seeds still to come for the player who just moved, how it was found), with perfect play
    afterwards; None if too many seeds are left for a Python solve."""
    p = g.p
    if extra:                       # the mover's side is empty and the mover is to move again: game over
        return (-sum(s[p:]), "game over") if sum(s[:p]) == 0 else "turn not finished"
    if sum(s[p:]) == 0:             # the turn ended with the mover's side empty: game over
        return -sum(s[:p]), "game over"
    if sum(s) <= MAX_SOLVE:
        return -value(s), "solved in Python"    # s is seen by the opponent, who moves next
    return None


ok_all = True
for o in OPENINGS:
    p, k = o["p"], o["k"]
    g = Avalanche(p)
    value = g.solver()
    problems, notes = [], []
    r = play(g, (k,) * (2 * p), o["moves"])
    if isinstance(r, str):
        print(f"{o['label']}: {r} MISMATCH")
        ok_all = False
        continue
    banked, s, extra = r
    if banked != o["bank"]:
        problems.append(f"banked {banked}, expected {o['bank']}")
    if "board" in o and (extra or s != o["board"]):
        problems.append(f"board {s}, expected {o['board']}")
    if "first_pairs" in o:
        c = covered(s[p:])
        notes.append(f"first player {banked} banked + {c} covered pairs: can secure {banked + c}")
        if c != o["first_pairs"]:
            problems.append(f"{c} covered pairs, expected {o['first_pairs']}")
    if "reply" in o:
        r2 = play(g, s, o["reply"])
        if isinstance(r2, str):
            problems.append("reply: " + r2)
        else:
            banked2, s2, extra2 = r2
            c2 = covered(s2[p:])
            notes.append(f"second player's {len(o['reply'])}-move reply banks {banked2} + {c2} covered pairs: "
                         f"can secure {banked2 + c2}")
            if banked2 != o["reply_bank"] or extra2 or s2 != o["reply_board"] or c2 != o["second_pairs"]:
                problems.append(f"reply ends with bank {banked2}, board {s2}")
            if banked + covered(s[p:]) + banked2 + c2 != 2 * p * k:
                problems.append("the two guarantees do not add up to all the seeds")
            else:
                notes.append(f"the guarantees add up to all {2 * p * k} seeds, so each seat is worth exactly "
                             f"{banked + covered(s[p:])}")
            fin = settle(g, value, s2, extra2)    # what is still to come for the second player after their reply
            if isinstance(fin, tuple):
                margin = banked - banked2 - fin[0]
                notes.append(f"after the reply, {fin[1]}: first player's final margin {margin:+d}")
                if margin != o["margin"]:
                    problems.append(f"margin {margin:+d}, expected {o['margin']:+d}")
    elif "margin" in o:
        fin = settle(g, value, s, extra)
        if fin is None:
            notes.append(f"{sum(s)} seeds left: margin not re-solved in Python")
        elif isinstance(fin, str):
            problems.append(fin)
        else:
            margin = banked + fin[0]
            notes.append(f"{fin[1]}: final margin {margin:+d}")
            if margin != o["margin"]:
                problems.append(f"margin {margin:+d}, expected {o['margin']:+d}")
    else:
        notes.append(f"replay only ({sum(s)} seeds left; avalanche.c and CMancala give its value)")
    ok_all &= not problems
    status = "OK" if not problems else "MISMATCH: " + "; ".join(problems)
    print(f"{o['label']}: {len(o['moves'])} moves, banked {banked}; " + "; ".join(notes) + f" -- {status}")
print("ALL OPENINGS VERIFIED" if ok_all else "SOME OPENING FAILED")
sys.exit(0 if ok_all else 1)
