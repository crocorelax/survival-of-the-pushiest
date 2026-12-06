"""Genetic families ("species") of one evolutionary run: individuals grouped by how SIMILAR their genes are,
whatever their ancestors.

Needs genomes.csv, written by:  evolve ... --log-genomes 5   (every genome every 5 generations).

Distance between two genotypes: root mean square of the gene differences, d = sqrt(mean((a - b)^2)).
Species, as in NEAT (Stanley and Miikkulainen, 2002), with continuity over time:
  * each species has a representative: the mean genotype (centre) of its members at the previous logged
    generation, which moves smoothly with the species;
  * at each logged generation, individuals are taken best first and join the species whose representative is
    the closest, if it is closer than --delta; otherwise they found a new species;
  * a species with no member left is extinct.
Caveat: two networks can behave the same with their hidden neurons in another order (competing conventions),
so two "species" may be the same behaviour. Inside one lineage this does not happen (same neuron order).

Figure: species sizes over the generations (stacked), the genomes projected on their 2 main axes (PCA) at
three generations, and the number of species with the distances within and between species.

Run:  python tools/plot_species.py results/I_B_genomes/seed_1  [--delta 0.3] [--out figure.png]
Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import os
from collections import defaultdict

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

PALETTE = ["#378ADD", "#1D9E75", "#D4537E", "#EF9F27", "#7F77DD", "#E24B4A", "#0F6E56", "#185FA5",
           "#BA7517", "#993556", "#534AB7", "#5DCAA5", "#F0997B", "#85B7EB", "#97C459", "#888780"]
GREY, DARK = "#D3D1C7", "#444441"
MARKERS = ["o", "s", "^", "D", "v", "P", "X", "*"]


def read_genomes(run_dir):
    by_gen = defaultdict(list)
    with open(os.path.join(run_dir, "genomes.csv"), newline="") as f:
        r = csv.reader(f)
        next(r)
        for row in r:
            by_gen[int(row[0])].append((int(row[1]), [float(x) for x in row[3:]]))
    # ignore an incomplete last line or generation (file still being written)
    n_genes = max((len(genes) for rows in by_gen.values() for _, genes in rows), default=0)
    size = max(len(rows) for rows in by_gen.values())
    gens = [g for g in sorted(by_gen) if sum(len(x) == n_genes for _, x in by_gen[g]) == size]
    G = {g: np.array([genes for _, genes in sorted(by_gen[g])]) for g in gens}   # rows in rank order
    return gens, G


def read_islands(run_dir):
    isl = defaultdict(dict)
    path = os.path.join(run_dir, "population.csv")
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            if "island" in row and row["island"] != "":
                isl[int(row["generation"])][int(row["rank"])] = int(row["island"])
    return isl


def rms(a, b):
    return np.sqrt(np.mean((a - b) ** 2, axis=-1))


def speciate(gens, G, delta):
    """species[g] = array of species ids (rank order); continuity through representatives."""
    reps = {}                      # species id -> representative genome
    next_id = 0
    species = {}
    for g in gens:
        X = G[g]
        ids = np.empty(len(X), dtype=int)
        members = defaultdict(list)
        order = list(reps.keys())
        for i, x in enumerate(X):                 # best first (rank order)
            found, best_d = None, delta
            for s in order:
                d = rms(x, reps[s])
                if d < best_d:
                    found, best_d = s, d
            if found is None:
                found = next_id
                next_id += 1
                reps[found] = x
                order.append(found)
            ids[i] = found
            members[found].append(i)
        reps = {s: X[m].mean(axis=0) for s, m in members.items()}   # new representative: centre; empty species die
        species[g] = ids
    return species


def species_figure(run_dir, delta=0.3, out=None, title=None):
    gens, G = read_genomes(run_dir)
    islands = read_islands(run_dir)
    sp = speciate(gens, G, delta)
    P = len(G[gens[0]])
    all_ids = sorted({int(s) for g in gens for s in sp[g]})
    peak = {s: max(np.sum(sp[g] == s) for g in gens) for s in all_ids}
    big = [s for s in all_ids if peak[s] >= max(3, 0.05 * P)]
    colour = {s: PALETTE[k % len(PALETTE)] for k, s in enumerate(sorted(big, key=lambda s: -peak[s]))}

    fig = plt.figure(figsize=(13, 9))
    gs = fig.add_gridspec(3, 3, height_ratios=[2.2, 1.6, 1.0])
    ax = fig.add_subplot(gs[0, :])
    table = np.array([[np.sum(sp[g] == s) for g in gens] for s in all_ids], dtype=float)
    bottom = np.zeros(len(gens))
    for j, s in enumerate(all_ids):
        top = bottom + table[j]
        ax.fill_between(gens, bottom, top, color=colour.get(s, GREY), lw=0.15, edgecolor="white")
        bottom = top
    ax.set_xlim(gens[0], gens[-1])
    ax.set_ylim(0, P)
    ax.set_ylabel("individuals per species")
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    name = "/".join(os.path.normpath(run_dir).split(os.sep)[-2:])
    ax.set_title(title or f"Genetic families (species): genotypes closer than {delta} (RMS gene difference) "
                          f"to a species representative - {name}", fontsize=10.5)

    # PCA snapshots at three generations
    snaps = [gens[min(len(gens) - 1, len(gens) // 8)], gens[len(gens) // 2], gens[-1]]
    for c, g in enumerate(snaps):
        a = fig.add_subplot(gs[1, c])
        X = G[g]
        Xc = X - X.mean(axis=0)
        U, S, Vt = np.linalg.svd(Xc, full_matrices=False)
        Y = Xc @ Vt[:2].T
        expl = (S[:2] ** 2).sum() / (S ** 2).sum() * 100
        for i in range(len(X)):
            isl = islands.get(g, {}).get(i, 0)
            a.scatter(Y[i, 0], Y[i, 1], s=26 if i else 70, color=colour.get(int(sp[g][i]), GREY),
                      marker=MARKERS[isl % len(MARKERS)], edgecolor=DARK if i == 0 else "none", lw=1.0, alpha=0.9)
        a.set_title(f"generation {g}: {len(set(sp[g].tolist()))} species ({expl:.0f} % of the variance shown)",
                    fontsize=9)
        a.set_xticks([])
        a.set_yticks([])
        if c == 1:
            many = any(islands.values()) and max(max(v.values()) for v in islands.values() if v) > 0
            a.set_xlabel("genotypes on their 2 main axes (PCA); colour = species, big dot = best individual"
                         + ("; marker = island" if many else ""), fontsize=8.5, color=DARK)

    a3 = fig.add_subplot(gs[2, :2])
    n_species = [len(set(sp[g].tolist())) for g in gens]
    n_big = [sum(1 for s in set(sp[g].tolist()) if np.sum(sp[g] == s) >= max(3, 0.05 * P)) for g in gens]
    a3.plot(gens, n_species, color="#378ADD", lw=1.6, label="species")
    a3.plot(gens, n_big, color="#1D9E75", lw=1.6, label=f"species with at least {max(3, int(0.05 * P))} individuals")
    a3.set_ylabel("species")
    a3.set_xlabel("generation")
    a3.legend(fontsize=8, frameon=False)
    for side in ("top", "right"):
        a3.spines[side].set_visible(False)

    a4 = fig.add_subplot(gs[2, 2])
    within, between = [], []
    for g in gens:
        X, ids = G[g], sp[g]
        cents = {s: X[ids == s].mean(axis=0) for s in set(ids.tolist())}
        within.append(np.mean([rms(X[i], cents[int(ids[i])]) for i in range(len(X))]))
        cs = np.array(list(cents.values()))
        between.append(np.mean([rms(cs[i], cs[j]) for i in range(len(cs)) for j in range(i + 1, len(cs))])
                       if len(cs) > 1 else np.nan)
    a4.plot(gens, within, color="#D4537E", lw=1.4, label="within a species")
    a4.plot(gens, between, color="#444441", lw=1.4, label="between species")
    a4.set_title("mean RMS distance", fontsize=9)
    a4.set_xlabel("generation")
    a4.legend(fontsize=7.5, frameon=False)
    for side in ("top", "right"):
        a4.spines[side].set_visible(False)

    fig.tight_layout(rect=(0, 0, 1, 1))
    out = out or os.path.join(run_dir, "species.png")
    fig.savefig(out, dpi=150)
    plt.close(fig)
    return out, gens, n_species, n_big


def distances_summary(run_dir):
    """Median pairwise RMS distance at a few generations: helps to choose --delta."""
    gens, G = read_genomes(run_dir)
    for g in [gens[0], gens[len(gens) // 4], gens[len(gens) // 2], gens[-1]]:
        X = G[g]
        d = [rms(X[i], X[j]) for i in range(len(X)) for j in range(i + 1, len(X))]
        print(f"generation {g}: pairwise RMS distance median {np.median(d):.3f}, 10 % {np.percentile(d, 10):.3f}, "
              f"90 % {np.percentile(d, 90):.3f}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("run_dir")
    ap.add_argument("--delta", type=float, default=0.3, help="species threshold (RMS gene difference)")
    ap.add_argument("--out")
    ap.add_argument("--title")
    ap.add_argument("--distances", action="store_true", help="only print the distances, to choose --delta")
    a = ap.parse_args()
    if a.distances:
        distances_summary(a.run_dir)
    else:
        print(species_figure(a.run_dir, a.delta, a.out, a.title)[0])
