"""Draws Fig. 2 of the paper: the first player's final margin over every distinct ending of the
opening turn of Avalanche(6,4), from the --pie output of avalanche.c.

Usage: python3 make_figure.py results/pie_p6.txt figure2.pdf
"""
import re
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.path import Path
from matplotlib.patches import PathPatch

SERIES = "#257de0"      # categorical slot 1 of the validated default palette
TEXT = "#191919"
TEXT2 = "#666666"
GRID = "#e6e6e6"

src, out = sys.argv[1], sys.argv[2]
text = open(src).read()
block = [ln for ln in text.splitlines() if ln.startswith("RESULT P=6 K=4")]
start = text.index(block[0]) if block else 0
m = re.search(r"\(margin:count\):(.*)", text[start:])
pairs = sorted((int(a), int(b)) for a, b in re.findall(r"([+-]\d+):(\d+)", m.group(1)))
total = sum(c for _, c in pairs)
assert total == 24347, total

plt.rcParams.update({
    "font.family": "serif", "font.serif": ["cmr10"], "mathtext.fontset": "cm",
    "axes.formatter.use_mathtext": True, "font.size": 8, "pdf.fonttype": 42,
    "axes.unicode_minus": False,
})
fig, ax = plt.subplots(figsize=(4.75, 1.9))
xmin, xmax, ymax = -44, 45, 3150   # xmin leaves room between the corner tick labels
ax.set_xlim(xmin, xmax)
ax.set_ylim(0, ymax)
fig.subplots_adjust(left=0.11, right=0.985, bottom=0.2, top=0.97)

# rounded data-end (top corners only, square at the baseline); radius set in points, converted per axis
fig.canvas.draw()
bbox = ax.get_window_extent()
px_per_x = bbox.width / (xmax - xmin)
px_per_y = bbox.height / ymax
r_px = 1.1 * fig.dpi / 72.0
width = 1.62                       # bins are 2 apart; the rest is the surface gap between bars
for x, c in pairs:
    x0, x1, h = x - width / 2, x + width / 2, c
    rx = min(r_px / px_per_x, width / 2)
    ry = min(r_px / px_per_y, h)
    k = 0.5523
    verts = [(x0, 0), (x0, h - ry), (x0, h - ry + k * ry), (x0 + rx - k * rx, h), (x0 + rx, h),
             (x1 - rx, h), (x1 - rx + k * rx, h), (x1, h - ry + k * ry), (x1, h - ry), (x1, 0), (x0, 0)]
    codes = [Path.MOVETO, Path.LINETO, Path.CURVE4, Path.CURVE4, Path.CURVE4,
             Path.LINETO, Path.CURVE4, Path.CURVE4, Path.CURVE4, Path.LINETO, Path.CLOSEPOLY]
    ax.add_patch(PathPatch(Path(verts, codes), facecolor=SERIES, edgecolor="none", zorder=3))

counts = dict(pairs)
for x in (0, 42):
    ax.text(x, counts[x] + 45, f"{counts[x]:,}", ha="center", va="bottom", color=TEXT, fontsize=7.5, zorder=4)

ax.set_yticks([0, 1000, 2000, 3000])
ax.set_yticklabels(["0", "1,000", "2,000", "3,000"])
ax.set_xticks(range(-40, 41, 10))
ax.set_xticklabels([f"${t:+d}$" if t else "$0$" for t in range(-40, 41, 10)])
ax.grid(axis="y", color=GRID, linewidth=0.5, zorder=0)
ax.tick_params(colors=TEXT2, labelcolor=TEXT2, length=0, pad=3)
for side in ("top", "right", "left"):
    ax.spines[side].set_visible(False)
ax.spines["bottom"].set_color("#bdbdbd")
ax.spines["bottom"].set_linewidth(0.6)
ax.set_xlabel("First player's final margin with perfect play after the opening turn", color=TEXT, labelpad=3)
ax.set_ylabel("Opening-turn endings", color=TEXT, labelpad=4)
fig.savefig(out)
print(f"wrote {out}: {len(pairs)} bars, {total} endings")
