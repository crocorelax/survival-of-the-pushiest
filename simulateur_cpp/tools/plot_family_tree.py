"""Nested lineage figure ("family tree" Muller plot) of one evolutionary run: families AND their sub-families.

Two levels of ancestry, followed through the `parent` column of population.csv:
  * family     = the ancestor of the individual at the start of the current MACRO window (every --macro
                 generations, default 90): each individual of that generation founds a family.
                 One colour per family (grey for the families that die out before the end of the window).
  * sub-family = the ancestor at the start of the current SUB window (every --sub generations, default 30):
                 a branch of the family. Drawn as shades of the family colour.
At a thin white vertical line the sub-families are re-founded; at a thick one, the families too.
Bands of the same family stay together, so you see both "who dominates" and "how it is split into branches".
Lower panel: number of families and of sub-families alive at each generation.

Run:  python tools/plot_family_tree.py results/I_B/seed_1  [--macro 90 --sub 30] [--out figure.png]
Written with an AI assistant (declare it in the report).
"""
import argparse
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import to_rgb
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from plot_lineages import PALETTE, DARK, read_generations, read_population, labels_from  # noqa: E402

GREY = "#C9C7BD"
SHADES = [0.0, 0.35, -0.25, 0.55, -0.4, 0.2, 0.7, -0.12]   # >0: towards white, <0: towards black


def shade(colour, k):
    r, g, b = to_rgb(colour)
    f = SHADES[k % len(SHADES)]
    if f >= 0:
        return (r + (1 - r) * f, g + (1 - g) * f, b + (1 - b) * f)
    return (r * (1 + f), g * (1 + f), b * (1 + f))


def family_tree(run_dir, macro=90, sub=30, out=None, title=None):
    if macro % sub:
        raise SystemExit("--macro must be a multiple of --sub")
    gens, family, parent = read_population(run_dir)
    g2, stages, _, div = read_generations(run_dir)
    T, P = family.shape
    n_fam = np.zeros(T)
    n_sub = np.zeros(T)

    fig, (ax, ax2) = plt.subplots(2, 1, figsize=(12, 7.2), sharex=True, gridspec_kw={"height_ratios": [3.3, 1]})
    last_labels = []
    for S in range(0, T, macro):
        E = min(S + macro, T)
        L1 = labels_from(family, parent, S)
        # colour of each family: by its size at the end of the macro window (survivors only)
        end_sizes = np.bincount(L1[E - 1], minlength=P)
        survivors = [f for f in np.argsort(-end_sizes) if end_sizes[f] > 0]
        fam_colour = {f: PALETTE[(k + 4 * (S // macro)) % len(PALETTE)] for k, f in enumerate(survivors)}
        for s in range(S, E, sub):
            e = min(s + sub, E)
            L2 = labels_from(family, parent, s)
            x = list(gens[s:e])
            ks = list(range(s, e))
            if e < T:                      # draw up to the next window, with the same counts: no gap
                x.append(gens[e])
                ks.append(e - 1)
            keys = sorted({(int(L1[k][i]), int(L2[k][i])) for k in range(s, e) for i in range(P)})
            index = {kv: j for j, kv in enumerate(keys)}
            table = np.zeros((len(keys), len(ks)))
            for c, k in enumerate(ks):
                for i in range(P):
                    table[index[(int(L1[k][i]), int(L2[k][i]))], c] += 1
            for k in range(s, e):
                n_fam[k] = len(set(L1[k].tolist()))
                n_sub[k] = len(set(zip(L1[k].tolist(), L2[k].tolist())))
            bottom = np.zeros(len(ks))
            rank_in_family = {}
            prev_family = None
            for j, (f, b) in enumerate(keys):
                r = rank_in_family.get(f, 0)
                rank_in_family[f] = r + 1
                base = fam_colour.get(f, GREY)
                top = bottom + table[j]
                if table[j].max() > 0:
                    ax.fill_between(x, bottom, top, color=shade(base, r), lw=0.15, edgecolor="white")
                if prev_family is not None and f != prev_family and (f in fam_colour or prev_family in fam_colour):
                    ax.plot(x, bottom, color="white", lw=1.3)                 # border between two families
                prev_family = f
                bottom = top
            ax.axvline(gens[s], color="white", lw=2.6 if s == S else 0.9, zorder=4)
        if E == T:
            sizes = np.bincount(L1[T - 1], minlength=P)
            L2 = labels_from(family, parent, ((T - 1) // sub) * sub)
            for f in survivors:
                branches = len({int(L2[T - 1][i]) for i in range(P) if L1[T - 1][i] == f})
                last_labels.append((f, int(sizes[f]), branches, fam_colour[f]))

    # labels on the right: size of each family at the end, and its number of branches
    pos, y0 = {}, 0.0
    order = sorted({int(f) for f in labels_from(family, parent, ((T - 1) // macro) * macro)[T - 1]})
    sizes = {f: n for f, n, _, _ in last_labels}
    for f in order:
        pos[f] = y0 + sizes.get(f, 0) / 2
        y0 += sizes.get(f, 0)
    placed = []
    for f, n, br, col in sorted(last_labels, key=lambda t: pos[t[0]]):
        y = max(pos[f], placed[-1] + P * 0.04) if placed else pos[f]
        placed.append(y)
        ax.text(gens[-1] + 0.012 * (gens[-1] - gens[0] + 1), y, f"{n} ({br} br.)", va="center", fontsize=8.3,
                color=col, weight="bold")

    for k in range(1, len(stages)):
        if stages[k] != stages[k - 1]:
            for a in (ax, ax2):
                a.axvline(g2[k], color=DARK, lw=0.9, ls="--", zorder=5)
            ax.text(g2[k], P * 1.01, f"S{stages[k]}", ha="center", va="bottom", fontsize=8.5, color=DARK)
    ax.set_xlim(gens[0], gens[-1])
    ax.set_ylim(0, P)
    ax.set_ylabel("individuals")
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    name = os.path.normpath(run_dir).split(os.sep)
    ax.set_title(title or f"Families (colours, re-founded every {macro} generations) and their branches "
                          f"(shades, re-founded every {sub}) - {'/'.join(name[-2:])}", fontsize=10.5, pad=16)

    ax2.plot(gens, n_fam, color="#378ADD", lw=1.6, label=f"families (founded at the last thick line)")
    ax2.plot(gens, n_sub, color="#D4537E", lw=1.3, label=f"branches (founded at the last thin line)")
    ax2.set_yscale("log")
    ax2.set_ylabel("alive (log)")
    ax2.set_xlabel("generation")
    ax2.legend(fontsize=8, frameon=False, loc="upper right")
    ax2.spines["top"].set_visible(False)
    fig.tight_layout()
    out = out or os.path.join(run_dir, "family_tree.png")
    fig.savefig(out, dpi=150)
    plt.close(fig)
    return out, gens, n_fam, n_sub


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("run_dir")
    ap.add_argument("--macro", type=int, default=90, help="families re-founded every MACRO generations")
    ap.add_argument("--sub", type=int, default=30, help="sub-families re-founded every SUB generations")
    ap.add_argument("--out")
    ap.add_argument("--title")
    a = ap.parse_args()
    print(family_tree(a.run_dir, a.macro, a.sub, a.out, a.title)[0])
