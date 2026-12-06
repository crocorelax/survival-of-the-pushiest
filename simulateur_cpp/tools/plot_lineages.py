"""Lineage figure (Muller plot) of one evolutionary run: how the families of the initial population
spread or die out over the generations.

Every individual of the initial population founds a family (its index). A child belongs to the family
of the parent that gave it the most genes (ea.cpp, make_child). At each generation, the height of a
band is the number of individuals of that family: diversity is many thin bands, convergence is a
few wide ones. The numbers on the right are the sizes of the surviving families at the last
generation. Vertical dashed lines mark the stage changes of the staged fitness.

Without crossover, all the individuals descend from one founder after a few dozen generations at most.
To keep seeing the dynamics later in the run, the families can be re-founded every N generations
(--refound-every N) or at each stage change (--refound-at-stages): at a white line, every individual
of that generation founds a new family, followed through the `parent` column of population.csv.

Run:  python tools/plot_lineages.py results/E1_tournament/seed_1  [--refound-every 20] [--out figure.png]
Reads population.csv and generations.csv written by `evolve` (ea_tools.cpp, RunLog).
Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import json
import os
from collections import defaultdict

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

PALETTE = ["#378ADD", "#1D9E75", "#D4537E", "#EF9F27", "#7F77DD", "#E24B4A", "#0F6E56", "#185FA5",
           "#BA7517", "#993556", "#534AB7", "#5DCAA5", "#F0997B", "#85B7EB", "#97C459", "#888780"]
EXTINCT = "#D3D1C7"
DARK = "#444441"


def read_population(run_dir):
    """family[g][rank] and parent[g][rank] as integer arrays (generations x population)."""
    fam, par = defaultdict(dict), defaultdict(dict)
    with open(os.path.join(run_dir, "population.csv"), newline="") as f:
        for row in csv.DictReader(f):
            g, r = int(row["generation"]), int(row["rank"])
            fam[g][r] = int(row["family"])
            par[g][r] = int(row.get("parent", -1) or -1)
    gens = sorted(fam)
    n = max(len(fam[g]) for g in gens)
    family = np.array([[fam[g][r] for r in range(n)] for g in gens])
    parent = np.array([[par[g][r] for r in range(n)] for g in gens])
    return np.array(gens), family, parent


def labels_from(family, parent, start):
    """Families founded at generation index `start`: each individual of that generation founds one.
    start = 0 uses the families written by the EA (founders = initial population)."""
    if start == 0:
        return family
    lab = np.full_like(family, -1)
    lab[start] = np.arange(family.shape[1])
    for k in range(start + 1, family.shape[0]):
        if (parent[k] < 0).any():
            raise SystemExit("population.csv has no parent column: re-run evolve to use --refound-*")
        lab[k] = lab[k - 1][parent[k]]
    return lab


def counts(lab, k0, k1):
    """table[family, generation] for generations k0 .. k1-1."""
    n = lab.shape[1]
    return np.array([[np.sum(lab[k] == f) for k in range(k0, k1)] for f in range(n)], dtype=float)


def read_generations(run_dir):
    rows = []
    with open(os.path.join(run_dir, "generations.csv"), newline="") as f:
        rows = list(csv.DictReader(f))
    gens = np.array([int(r["generation"]) for r in rows])
    stages = np.array([int(r["stage"]) for r in rows])
    n_fam = np.array([int(r["n_families"]) for r in rows])
    div = np.array([float(r["diversity"]) for r in rows])
    return gens, stages, n_fam, div


def lineage_figure(run_dir, out=None, title=None, refound_every=0, refound_at_stages=False, by_island=False):
    gens, family, parent = read_population(run_dir)
    g2, stages, n_fam, div = read_generations(run_dir)
    pop = family.shape[1]
    if by_island:                       # island model: group the families by the island their founder came from
        with open(os.path.join(run_dir, "params.json")) as fh:
            params = json.load(fh)
        n_islands, per_island = int(params.get("islands", 1)), int(params["pop_size"])
        family = family // per_island
        refound_every, refound_at_stages = 0, False

    # segments: the families are re-founded at the start of each segment (default: one segment)
    starts = {0}
    if refound_every > 0:
        starts |= set(range(0, len(gens), refound_every))
    if refound_at_stages:
        starts |= {k for k in range(1, len(stages)) if stages[k] != stages[k - 1]}
    starts = sorted(starts) + [len(gens)]

    fig, (ax, ax2) = plt.subplots(2, 1, figsize=(11, 6.8), sharex=True, gridspec_kw={"height_ratios": [3.2, 1]})
    span = gens[-1] - gens[0] + 1
    for s0, s1 in zip(starts[:-1], starts[1:]):
        lab = labels_from(family, parent, s0)
        # the last generation of a segment is drawn again as the first of the next one: no gap
        table = counts(lab, s0, s1)
        x = gens[s0:s1]
        if s1 < len(gens):          # extend to the start of the next segment with the same counts
            x = np.append(x, gens[s1])
            table = np.hstack([table, table[:, -1:]])
        final = table[:, -1]
        survivors = [i for i in np.argsort(-final) if final[i] > 0]
        seg = starts.index(s0)              # another colour in each segment: a new founder, a new family
        colour = {i: PALETTE[(k + 3 * seg) % len(PALETTE)] for k, i in enumerate(survivors)}
        if by_island:                   # one fixed colour per founder island, extinct ones included
            colour = {i: PALETTE[i % len(PALETTE)] for i in range(table.shape[0]) if table[i].max() > 0}
        bottom = np.zeros(len(x))
        label_pos = []
        for i in range(table.shape[0]):     # fixed order (rank at the founding generation)
            top = bottom + table[i]
            if table[i].max() > 0:
                ax.fill_between(x, bottom, top, color=colour.get(i, EXTINCT), lw=0.25, edgecolor="white",
                                zorder=3 if i in colour else 2)
            if final[i] > 0:
                label_pos.append(((bottom[-1] + top[-1]) / 2, f"island {i}: {int(final[i])}" if by_island else str(int(final[i])),
                                  colour[i]))
            bottom = top
        if s0 > 0:
            ax.axvline(gens[s0], color="white", lw=2.5, zorder=4)
        if s1 == len(gens):                  # sizes of the surviving families, on the right
            label_pos.sort()
            placed = []
            for y, n, col in label_pos:
                y_lab = max(y, placed[-1] + pop * 0.035) if placed else y
                placed.append(y_lab)
                ax.text(gens[-1] + 0.012 * span, y_lab, str(n), va="center", fontsize=8.5, color=col, weight="bold")

    changes = [k for k in range(1, len(stages)) if stages[k] != stages[k - 1]]
    for k in changes:
        for a in (ax, ax2):
            a.axvline(g2[k], color=DARK, lw=0.9, ls="--", zorder=5)
        ax.text(g2[k], pop * 1.01, f"S{stages[k]}", ha="center", va="bottom", fontsize=8.5, color=DARK)
    ax.text(gens[0], pop * 1.01, f"S{stages[0]}", ha="left", va="bottom", fontsize=8.5, color=DARK)

    ax.set_xlim(gens[0], gens[-1])
    ax.set_ylim(0, pop)
    ax.set_ylabel("individuals per family")
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    name = os.path.basename(os.path.normpath(run_dir))
    how = "families of the initial population" if len(starts) == 2 else "families re-founded at each white line"
    if by_island:
        how = f"individuals grouped by the island of their founder, {n_islands} islands"
    ax.set_title(title or f"Lineages over the generations ({how}) - {name}", fontsize=10.5, pad=16)

    ax2.plot(g2, n_fam, color="#378ADD", lw=1.8, label="families of the initial population still present")
    ax2.set_ylabel("families", color="#378ADD")
    ax2.set_ylim(0, max(n_fam) * 1.05)
    ax3 = ax2.twinx()
    ax3.plot(g2, div, color="#D4537E", lw=1.4, label="diversity (mean gene std)")
    ax3.set_ylabel("diversity", color="#D4537E")
    ax3.set_ylim(0, max(div) * 1.1 if max(div) > 0 else 1)
    ax2.set_xlabel("generation")
    lines = [l for l in ax2.get_lines() + ax3.get_lines() if not l.get_label().startswith("_")]
    ax2.legend(lines, [l.get_label() for l in lines], fontsize=8, frameon=False, loc="upper right")
    ax2.spines["top"].set_visible(False)
    ax3.spines["top"].set_visible(False)

    fig.tight_layout()
    out = out or os.path.join(run_dir, "lineages.png")
    fig.savefig(out, dpi=150)
    plt.close(fig)
    return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("run_dir")
    ap.add_argument("--out")
    ap.add_argument("--title")
    ap.add_argument("--refound-every", type=int, default=0,
                    help="re-found the families every N generations (each individual of that generation founds one)")
    ap.add_argument("--refound-at-stages", action="store_true", help="re-found the families at each stage change")
    ap.add_argument("--by-island", action="store_true",
                    help="island model: group the individuals by the island their founder came from")
    a = ap.parse_args()
    print(lineage_figure(a.run_dir, a.out, a.title, a.refound_every, a.refound_at_stages, a.by_island))
