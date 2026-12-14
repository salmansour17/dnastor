#!/usr/bin/env python3
"""Turn the CSVs of one results folder into figures (<folder>/figures/) and a summary table.

Each configuration is summarised by the median over its repetitions.
Needs only the standard library and matplotlib:
    python3 -m pip install --user matplotlib
    python3 scripts/plot_results.py                  # results/ (first runs)
    python3 scripts/plot_results.py results/final    # final campaign
"""
import csv
import sys
import statistics as st
from collections import defaultdict
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent
RES = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / "results"
FIG = RES / "figures"
PHASES = ["read", "encode", "channel", "shuffle", "decode", "route", "vote", "write"]
COLORS = {"read": "#9aa5b8", "encode": "#2559c4", "channel": "#16804f", "shuffle": "#e0a030",
          "decode": "#c7362d", "route": "#8a5cc2", "vote": "#4e5377", "write": "#c6d2e1"}

plt.rcParams.update({"figure.dpi": 150, "font.size": 10, "axes.spines.top": False,
                     "axes.spines.right": False, "axes.grid": True, "grid.alpha": 0.3})


def load(name):
    path = RES / name
    if not path.exists():
        return []
    with open(path, newline="") as f:
        rd = csv.reader(f)
        head = next(rd)
        rows = []
        for r in rd:
            extra = len(r) - len(head)
            if extra > 0:                     # label contained commas (e.g. "e8-static,1")
                r = [",".join(r[:extra + 1])] + r[extra + 1:]
            rows.append(dict(zip(head, r)))
    for r in rows:
        for k, v in r.items():
            try:
                r[k] = float(v)
            except (TypeError, ValueError):
                pass
    return rows


def median_by(rows, *keys):
    """Group rows by keys and return {key: {column: median}} for numeric columns."""
    groups = defaultdict(list)
    for r in rows:
        groups[tuple(r[k] for k in keys)].append(r)
    out = {}
    for k, grp in groups.items():
        med = {}
        for col in grp[0]:
            vals = [g[col] for g in grp if isinstance(g[col], float)]
            med[col] = st.median(vals) if vals else grp[0][col]
        med["n_reps"] = len(grp)
        med["spread"] = (max(g["t_total"] for g in grp) - min(g["t_total"] for g in grp)) if len(grp) > 1 else 0.0
        out[k] = med
    return dict(sorted(out.items()))


def save(fig, name):
    FIG.mkdir(parents=True, exist_ok=True)
    fig.tight_layout()
    fig.savefig(FIG / name)
    plt.close(fig)
    print("wrote", FIG / name)


def phase_bars(ax, labels, meds):
    bottom = [0.0] * len(meds)
    for p in PHASES:
        vals = [m[f"t_{p}_max"] for m in meds]
        if max(vals) <= 0:
            continue
        ax.bar(labels, vals, bottom=bottom, label=p, color=COLORS[p])
        bottom = [b + v for b, v in zip(bottom, vals)]
    ax.set_ylabel("time (s), slowest rank per phase")
    ax.legend(fontsize=8, ncol=4)


summary = []


def baseline():
    rows = load("e1_baseline.csv")
    if not rows:
        return
    m = median_by(rows, "input_mib")
    fig, ax = plt.subplots(figsize=(6, 4))
    phase_bars(ax, [f"{k[0]:g} MiB" for k in m], list(m.values()))
    ax.set_title("E1 serial baseline: where the time goes")
    save(fig, "e1_baseline_phases.png")
    for k, v in m.items():
        share = 100 * v["t_decode_max"] / v["t_total"]
        summary.append(f"| E1 serial | {k[0]:g} MiB | 1 core | {v['t_total']:.2f} s | decode {share:.0f}% of time | {v['n_reps']:.0f} |")


