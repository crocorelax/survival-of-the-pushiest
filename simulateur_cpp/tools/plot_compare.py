"""Compare several conditions of an experiment (Task 3, section 4.5), each run with several seeds.

    python tools/plot_compare.py results/E1_truncation results/E1_tournament --out results/E1.png

Each argument is the output directory of `evolve` for one condition: either one run, or one
sub-directory seed_<s> per seed. The figure shows, for each condition, the median over the seeds and
the inter-quartile range (band) of:
  M1  validation % of buckets pushed out (best individual, fixed validation layouts)
  M2  stage of the staged fitness
  M3  diversity of the population (mean gene standard deviation)
  and the number of families of the initial population still present,
plus a box plot of M1 at the end of the run. A table with the medians and a two-sided exact
Mann-Whitney U test (each condition against the first one) is printed and written next to the figure.
Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import glob
import itertools
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

COLOURS = ["#378ADD", "#D4537E", "#1D9E75", "#EF9F27", "#7F77DD", "#E24B4A"]
DARK = "#444441"


def run_dirs(cond_dir):
    seeds = sorted(glob.glob(os.path.join(cond_dir, "seed_*")), key=lambda d: int(d.rsplit("_", 1)[1]))
    return seeds if seeds else [cond_dir]


def read_run(run_dir):
    with open(os.path.join(run_dir, "generations.csv"), newline="") as f:
        rows = list(csv.DictReader(f))
    col = lambda k: np.array([float(r[k]) if r[k] != "" else np.nan for r in rows])
    return {"generation": col("generation"), "stage": col("stage"), "validation": col("validation_percent_out"),
            "diversity": col("diversity"), "families": col("n_families"), "best": col("best_fitness")}


def mann_whitney_exact(x, y):
    """Two-sided exact p-value of the Mann-Whitney U test (small samples, no ties correction needed)."""
    x, y = list(x), list(y)
    allv = x + y
    n = len(x)

    def u_stat(a, b):
        return sum((ai > bj) + 0.5 * (ai == bj) for ai in a for bj in b)

    u_obs = u_stat(x, y)
    centre = len(x) * len(y) / 2
    us = []
    for idx in itertools.combinations(range(len(allv)), n):
        a = [allv[i] for i in idx]
        b = [allv[i] for i in range(len(allv)) if i not in idx]
        us.append(u_stat(a, b))
    us = np.array(us)
    return float(np.mean(np.abs(us - centre) >= abs(u_obs - centre) - 1e-12)), u_obs


def band(ax, x, runs, key, colour, label):
    data = np.array([r[key] for r in runs])
    if key == "validation":                   # measured every N generations only
        keep = ~np.all(np.isnan(data), axis=0)
        x, data = x[keep], data[:, keep]
    med = np.nanmedian(data, axis=0)
    q1, q3 = np.nanpercentile(data, 25, axis=0), np.nanpercentile(data, 75, axis=0)
    ax.plot(x, med, color=colour, lw=1.8, label=label, marker="o" if key == "validation" else None, ms=3)
    ax.fill_between(x, q1, q3, color=colour, alpha=0.18, lw=0)


def compare(cond_dirs, out, labels=None):
    labels = labels or [os.path.basename(os.path.normpath(d)) for d in cond_dirs]
    conds = []
    for d in cond_dirs:
        runs = [read_run(r) for r in run_dirs(d)]
        n = min(len(r["generation"]) for r in runs)
        runs = [{k: v[:n] for k, v in r.items()} for r in runs]
        conds.append(runs)

    fig = plt.figure(figsize=(13, 8))
    gs = fig.add_gridspec(2, 3, width_ratios=[1, 1, 0.6])
    axes = {"validation": fig.add_subplot(gs[0, 0]), "stage": fig.add_subplot(gs[0, 1]),
            "diversity": fig.add_subplot(gs[1, 0]), "families": fig.add_subplot(gs[1, 1])}
    titles = {"validation": "M1: validation, % of buckets out (best individual)", "stage": "M2: stage of the fitness",
              "diversity": "M3: diversity (mean gene std)", "families": "families of the initial population"}
    for (key, ax) in axes.items():
        for k, runs in enumerate(conds):
            band(ax, runs[0]["generation"], runs, key, COLOURS[k % len(COLOURS)], f"{labels[k]} ({len(runs)} runs)")
        ax.set_title(titles[key], fontsize=10)
        ax.set_xlabel("generation")
        for side in ("top", "right"):
            ax.spines[side].set_visible(False)
    axes["validation"].legend(fontsize=8, frameon=False)
    axes["stage"].set_yticks(range(1, 6))

    finals = []
    for runs in conds:
        v = []
        for r in runs:
            vals = r["validation"][~np.isnan(r["validation"])]
            v.append(vals[-1] if len(vals) else np.nan)
        finals.append(np.array(v))
    axb = fig.add_subplot(gs[:, 2])
    bp = axb.boxplot([f[~np.isnan(f)] for f in finals], patch_artist=True, widths=0.55,
                     medianprops=dict(color=DARK, lw=1.5))
    for k, patch in enumerate(bp["boxes"]):
        patch.set_facecolor(COLOURS[k % len(COLOURS)])
        patch.set_alpha(0.35)
    for k, f in enumerate(finals):
        axb.scatter(np.full(len(f), k + 1) + np.linspace(-0.08, 0.08, len(f)), f, s=14, color=COLOURS[k % len(COLOURS)], zorder=3)
    axb.set_xticks(range(1, len(conds) + 1))
    axb.set_xticklabels(labels, rotation=30, ha="right", fontsize=8.5)
    axb.set_title("M1 at the end of the run", fontsize=10)
    axb.set_ylabel("% of buckets out (validation)")
    for side in ("top", "right"):
        axb.spines[side].set_visible(False)
    fig.suptitle("Median over the seeds, band = inter-quartile range", fontsize=10.5, color=DARK)
    fig.tight_layout()
    fig.savefig(out, dpi=150)
    plt.close(fig)

    lines = ["condition | runs | median M1 end (%) | IQR | median final stage | p (Mann-Whitney vs first)",
             "---|---|---|---|---|---"]
    for k, (runs, f) in enumerate(zip(conds, finals)):
        stages = [r["stage"][-1] for r in runs]
        p = "-" if k == 0 else f"{mann_whitney_exact(finals[0][~np.isnan(finals[0])], f[~np.isnan(f)])[0]:.3f}"
        lines.append(f"{labels[k]} | {len(runs)} | {np.nanmedian(f):.1f} | {np.nanpercentile(f, 25):.1f}-"
                     f"{np.nanpercentile(f, 75):.1f} | {np.median(stages):.0f} | {p}")
    table = "\n".join(lines)
    with open(os.path.splitext(out)[0] + "_table.md", "w") as fh:
        fh.write(table + "\n")
    print(table)
    return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("conditions", nargs="+")
    ap.add_argument("--out", default="comparison.png")
    ap.add_argument("--labels", nargs="*")
    a = ap.parse_args()
    print(compare(a.conditions, a.out, a.labels))
