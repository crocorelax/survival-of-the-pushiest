"""NEAT runs (series N): how the structure of the networks grew, and how many species lived.

Usage:
    python tools/plot_neat.py results/serie_N/N_NEAT_cam_t180 --out results/serie_N/neat_structure.png

Reads neat.csv (written by evolve for NEAT runs) in every seed_<s> sub-directory and draws, over the generations:
the number of species, the hidden nodes and the enabled connections of the best network (thick) and the mean
over the population (thin). The networks of the fixed architectures have, for comparison: D 9 hidden nodes and
184 weights, B 9 hidden nodes and 128 weights (the minimal NEAT network: 0 hidden nodes, 24 connections).

Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import glob
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

COLOURS = ["#378ADD", "#D4537E", "#1D9E75", "#EF9F27", "#7F77DD", "#E24B4A", "#5F5E5A", "#0F6E56", "#993C1D", "#3C3489"]
DARK = "#444441"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run_folder")
    ap.add_argument("--out", required=True)
    args = ap.parse_args()
    seeds = sorted(glob.glob(os.path.join(args.run_folder, "seed_*")), key=lambda d: int(d.rsplit("_", 1)[1]))
    runs = []
    for d in seeds:
        f = os.path.join(d, "neat.csv")
        if os.path.exists(f):
            runs.append((os.path.basename(d), list(csv.DictReader(open(f, newline="")))))
    if not runs:
        raise SystemExit("no neat.csv in " + args.run_folder)

    fig, axes = plt.subplots(1, 3, figsize=(14, 4.4))
    panels = [("Species", "n_species", None), ("Hidden nodes", "best_hidden_nodes", "mean_hidden_nodes"),
              ("Enabled connections", "best_connections", "mean_connections")]
    print("| Seed | Species (end) | Hidden nodes of the best | Connections of the best |")
    print("|---|---|---|---|")
    for k, (name, rows) in enumerate(runs):
        c = COLOURS[k % len(COLOURS)]
        gen = [int(r["generation"]) for r in rows]
        for ax, (title, best, mean) in zip(axes, panels):
            ax.plot(gen, [float(r[best]) for r in rows], color=c, lw=1.6, label=name)
            if mean:
                ax.plot(gen, [float(r[mean]) for r in rows], color=c, lw=0.8, alpha=0.5)
        last = rows[-1]
        print(f"| {name} | {last['n_species']} | {last['best_hidden_nodes']} | {last['best_connections']} |")
    for ax, (title, _, _) in zip(axes, panels):
        ax.set_title(title, fontsize=10.5)
        ax.set_xlabel("generation")
        for side in ("top", "right"):
            ax.spines[side].set_visible(False)
    axes[0].legend(fontsize=8, frameon=False)
    fig.suptitle("NEAT: thick line = best network of the generation, thin line = population mean", fontsize=10, color=DARK)
    fig.tight_layout()
    fig.savefig(args.out, dpi=150)
    print("written:", args.out)


if __name__ == "__main__":
    main()