def strong(name, xcol, title, fname, label):
    rows = load(name)
    if not rows:
        return None
    m = median_by(rows, xcol)
    xs = [k[0] for k in m]
    t = [v["t_total"] for v in m.values()]
    t1 = t[0] * xs[0]                                   # reference: smallest run
    speed = [t1 / ti for ti in t]
    eff = [s / x for s, x in zip(speed, xs)]
    fig, (a1, a2) = plt.subplots(1, 2, figsize=(10, 4))
    a1.plot(xs, speed, "o-", color="#2559c4", label="measured")
    a1.plot(xs, xs, "--", color="#9aa5b8", label="ideal")
    a1.set_xscale("log", base=2); a1.set_yscale("log", base=2)
    a1.set_xlabel(label); a1.set_ylabel("speedup"); a1.legend(); a1.set_title(title)
    a2.plot(xs, [100 * e for e in eff], "o-", color="#c7362d")
    a2.set_xscale("log", base=2); a2.set_ylim(0, 110)
    a2.set_xlabel(label); a2.set_ylabel("parallel efficiency (%)"); a2.set_title("efficiency")
    save(fig, fname)
    fig, ax = plt.subplots(figsize=(7, 4))
    phase_bars(ax, [f"{x:g}" for x in xs], list(m.values()))
    ax.set_xlabel(label); ax.set_title(title + ": phase breakdown")
    save(fig, fname.replace(".png", "_phases.png"))
    for x, v, s, e in zip(xs, m.values(), speed, eff):
        summary.append(f"| {title} | {v['input_mib']:g} MiB | {x:g} | {v['t_total']:.2f} s | speedup {s:.1f}, efficiency {100*e:.0f}%, imbalance {v['decode_imbalance']:.2f} | {v['n_reps']:.0f} |")
    return m


def weak():
    rows = load("e3_weak_mpi.csv")
    if not rows:
        return
    m = median_by(rows, "ranks")
    xs = [k[0] for k in m]
    t1 = list(m.values())[0]["t_total"]
    fig, ax = plt.subplots(figsize=(6, 4))
    ax.plot(xs, [100 * t1 / v["t_total"] for v in m.values()], "o-", color="#16804f")
    ax.set_xscale("log", base=2); ax.set_ylim(0, 110)
    ax.set_xlabel("MPI ranks (fixed MiB per rank)"); ax.set_ylabel("weak-scaling efficiency (%)")
    ax.set_title("E3 weak scaling")
    save(fig, "e3_weak.png")


def bars(name, col, title, fname, xlabel):
    rows = load(name)
    if not rows:
        return
    m = median_by(rows, col)
    fig, ax = plt.subplots(figsize=(7, 4))
    phase_bars(ax, [str(k[0]) for k in m], list(m.values()))
    ax.set_xlabel(xlabel); ax.set_title(title)
    save(fig, fname)
    for k, v in m.items():
        summary.append(f"| {title} | {v['input_mib']:g} MiB | {k[0]} | {v['t_total']:.2f} s | decode {v['t_decode_max']:.2f} s | {v['n_reps']:.0f} |")


def sensitivity():
    for name, col, xl in [("e6_indel.csv", "p_ins", "insertion = deletion rate per base"),
                          ("e6_sub.csv", "p_sub", "substitution rate per base"),
                          ("e7_coverage.csv", "coverage", "mean read copies per oligo")]:
        rows = load(name)
        if not rows:
            continue
        m = median_by(rows, col)
        xs = [k[0] for k in m]
        fig, a1 = plt.subplots(figsize=(6, 4))
        a1.plot(xs, [v["t_decode_max"] for v in m.values()], "o-", color="#c7362d", label="decode time")
        a1.set_xlabel(xl); a1.set_ylabel("decode time (s)", color="#c7362d")
        a2 = a1.twinx()
        a2.plot(xs, [100 * v["oligos_lost"] / v["oligos"] for v in m.values()], "s--", color="#2559c4", label="oligos lost")
        a2.set_ylabel("oligos lost (%)", color="#2559c4")
        a1.set_title(name.replace(".csv", ""))
        save(fig, name.replace(".csv", ".png"))


