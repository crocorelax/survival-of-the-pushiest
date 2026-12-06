"""Report figures on the reverse penalty (series K without it, series M with it) and on the population diversity.

Usage:
    python tools/plot_reverse_fix.py --k results/serie_K/K_D_cam_t180 --m results/serie_M/M_D_cam_t180
           --k-odometry results/serie_K/K_eval_odometry --out results/figures_rapport/fig4_reverse_penalty.png
           --diversity-out results/figures_rapport/fig_diversity.png

Figure 1 (--out), two panels:
  left:  % of the buckets out on the 20 validation layouts (best individual), median over the seeds with the
         inter-quartile band; the stage changes of every seed as small ticks under the curves, and the median stage
         change of each series as a dashed line;
  right: the final validation score of each seed. Series K seeds are drawn hollow when they drive backwards more
         than forwards (distance_backward > distance_forward over the analysis layouts in --k-odometry).
Figure 2 (--diversity-out): mean standard deviation of the genes in the population (series M), median and IQR.
Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import glob
import os
import re

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

C_K, C_M, DARK = "#378ADD", "#D4537E", "#444441"


def read_runs(cond):
    runs = {}
    for d in sorted(glob.glob(os.path.join(cond, "seed_*"))):
        f = os.path.join(d, "generations.csv")
        if not os.path.exists(f):
            continue
        rows = list(csv.DictReader(open(f, newline="")))
        seed = int(re.search(r"seed_(\d+)", d).group(1))
        g = np.array([int(r["generation"]) for r in rows])
        st = np.array([int(r["stage"]) for r in rows])
        val = np.array([float(r["validation_percent_out"]) if r["validation_percent_out"] else np.nan for r in rows])
        div = np.array([float(r["diversity"]) for r in rows])
        runs[seed] = {"g": g, "stage": st, "val": val, "div": div}
    return runs


def backward_seeds(folder):
    out = set()
    for f in glob.glob(os.path.join(folder, "*_s*_t180.csv")):
        seed = int(re.search(r"_s(\d+)_t180", f).group(1))
        rows = list(csv.DictReader(open(f, newline="")))
        fwd = sum(float(r["distance_forward"]) for r in rows)
        back = sum(float(r["distance_backward"]) for r in rows)
        if back > fwd:
            out.add(seed)
    return out


def band(ax, runs, key, colour, label):
    g = next(iter(runs.values()))["g"]
    m = np.array([r[key] for r in runs.values()])
    keep = ~np.all(np.isnan(m), axis=0)
    q1, med, q3 = (np.nanpercentile(m[:, keep], q, axis=0) for q in (25, 50, 75))
    ax.fill_between(g[keep], q1, q3, color=colour, alpha=0.18, lw=0)
    ax.plot(g[keep], med, color=colour, lw=2, marker="o" if key == "val" else None, ms=3,
            label=f"{label} ({len(runs)} seeds)")


def stage_changes(run):
    return [int(run["g"][i]) for i in range(1, len(run["g"])) if run["stage"][i] > run["stage"][i - 1]]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--k", required=True)
    ap.add_argument("--m", required=True)
    ap.add_argument("--k-odometry", default="")
    ap.add_argument("--out", required=True)
    ap.add_argument("--diversity-out", default="")
    args = ap.parse_args()
    K, M = read_runs(args.k), read_runs(args.m)
    back = backward_seeds(args.k_odometry) if args.k_odometry else set()

    fig, (a1, a2) = plt.subplots(1, 2, figsize=(12, 4.8), gridspec_kw={"width_ratios": [2.6, 1]})
    band(a1, K, "val", C_K, "K, no reverse penalty")
    band(a1, M, "val", C_M, "M, reverse penalty")
    for runs, col, y in ((K, C_K, -4), (M, C_M, -7)):
        ch = [stage_changes(r) for r in runs.values()]
        for c in ch:
            for k, g in enumerate(c):
                a1.plot([g, g], [y - 1.4, y + 1.4], color=col, lw=1.6, alpha=0.7)
        for k in range(2):
            gs = [c[k] for c in ch if len(c) > k]
            if gs:
                med = np.median(gs)
                a1.axvline(med, color=col, ls="--", lw=1.4, alpha=0.9)
                a1.text(med * 1.04, 68 if col == C_K else 64, f"S{k + 2}", color=col, fontsize=9, fontweight="bold")
    a1.set_xscale("symlog", linthresh=10, linscale=0.6)   # linear up to 10, then logarithmic: the early generations get room
    a1.set_xlim(0, 460)
    a1.set_xticks([0, 5, 10, 20, 50, 100, 200, 450])
    a1.set_xticklabels(["0", "5", "10", "20", "50", "100", "200", "450"])
    a1.text(170, -5.5, "ticks: stage changes of each seed", fontsize=8, color=DARK, va="center", ha="left")
    a1.set_ylim(-10, 72)
    a1.set_xlabel("generation (linear up to 10, then logarithmic)")
    a1.set_ylabel("% of the buckets out (validation, best individual)")
    a1.legend(loc="upper left", bbox_to_anchor=(0.0, 0.9), fontsize=8.5, frameon=False)
    a1.set_title("Validation during evolution; dashed = median stage change", fontsize=10)

    finals = []
    for runs in (K, M):
        finals.append({s: r["val"][~np.isnan(r["val"])][-1] for s, r in runs.items()})
    a2.boxplot([list(f.values()) for f in finals], widths=0.5, showfliers=False,
               medianprops=dict(color=DARK, lw=1.5), boxprops=dict(color=DARK), whiskerprops=dict(color=DARK),
               capprops=dict(color=DARK))
    rng = np.random.default_rng(0)
    for i, (f, col) in enumerate(zip(finals, (C_K, C_M))):
        for s, v in f.items():
            x = i + 1 + rng.uniform(-0.12, 0.12)
            hollow = i == 0 and s in back
            a2.plot(x, v, "o", ms=7, mfc="white" if hollow else col, mec=col, mew=1.5, zorder=3)
    a2.set_xticks([1, 2])
    a2.set_xticklabels(["K\nno penalty", "M\nreverse penalty"])
    a2.set_ylabel("% out at the end (validation)")
    a2.set_title("Final score of each seed", fontsize=10)
    if back:
        a2.plot([], [], "o", mfc="white", mec=C_K, mew=1.5, label=f"drives backwards ({len(back)} of {len(K)})")
        a2.plot([], [], "o", mfc=C_K, mec=C_K, label="drives forwards")
        a2.legend(loc="upper center", bbox_to_anchor=(0.5, -0.2), fontsize=8, frameon=False, ncol=1)
    for a in (a1, a2):
        a.spines[["top", "right"]].set_visible(False)
    fig.tight_layout()
    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    fig.savefig(args.out, dpi=150)
    print("written:", args.out)

    if args.diversity_out:
        fig, ax = plt.subplots(figsize=(7, 3))
        band(ax, M, "div", C_M, "M_D_cam_t180")
        ax.set_xlabel("generation")
        ax.set_ylabel("mean gene std")
        ax.set_title("Diversity of the population (final configuration)", fontsize=10)
        ax.legend(fontsize=8.5, frameon=False)
        ax.spines[["top", "right"]].set_visible(False)
        fig.tight_layout()
        fig.savefig(args.diversity_out, dpi=150)
        print("written:", args.diversity_out)


if __name__ == "__main__":
    main()
