"""Evolved plate (series P): how the shape of the pushing plate evolved, and what the final plates look like.

Usage:
    python tools/plot_plate.py results/serie_P/P_D_cam_t180_plate --out results/serie_P/plate_evolution.png

Reads, for every seed_<s> sub-directory of the run folder:
  * generations.csv: columns best_plate_length, best_plate_bend (plate of the best robot of each generation) and
    median_plate_length, median_plate_bend (median over the population), written by evolve with evolve_plate;
  * best_genome.txt: header "... plate <length> <bend> ...", the plate of the final best robot.
Draws three panels: plate length and plate bend over the generations (one line per seed: best robot, thin line:
population median), and the final plate of each seed drawn on the robot body, next to the reference plate of
the fixed-plate runs (length 0.195 m, bend 140 deg). Also prints a table of the final plates.

Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import glob
import math
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

COLOURS = ["#378ADD", "#D4537E", "#1D9E75", "#EF9F27", "#7F77DD", "#E24B4A", "#5F5E5A", "#0F6E56", "#993C1D", "#3C3489"]
DARK = "#444441"
ROBOT_RADIUS, PLATE_GAP = 0.08, 0.005          # sim.hpp defaults (body radius, gap body -> plate)
REFERENCE = (0.195, 140.0)                     # the fixed plate of all the other runs


def plate_points(length, bend_deg, n=40):
    """Arc of the plate in the robot frame (x forward), same formula as sim.cpp plate_local_points."""
    if length <= 1e-3:
        return [], []
    k = math.radians(bend_deg) / length
    front = ROBOT_RADIUS + PLATE_GAP
    xs, ys = [], []
    for i in range(n + 1):
        u = -length / 2 + length * i / n
        if k < 1e-9:
            xs.append(front)
            ys.append(u)
        else:
            a = k * u
            xs.append(front + (1 - math.cos(a)) / k)
            ys.append(math.sin(a) / k)
    return xs, ys


def read_seed(run_dir):
    """Per-generation plate columns and the final plate of one seed."""
    rows = list(csv.DictReader(open(os.path.join(run_dir, "generations.csv"), newline="")))
    if not rows or "best_plate_length" not in rows[0]:
        return None
    final = None
    header = open(os.path.join(run_dir, "best_genome.txt")).readline().split()
    if "plate" in header:
        i = header.index("plate")
        final = (float(header[i + 1]), float(header[i + 2]))
    col = lambda k: [float(r[k]) for r in rows]
    return {"gen": col("generation"), "best_len": col("best_plate_length"), "best_bend": col("best_plate_bend"),
            "med_len": col("median_plate_length"), "med_bend": col("median_plate_bend"), "final": final,
            "validation": [float(r["validation_percent_out"]) for r in rows if r["validation_percent_out"]]}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run_folder")
    ap.add_argument("--out", required=True)
    args = ap.parse_args()

    seeds = sorted(glob.glob(os.path.join(args.run_folder, "seed_*")), key=lambda d: int(d.rsplit("_", 1)[1]))
    data = [(os.path.basename(d), read_seed(d)) for d in seeds]
    data = [(name, d) for name, d in data if d]
    if not data:
        raise SystemExit("no run with an evolved plate in " + args.run_folder)

    fig = plt.figure(figsize=(14, 4.8))
    ax_len, ax_bend, ax_shape = fig.add_subplot(1, 3, 1), fig.add_subplot(1, 3, 2), fig.add_subplot(1, 3, 3)
    for k, (name, d) in enumerate(data):
        c = COLOURS[k % len(COLOURS)]
        ax_len.plot(d["gen"], [100 * x for x in d["best_len"]], color=c, lw=1.6, label=name)
        ax_len.plot(d["gen"], [100 * x for x in d["med_len"]], color=c, lw=0.8, alpha=0.5)
        ax_bend.plot(d["gen"], d["best_bend"], color=c, lw=1.6)
        ax_bend.plot(d["gen"], d["med_bend"], color=c, lw=0.8, alpha=0.5)
    for ax, title, unit, ref in ((ax_len, "plate length", "cm", 100 * REFERENCE[0]), (ax_bend, "plate bend", "deg", REFERENCE[1])):
        ax.axhline(ref, color=DARK, lw=1, ls="--")
        ax.set_title(title[0].upper() + title[1:], fontsize=10.5)
        ax.set_xlabel("generation")
        ax.set_ylabel(unit)
        for side in ("top", "right"):
            ax.spines[side].set_visible(False)
    ax_len.legend(fontsize=8, frameon=False)

    # final plates drawn on the robot (robot seen from above, facing right)
    body = plt.Circle((0, 0), ROBOT_RADIUS, color="#DDDDDA", zorder=1)
    ax_shape.add_patch(body)
    xs, ys = plate_points(*REFERENCE)
    ax_shape.plot(xs, ys, color=DARK, lw=2.5, ls="--", label=f"fixed plate ({100 * REFERENCE[0]:.0f} cm, {REFERENCE[1]:.0f}°)", zorder=2)
    print("| Seed | Plate length | Plate bend | Validation at the end |")
    print("|---|---|---|---|")
    for k, (name, d) in enumerate(data):
        if not d["final"]:
            continue
        length, bend = d["final"]
        xs, ys = plate_points(length, bend)
        if xs:
            ax_shape.plot(xs, ys, color=COLOURS[k % len(COLOURS)], lw=2, label=f"{name}: {100 * length:.0f} cm, {bend:.0f}°", zorder=3)
        else:
            ax_shape.plot([], [], color=COLOURS[k % len(COLOURS)], lw=2, label=f"{name}: no plate")
        val = d["validation"][-1] if d["validation"] else float("nan")
        print(f"| {name} | {100 * length:.1f} cm | {bend:.0f} deg | {val:.1f} % |")
    ax_shape.set_aspect("equal")
    ax_shape.set_xlim(-0.12, 0.42)
    ax_shape.set_ylim(-0.24, 0.24)
    ax_shape.set_title("Final plates (robot seen from above, facing right)", fontsize=10.5)
    ax_shape.legend(fontsize=7.5, frameon=False, loc="lower right")
    ax_shape.axis("off")
    fig.suptitle("Thick line: best robot of the generation, thin line: population median, dashed: fixed plate of the other runs",
                 fontsize=10, color=DARK)
    fig.tight_layout()
    fig.savefig(args.out, dpi=150)
    print("written:", args.out)


if __name__ == "__main__":
    main()