def optimization():
    """E9: naive vs dedup repair, same input. Decodes and time, median of repetitions."""
    rows = load("e9_optimization.csv")
    if not rows:
        return
    m = median_by(rows, "label")
    labels = [k[0] for k in m]
    fig, (a1, a2) = plt.subplots(1, 2, figsize=(10, 4))
    a1.bar(labels, [v["t_decode_max"] for v in m.values()], color=["#9aa5b8" if "naive" in l else "#16804f" for l in labels])
    a1.set_ylabel("decode time (s)"); a1.set_title("E9 repair search: decode time")
    a2.bar(labels, [v["rs_attempts"] / 1e6 for v in m.values()], color=["#9aa5b8" if "naive" in l else "#16804f" for l in labels])
    a2.set_ylabel("Reed-Solomon decodes (millions)"); a2.set_title("E9 repair search: work")
    for a in (a1, a2):
        a.tick_params(axis="x", rotation=20)
    save(fig, "e9_optimization.png")
    for where in ("serial", "omp16"):
        n, d = m.get((f"e9-{where}-naive",)), m.get((f"e9-{where}-dedup",))
        if n and d:
            same = n["fingerprint_out"] == d["fingerprint_out"] and n["reads_repaired"] == d["reads_repaired"]
            summary.append(f"| E9 optimization ({where}) | {d['input_mib']:g} MiB | naive vs dedup | "
                           f"{n['t_total']:.2f} s vs {d['t_total']:.2f} s | decode {100*(1-d['t_decode_max']/n['t_decode_max']):.0f}% faster, "
                           f"{100*(1-d['rs_attempts']/n['rs_attempts']):.0f}% fewer decodes, same output: {'yes' if same else 'NO'} | {d['n_reps']:.0f} |")


def io():
    """E10: write bandwidth of each output method against the number of ranks."""
    rows = load("e10_io.csv")
    if not rows:
        return
    groups = defaultdict(list)
    for r in rows:
        groups[(r["output_mib"], r["io_mode"], r["ranks"])].append(r["mib_per_s"])
    sizes = sorted({k[0] for k in groups})
    fig, axes = plt.subplots(1, len(sizes), figsize=(5 * len(sizes), 4), squeeze=False)
    for ax, size in zip(axes[0], sizes):
        for mode, color in [("collective", "#2559c4"), ("independent", "#16804f"), ("gather", "#c7362d"), ("posix", "#4e5377")]:
            pts = sorted((k[2], st.median(v)) for k, v in groups.items() if k[0] == size and k[1] == mode)
            if pts:
                ax.plot([p[0] for p in pts], [p[1] for p in pts], "o-", color=color, label=mode)
                for ranks, bw in pts:
                    summary.append(f"| E10 output write | {size:g} MiB | {mode}, {ranks:g} rank(s) | n/a | {bw:.0f} MiB/s | {len(groups[(size, mode, ranks)])} |")
        ax.set_xscale("log", base=2); ax.set_xlabel("MPI ranks"); ax.set_ylabel("write bandwidth (MiB/s)")
        ax.set_title(f"E10 writing {size:g} MiB"); ax.legend()
    save(fig, "e10_io.png")


