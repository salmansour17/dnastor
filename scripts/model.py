#!/usr/bin/env python3
"""Performance models for the final campaign: Amdahl, Gustafson and Karp-Flatt.

  Amdahl (strong scaling):   S(p) = 1 / (f + (1 - f) / p)          f = serial fraction
  Gustafson (weak scaling):  S(p) = p - f (p - 1)                   scaled speedup
  Karp-Flatt:                e(p) = (1/S - 1/p) / (1 - 1/p)          measured serial fraction

f is fitted by least squares on the measured speedups (medians of the repetitions).
A Karp-Flatt value that grows with p means overhead grows with p (communication,
imbalance); a constant value means a fixed serial part.

    python3 scripts/model.py [results/final]
writes <folder>/model.md and, if matplotlib is installed, <folder>/figures/model.png.
"""
import csv
import statistics as st
import sys
from collections import defaultdict
from pathlib import Path

RES = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "results" / "final"


def medians(name, key):
    path = RES / name
    if not path.exists():
        return {}
    groups = defaultdict(list)
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            groups[int(float(r[key]))].append(float(r["t_total"]))
    return {k: st.median(v) for k, v in sorted(groups.items())}


def fit(points, model):
    """Least-squares f in [0, 1) for model(p, f) against measured (p, S)."""
    best = min((sum((s - model(p, f)) ** 2 for p, s in points), f) for f in (i / 100000 for i in range(100000)))
    return best[1]


amdahl = lambda p, f: 1.0 / (f + (1.0 - f) / p)
gustafson = lambda p, f: p - f * (p - 1)
karp_flatt = lambda p, s: (1.0 / s - 1.0 / p) / (1.0 - 1.0 / p)

lines = ["# Performance models", "",
         "Speedups are medians of 3 repetitions from the final campaign. f is fitted by least squares.", ""]
curves = []

strong = [
    ("E2b OpenMP, one thread per physical core", "e2b_physical_omp.csv", "threads"),
    ("E2b MPI, one rank per physical core", "e2b_physical_mpi.csv", "ranks"),
    ("E2 MPI, hardware threads, up to 64 ranks on 2 nodes", "e2_strong_mpi.csv", "ranks"),
]
for title, name, key in strong:
    t = medians(name, key)
    if 1 not in t:
        continue
    pts = [(p, t[1] / tp) for p, tp in t.items()]
    f = fit(pts, amdahl)
    lines += [f"## Amdahl: {title}", "",
              f"Fitted serial fraction **f = {100 * f:.2f}%**, so the speedup limit is 1/f = **{1 / f:.0f}x**." if f > 0 else "Fitted serial fraction f = 0.",
              "", "| p | measured S | Amdahl S | efficiency | Karp-Flatt e |", "|---|---|---|---|---|"]
    for p, s in pts:
        kf = f"{100 * karp_flatt(p, s):.2f}%" if p > 1 else "n/a"
        lines.append(f"| {p} | {s:.2f} | {amdahl(p, f):.2f} | {100 * s / p:.0f}% | {kf} |")
    lines.append("")
    curves.append((title, pts, f))

t = medians("e3_weak_mpi.csv", "ranks")
if t and 1 in t:
    # scaled speedup: p times the work in the time of the 1-rank run
    pts = [(p, p * t[1] / tp) for p, tp in t.items()]
    f = fit(pts, gustafson)
    lines += ["## Gustafson: E3 weak scaling, 1 MiB per rank", "",
              f"Fitted serial fraction over all points: f = {100 * f:.1f}%. This fit is distorted: E3 ran one rank",
              "per hardware thread, so from 1 to 2 ranks both ranks share one physical core (about 1.4x, not 2x).",
              "Measured against 2 ranks instead (last column), weak scaling is close to ideal up to 32 ranks on one",
              "node; at 64 ranks on 2 nodes the all-to-all exchange over the network costs about 9%.", "",
              "| p | time (s) | scaled speedup | Gustafson | weak efficiency vs 1 | vs 2 ranks |", "|---|---|---|---|---|---|"]
    for p, s in pts:
        vs2 = f"{100 * t[2] / t[p]:.0f}%" if 2 in t and p >= 2 else "n/a"
        lines.append(f"| {p} | {t[p]:.2f} | {s:.1f} | {gustafson(p, f):.1f} | {100 * t[1] / t[p]:.0f}% | {vs2} |")
    lines.append("")

out = RES / "model.md"
out.write_text("\n".join(lines) + "\n")
print("wrote", out)
print("\n".join(lines))

try:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
except ImportError:
    print("matplotlib not installed: no figure (the table above is complete)")
    sys.exit(0)

fig, ax = plt.subplots(figsize=(7, 4.5), dpi=150)
colors = ["#16804f", "#2559c4", "#c7362d"]
for (title, pts, f), c in zip(curves, colors):
    ps = [p for p, _ in pts]
    ax.plot(ps, [s for _, s in pts], "o", color=c, label=f"{title} (measured)")
    grid = [1 + i * (max(ps) - 1) / 200 for i in range(201)]
    ax.plot(grid, [amdahl(p, f) for p in grid], "-", color=c, alpha=0.6, label=f"Amdahl fit, f = {100 * f:.2f}%")
top = max(max(p for p, _ in pts) for _, pts, _ in curves)
ax.plot([1, top], [1, top], "--", color="#9aa5b8", label="ideal")
ax.set_xscale("log", base=2); ax.set_yscale("log", base=2)
ax.set_xlabel("cores (or ranks)"); ax.set_ylabel("speedup")
ax.set_title("Strong scaling against Amdahl's law")
ax.grid(alpha=0.3); ax.legend(fontsize=7)
(RES / "figures").mkdir(exist_ok=True)
fig.tight_layout()
fig.savefig(RES / "figures" / "model.png")
print("wrote", RES / "figures" / "model.png")
