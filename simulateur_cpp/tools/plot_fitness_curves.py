"""Task 6: best and mean fitness per generation, averaged over the seeds, with a spread band.

Usage:
    python tools/plot_fitness_curves.py results/serie_M/M_D_cam_t180 --out fitness_curves.png [--title "..."]

Reads generations.csv of every seed_<s> sub-directory. Left: best and mean fitness of the population per
generation (median over the seeds, band = inter-quartile range); the vertical lines are the median generations
of the stage changes (the fitness function changes there, so the curves jump). Right: the validation score
(% of the buckets out on the 20 fixed validation layouts, best individual), median and inter-quartile range.

Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import glob
import os
import statistics

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

BEST, MEAN, VAL, DARK = "#378ADD", "#EF9F27", "#1D9E75", "#444441"


def band(series):
    n = min(len(s) for s in series)
    med, q1, q3 = [], [], []
    for g in range(n):
        v = sorted(s[g] for s in series)
        if len(v) > 1:
            a, b, c = statistics.quantiles(v, n=4, method="inclusive")
        else:
            a = b = c = v[0]
        q1.append(a); med.append(b); q3.append(c)
    return list(range(n)), med, q1, q3


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run_folder")
    ap.add_argument("--out", required=True)
    ap.add_argument("--title", default="")
    args = ap.parse_args()
    runs = []
    for d in sorted(glob.glob(os.path.join(args.run_folder, "seed_*"))):
        f = os.path.join(d, "generations.csv")
        if os.path.exists(f):
            runs.append(list(csv.DictReader(open(f, newline=""))))
    if not runs:
        raise SystemExit("no generations.csv in " + args.run_folder)
    best = [[float(r["best_fitness"]) for r in rows] for rows in runs]
    mean = [[float(r["mean_fitness"]) for r in rows] for rows in runs]
    changes = []
    for rows in runs:
        st = [int(r["stage"]) for r in rows]
        changes.append([g for g in range(1, len(st)) if st[g] != st[g - 1]])
    fig, (a1, a2) = plt.subplots(1, 2, figsize=(13, 4.6))
    for series, colour, label in ((best, BEST, "best individual"), (mean, MEAN, "population mean")):
        x, med, q1, q3 = band(series)
        a1.plot(x, med, color=colour, lw=1.6, label=f"{label} (median of {len(runs)} seeds)")
        a1.fill_between(x, q1, q3, color=colour, alpha=0.2, lw=0)
    for k in range(max(len(c) for c in changes)):
        gs = [c[k] for c in changes if len(c) > k]
        if gs:
            g = statistics.median(gs)
            a1.axvline(g, color=DARK, lw=0.8, ls="--")
            a1.text(g + 3, a1.get_ylim()[1] * 0.95 if k == 0 else a1.get_ylim()[1] * 0.85, f"stage {k + 2}", fontsize=8, color=DARK)
    a1.set_xlabel("generation"); a1.set_ylabel("fitness (mean over the K = 5 layouts of the generation)")
    a1.set_title("Fitness per generation (band = inter-quartile range over the seeds)", fontsize=10)
    a1.legend(fontsize=8, frameon=False, loc="lower right")
    val = []
    for rows in runs:
        val.append([(int(r["generation"]), float(r["validation_percent_out"])) for r in rows if r["validation_percent_out"]])
    gens = [g for g, _ in val[0]]
    vals = [[v for _, v in s] for s in val]
    _, med, q1, q3 = band(vals)
    a2.plot(gens[:len(med)], med, color=VAL, lw=1.6, marker="o", ms=2.5)
    a2.fill_between(gens[:len(med)], q1, q3, color=VAL, alpha=0.2, lw=0)
    a2.set_xlabel("generation"); a2.set_ylabel("% of the buckets out (validation, best individual)")
    a2.set_title("Validation (20 fixed layouts, not used by the evolution)", fontsize=10)
    for ax in (a1, a2):
        for side in ("top", "right"):
            ax.spines[side].set_visible(False)
    if args.title:
        fig.suptitle(args.title, fontsize=11, color=DARK)
    fig.tight_layout()
    fig.savefig(args.out, dpi=150)
    print("written:", args.out)


if __name__ == "__main__":
    main()
