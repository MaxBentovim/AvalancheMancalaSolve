"""Builds the LaTeX bodies of the board-size and rule-variant tables of the paper from the raw outputs,
so that no number is copied by hand. Usage: python3 make_tables.py results/ outdir/
(writes outdir/tab_grid.tex and outdir/tab_variants.tex)
"""
import glob
import os
import re
import sys

res, outdir = sys.argv[1], sys.argv[2]
boards = {}   # (P, K) -> dict of facts


def blocks(text):
    """Split an output file into per-board blocks, each starting at a RESULT line."""
    parts = re.split(r"(?m)^(?=RESULT )", text)
    return [p for p in parts if p.startswith("RESULT ")]


def parse(path):
    for b in blocks(open(path).read()):
        head = b.splitlines()[0]
        m = re.match(r"RESULT P=(\d) K=(\d) seeds=(\d+) relay=(\w+) end=(\w+) skip_origin=(\d)", head)
        P, K = int(m.group(1)), int(m.group(2))
        if (m.group(4), m.group(5), m.group(6)) != ("both", "turn", "0"):
            continue
        d = boards.setdefault((P, K), {})
        v = re.search(r"first-player margin ([+-]\d+)", head)
        if v:
            d["margin"] = int(v.group(1))
            fm = re.search(r"first moves[^:]*\):(.*)", b)
            d["first"] = [int(x) for x in re.findall(r"\d+:([+-]\d+)", fm.group(1))]
        o = re.search(r"OPENING: (\d+) decision points, (\d+) distinct turn endings; largest bank (\d+) "
                      r"\(ceiling N - floor\(P/2\) = (\d+)\); fewest opponent seeds at turn end (\d+)", b)
        if o:
            d["points"], d["endings"], d["bank"], d["ceiling"], d["minopp"] = map(int, o.groups())
        mb = re.search(r"best final margin among them: ([+-]\d+)", b)
        if mb:
            d["bankmargin"] = int(mb.group(1))
        pie = re.search(r"PIE RESULT: with pie rule, first player's margin = ([+-]\d+)", b)
        if pie:
            d["pie"] = int(pie.group(1))
            pe = re.search(r"distinct ways the opening turn can end", b)
            assert pe
        live = re.search(r"PIE RESULT if no swap is offered once the opening turn has ended the game: "
                         r"first player's margin = ([+-]\d+)", b)
        if live:
            d["live"] = int(live.group(1))
        fin = re.search(r"endings that finish the game: (\d+)(?:; the best of them has final margin ([+-]\d+))?", b)
        if fin:
            d["nfin"] = int(fin.group(1))
            if fin.group(2):
                d["bestfin"] = int(fin.group(2))


for f in sorted(glob.glob(os.path.join(res, "*.txt"))):
    if os.path.basename(f).startswith(("grid_", "pie_", "opening_", "standard_")):
        parse(f)


def sgn(x):
    return f"${x:+d}$" if x else "$0$"


# Avalanche(6,6) under the pie rule: too many openings to solve them all; its value, 0, comes from the
# certificate of Sect. 5.3, replayed by verify_openings.py, and counts only if that replay passed.
# The table does not show the pie-rule values, which its caption says are all 0; this script checks that.
# It shows instead the value when the swap is offered only after an opening turn that leaves the game
# unfinished: the better of the best game-ending opening and the pie-rule value, since the second player's
# choice of seat holds every other ending to at most the pie-rule value.
CERTIFIED_PIE = {}
vo = os.path.join(res, "verify_openings.txt")
if os.path.exists(vo) and re.search(r"(?m)^6x6 pie-rule certificate .*each seat is worth exactly 36.* -- OK$",
                                    open(vo).read()):
    CERTIFIED_PIE[(6, 6)] = 0

rows = []
for P in (4, 5, 6):
    for K in range(1, 7):
        d = boards.get((P, K), {})
        N = 2 * P * K
        if "margin" in d:
            margin = sgn(d["margin"])
            score = f"{(N + d['margin']) // 2}--{(N - d['margin']) // 2}"
            best = max(d["first"])
            bestmoves = ", ".join(str(i + 1) for i, x in enumerate(d["first"]) if x == best)
        elif "bankmargin" in d:
            margin = f"$\\ge{d['bankmargin']:+d}$"
            score = "---"
            bestmoves = "---"
        else:
            margin = score = bestmoves = "\\pending{?}"
        endings = f"{d['endings']:,}" if "endings" in d else "\\pending{?}"
        bank = f"{d['bank']}/{d['ceiling']}" if "bank" in d else "\\pending{?}"
        bm = sgn(d["bankmargin"]) if "bankmargin" in d else "\\pending{?}"
        pie = d.get("pie", CERTIFIED_PIE.get((P, K)))
        if pie is not None and pie != 0:
            sys.exit(f"Avalanche({P},{K}) has pie-rule value {pie:+d}, but the table's caption says every board is a draw")
        lv = None
        if pie is not None and "nfin" in d:
            lv = max(d.get("bestfin", pie), pie)
        if "live" in d:
            if lv is not None and lv != d["live"]:
                sys.exit(f"Avalanche({P},{K}): live-swap value {d['live']:+d} differs from {lv:+d}")
            lv = d["live"]
        live = sgn(lv) if lv is not None else "\\pending{?}"
        rows.append(f"$({P},{K})$ & {margin} & {score} & {bestmoves} & {endings} & {bank} & {bm} & {live}\\\\")
    if P != 6:
        rows.append("\\addlinespace")
open(os.path.join(outdir, "tab_grid.tex"), "w").write("\n".join(rows) + "\n")

# rule variants of the standard game
vrows = []
for name, label in [("standard_game", "Our rules"), ("variant_end_mover", "Mover end rule"),
                    ("variant_end_immediate", "Immediate end rule"), ("variant_skip_origin", "Skip the starting pit"),
                    ("variant_relay_own", "Relay on own side only")]:
    f = os.path.join(res, name + ".txt")
    if not os.path.exists(f):
        vrows.append(f"{label} & \\pending{{?}} & \\pending{{?}} & \\pending{{?}}\\\\")
        continue
    b = blocks(open(f).read())[0]
    v = int(re.search(r"first-player margin ([+-]\d+)", b).group(1))
    fm = re.search(r"first moves[^:]*\):(.*)", b).group(1)
    first = re.findall(r"\d+:([+-]\d+)", fm)
    vrows.append(f"{label} & {sgn(v)} & {(48 + v) // 2}--{(48 - v) // 2} & {', '.join('$' + x + '$' for x in first)}\\\\")
open(os.path.join(outdir, "tab_variants.tex"), "w").write("\n".join(vrows) + "\n")
print(f"wrote {len(rows)} grid rows and {len(vrows)} variant rows")
