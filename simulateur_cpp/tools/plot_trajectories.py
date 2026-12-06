"""Trajectory plots (Task 6 / Task 7) from a trace written by `evaluate --trace`.

Usage:
    python tools/plot_trajectories.py trace.csv --config experiments/serie_M/M_D_cam_t180.json --out traj.png
           [--layouts 1000003,1000017] [--titles "Scenario 1|Scenario 2"] [--cols 3]

One panel per layout: the arena (walls, gaps in dashed green, T-wall, light), the path of the robot coloured by
time (dark = start, light = end), its start (triangle) and end pose, the start of every bucket (orange disc) and the
path it was pushed along (orange line); a bucket pushed out ends with a cross outside the wall.

Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import math
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from arena_draw import arena_params, draw_arena  # noqa: E402

BUCKET, DARK = "#EF9F27", "#444441"


def read_trace(path):
    episodes = {}
    for r in csv.DictReader(open(path, newline="")):
        episodes.setdefault(int(r["layout_seed"]), []).append(r)
    return episodes


def panel(ax, rows, a, title):
    draw_arena(ax, a)
    xs = [float(r["x"]) for r in rows]
    ys = [float(r["y"]) for r in rows]
    T = float(rows[-1]["t"]) or 1.0
    pts = list(zip(xs, ys))
    segs = [[pts[i], pts[i + 1]] for i in range(len(pts) - 1)]
    lc = LineCollection(segs, cmap="viridis", lw=1.2, zorder=3)
    lc.set_array([float(r["t"]) for r in rows[1:]])
    lc.set_clim(0, T)
    ax.add_collection(lc)
    th0 = float(rows[0]["theta"])
    ax.plot([xs[0]], [ys[0]], marker=(3, 0, math.degrees(th0) - 90), ms=11, color="#3C3489", zorder=6)
    ax.add_patch(plt.Circle((xs[-1], ys[-1]), a["robot_radius"], fill=False, ec="#3C3489", lw=1.2, zorder=6))
    n_out = n = 0
    for k in range(8):
        if not rows[0][f"b{k}x"]:
            continue
        n += 1
        bx = [float(r[f"b{k}x"]) for r in rows]
        by = [float(r[f"b{k}y"]) for r in rows]
        ax.add_patch(plt.Circle((bx[0], by[0]), a["bucket_radius"], color=BUCKET, alpha=0.85, zorder=4))
        ax.plot(bx, by, color=BUCKET, lw=1.4, zorder=4)
        if rows[-1][f"b{k}in"] == "0":
            n_out += 1
            ax.plot([bx[-1]], [by[-1]], marker="x", ms=7, mew=2, color="#993C1D", zorder=6)
    ax.set_title(f"{title}\n{n_out} / {n} buckets out in {T:.0f} s", fontsize=9, color=DARK)
    return lc


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("trace")
    ap.add_argument("--config", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--layouts", default="", help="comma list (default: every layout of the trace)")
    ap.add_argument("--titles", default="", help="one title per layout, separated by |")
    ap.add_argument("--cols", type=int, default=3)
    args = ap.parse_args()
    a = arena_params(args.config)
    episodes = read_trace(args.trace)
    seeds = [int(s) for s in args.layouts.split(",") if s] or sorted(episodes)
    titles = args.titles.split("|") if args.titles else [f"layout {s}" for s in seeds]
    cols = min(args.cols, len(seeds))
    rows_n = math.ceil(len(seeds) / cols)
    fig, axes = plt.subplots(rows_n, cols, figsize=(4.6 * cols, 4.9 * rows_n), squeeze=False)
    lc = None
    for i, s in enumerate(seeds):
        lc = panel(axes[i // cols][i % cols], episodes[s], a, titles[i] if i < len(titles) else f"layout {s}")
    for j in range(len(seeds), rows_n * cols):
        axes[j // cols][j % cols].axis("off")
    if lc is not None:
        cb = fig.colorbar(lc, ax=axes.ravel().tolist(), fraction=0.02, pad=0.01)
        cb.set_label("time (s): robot path", fontsize=8)
    fig.savefig(args.out, dpi=150, bbox_inches="tight")
    print("written:", args.out)


if __name__ == "__main__":
    main()