def ladder():
    """E12: original, + dedup repair, + product-table arithmetic. Decode time and speedup."""
    rows = load("e12_ladder.csv")
    if not rows:
        return
    m = median_by(rows, "label")
    names = {"v0": "original", "v1": "+ dedup repair", "v2": "+ product table"}
    fig, axes = plt.subplots(1, 2, figsize=(10, 4))
    for ax, where in zip(axes, ("serial", "omp16")):
        keys = [f"e12-{where}-{v}" for v in ("v0", "v1", "v2") if (f"e12-{where}-{v}",) in m]
        if not keys:
            continue
        vals = [m[(k,)]["t_total"] for k in keys]
        ax.bar([names[k[-2:]] for k in keys], vals, color=["#9aa5b8", "#2559c4", "#16804f"][:len(keys)])
        for i, v in enumerate(vals):
            ax.text(i, v, f"{vals[0] / v:.2f}x", ha="center", va="bottom", fontsize=9)
        ax.set_ylabel("total time (s), median"); ax.set_title(f"E12 {'1 core, 2 MiB' if where == 'serial' else '16 cores, 8 MiB'}")
        v0 = m[(keys[0],)]
        for k in keys:
            v = m[(k,)]
            same = v["fingerprint_out"] == v0["fingerprint_out"] and v["reads_repaired"] == v0["reads_repaired"]
            summary.append(f"| E12 ladder ({where}) | {v['input_mib']:g} MiB | {names[k[-2:]]} | {v['t_total']:.2f} s | "
                           f"{v0['t_total'] / v['t_total']:.2f}x vs original, decode {v['t_decode_max']:.2f} s, same output: {'yes' if same else 'NO'} | {v['n_reps']:.0f} |")
    save(fig, "e12_ladder.png")


def gpu():
    """E13: decode on the GPU vs the CPU builds on the same node and input."""
    rows = load("e13_gpu.csv")
    if not rows:
        return
    m = median_by(rows, "label")
    labels = sorted(k[0] for k in m)
    fig, ax = plt.subplots(figsize=(8, 4))
    ax.bar(labels, [m[(l,)]["t_decode_max"] for l in labels],
           color=["#c7362d" if "gpu" in l else "#2559c4" for l in labels])
    ax.set_ylabel("decode time (s), median, incl. GPU copies"); ax.set_title("E13 decode on GPU vs CPU")
    ax.tick_params(axis="x", rotation=25)
    save(fig, "e13_gpu.png")
    for l in labels:
        v = m[(l,)]
        cpu = m.get((l.replace("gpu", "cpu8"),))
        same = ""
        if "gpu" in l and cpu:
            same = f", same output as CPU: {'yes' if v['fingerprint_out'] == cpu['fingerprint_out'] and v['reads_repaired'] == cpu['reads_repaired'] else 'NO'}"
        summary.append(f"| E13 GPU | {v['input_mib']:g} MiB | {l} | {v['t_total']:.2f} s | decode {v['t_decode_max']:.2f} s{same} | {v['n_reps']:.0f} |")


if __name__ == "__main__":
    baseline()
    strong("e2_strong_omp.csv", "threads", "E2 OpenMP strong scaling", "e2_strong_omp.png", "OpenMP threads (1 rank)")
    strong("e2_strong_mpi.csv", "ranks", "E2 MPI strong scaling", "e2_strong_mpi.png", "MPI ranks (1 thread each)")
    weak()
    bars("e4_nodes.csv", "label", "E4 one vs two nodes", "e4_nodes.png", "placement")
    bars("e5_hybrid.csv", "label", "E5 ranks x threads", "e5_hybrid.png", "configuration")
    bars("e8_schedule.csv", "schedule", "E8 OpenMP schedule", "e8_schedule.png", "OMP_SCHEDULE")
    strong("e2b_physical_omp.csv", "threads", "E2b OpenMP, one thread per core", "e2b_physical_omp.png", "OpenMP threads, physical cores")
    strong("e2b_physical_mpi.csv", "ranks", "E2b MPI, one rank per core", "e2b_physical_mpi.png", "MPI ranks, physical cores")
    sensitivity()
    optimization()
    ladder()
    gpu()
    io()
    if summary:
        out = RES / "summary.md"
        out.write_text("| Experiment | Input | Resources | Time (median) | Notes | Reps |\n|---|---|---|---|---|---|\n"
                       + "\n".join(summary) + "\n")
        print("wrote", out)
    else:
        print(f"no CSV files found in {RES}")
