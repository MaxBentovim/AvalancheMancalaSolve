"""Cross-checks the C solver against the independent Python reference on small boards.

For each of 16 small boards and each of 12 rule combinations (relay on both sides or own side only;
turn, mover or immediate end rule; long sowings into or past their starting pit) it compares the game
value, every first-move value and the value under the pie rule. The C solver runs three ways:
  full     tables covering the whole game (no search)
  small    tables of at most 3 seeds, so the search does the work
  stress   tables of at most 2 seeds and a 16-entry transposition table, so that entries are
           evicted all the time (this is the test that catches a stale-slot write in the cache)
The C solver's own self-checks must pass too (exit status 3 marks a failed check).

Usage: python3 -I crosscheck.py path/to/avalanche path/to/src     (exit status 1 on any failure)
"""
import os
import re
import subprocess
import sys

binary, srcdir = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.abspath(srcdir))
from reference import Avalanche  # noqa: E402

BOARDS = [(1, 1), (1, 2), (1, 3), (2, 1), (2, 2), (2, 3), (2, 4), (3, 1), (3, 2), (3, 3),
          (4, 1), (4, 2), (4, 3), (5, 1), (5, 2), (6, 1)]
MODES = {"full": ["-t", "99", "--tt", "18"], "small": ["-t", "3", "--tt", "18"], "stress": ["-t", "2", "--tt", "4"]}


def run_c(p, k, relay, end, skip, mode):
    args = [binary, "-p", str(p), "-k", str(k), "--relay", relay, "--end", end, "--pie", "--hash", "18"] + MODES[mode]
    if skip:
        args.append("--skip-origin")
    proc = subprocess.run(args, capture_output=True, text=True)
    out = proc.stdout
    value = int(re.search(r"first-player margin ([+-]\d+)", out).group(1))
    firsts = [int(x) for x in re.findall(r" \d+:([+-]\d+)\*?", out.split("first moves")[1].splitlines()[0])]
    pie = int(re.search(r"first player's margin = ([+-]\d+)", out).group(1))
    return (value, firsts, pie), proc.returncode


fails = checks = 0
for p, k in BOARDS:
    for relay in ("both", "own"):
        for end in ("turn", "mover", "immediate"):
            for skip in (False, True):
                py = Avalanche(p, relay, end, skip).solve(k)
                py = (py[0], list(py[1]), py[2])
                for mode in MODES:
                    c, status = run_c(p, k, relay, end, skip, mode)
                    checks += 1
                    if c != py or status != 0:
                        fails += 1
                        print(f"MISMATCH P={p} K={k} relay={relay} end={end} skip_origin={skip} mode={mode}: "
                              f"python {py} C {c} exit status {status}")
    print(f"P={p} K={k}: value {Avalanche(p).solve(k)[0]:+d} under the default rules; checked", flush=True)
print(f"{checks} comparisons, {fails} failures")
print("CROSS-CHECK PASSED" if fails == 0 else "CROSS-CHECK FAILED")
sys.exit(1 if fails else 0)
