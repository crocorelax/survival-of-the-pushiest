"""Report figure 1: the arena with a start layout and the robot's IR rays (left), and the robot with every sensor (right).

Usage:
    python tools/plot_robot_arena.py --config experiments/serie_M/M_D_cam_t180.json
           --trace results/final/scenarios/trace_scenarios.csv --layout 1000027 --out results/figures_rapport/fig1_arena_robot.png

Left: the start of one test layout (first row of an `evaluate --trace` file): walls, gaps, T-wall, light, buckets, the robot
and its 8 IR rays drawn up to the first wall, T-wall or bucket they hit (range 2.83 m, the diagonal of the arena).
Right: the robot from above at true scale, with the input index of every sensor (same colours as the Task 1 figures).
Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import json
import math
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.lines import Line2D
from matplotlib.patches import Circle, Patch, Rectangle, Wedge

from arena_draw import arena_params, draw_arena

C_IR, C_LIGHT, C_CAM = "#E24B4A", "#EF9F27", "#378ADD"
DARK, BUCKET = "#444441", "#EF9F27"


def wall_segments(a):
    """The walls (gaps left out) and the edges of the T-wall, as segments."""
    L, g = a["L"], a["gap_width"]
    corners = [(0, 0), (L, 0), (L, L), (0, L)]
    segs = []
    for side in range(4):
        p0, p1 = np.array(corners[side], float), np.array(corners[(side + 1) % 4], float)
        d = (p1 - p0) / L
        c = a["gap_centres"][side] * L
        segs += [(p0, p0 + d * (c - g / 2)), (p0 + d * (c + g / 2), p1)]
    cx, cy = a["t_centre"]
    h = a["thick"] + a["stem"]
    top = cy + h / 2
    for (x0, y0, w, hh) in ((cx - a["bar"] / 2, top - a["thick"], a["bar"], a["thick"]),
                            (cx - a["thick"] / 2, top - h, a["thick"], a["stem"])):
        q = [np.array(v) for v in ((x0, y0), (x0 + w, y0), (x0 + w, y0 + hh), (x0, y0 + hh))]
        segs += [(q[i], q[(i + 1) % 4]) for i in range(4)]
    return segs


def ray_length(o, d, segs, circles, rmax):
    """Distance from o along unit vector d to the first segment or circle (bucket), at most rmax."""
    best = rmax
    for p, q in segs:
        e = q - p
        den = d[0] * e[1] - d[1] * e[0]
        if abs(den) < 1e-12:
            continue
        w = p - o
        t = (w[0] * e[1] - w[1] * e[0]) / den
        s = (w[0] * d[1] - w[1] * d[0]) / den
        if t > 0 and 0 <= s <= 1:
            best = min(best, t)
    for c, r in circles:
        w = o - c
        b = w @ d
        disc = b * b - (w @ w - r * r)
        if disc >= 0:
            t = -b - math.sqrt(disc)
            if t > 0:
                best = min(best, t)
    return best


def arena_panel(ax, a, row, sim):
    draw_arena(ax, a)
    rr, rb = a["robot_radius"], a["bucket_radius"]
    x, y, th = float(row["x"]), float(row["y"]), float(row["theta"])
    buckets = [np.array([float(row[f"b{k}x"]), float(row[f"b{k}y"])]) for k in range(8) if row.get(f"b{k}x")]
    for b in buckets:
        ax.add_patch(Circle(b, rb, facecolor=BUCKET, edgecolor="#854F0B", lw=0.8, zorder=4))
    segs = wall_segments(a)
    rmax = sim.get("ir_ranges", [2.83] * 8)[0]
    for ang in sim.get("ir_angles_deg", [15, 45, 90, 150, -150, -90, -45, -15]):
        d = np.array([math.cos(th + math.radians(ang)), math.sin(th + math.radians(ang))])
        o = np.array([x, y]) + d * rr
        t = ray_length(o, d, segs, [(b, rb) for b in buckets], rmax)
        e = o + d * t
        ax.plot([o[0], e[0]], [o[1], e[1]], color=C_IR, lw=0.9, ls=(0, (4, 3)), zorder=3)
        ax.plot(*e, "o", ms=3, color=C_IR, zorder=3)
    f = np.array([math.cos(th), math.sin(th)])
    cam = np.array([x, y]) + f * rr
    deg = math.degrees(th)
    ax.add_patch(Wedge(cam, sim.get("cam_range", 0.5), deg - 17.5, deg + 17.5, facecolor=C_CAM, alpha=0.15,
                       edgecolor=C_CAM, lw=0.8, zorder=3))
    ax.add_patch(Circle((x, y), rr, facecolor="#E6F1FB", edgecolor="#185FA5", lw=1.2, zorder=5))
    ax.annotate("", xy=(x + f[0] * 0.07, y + f[1] * 0.07), xytext=(x, y),
                arrowprops=dict(arrowstyle="-|>", color="#185FA5", lw=1.2), zorder=6)
    L = a["L"]
    ax.text(L / 2, -0.11, "gap (0.30 m)", ha="center", va="top", fontsize=8, color="#1D9E75")
    ax.text(a["light"][0] + 0.08, a["light"][1] - 0.02, "light", ha="left", va="top", fontsize=8, color="#854F0B")
    ax.text(a["t_centre"][0], a["t_centre"][1] + 0.38, "T-wall", ha="center", va="bottom", fontsize=8, color=DARK)
    ax.set_title(f"Arena 2 m x 2 m, start of test layout {row['layout_seed']}:\n"
                 f"{len(buckets)} buckets, IR rays drawn to the first obstacle they hit", fontsize=10)


def robot_panel(ax, sim):
    rr, wb, rb = sim.get("robot_radius", 0.08), sim.get("wheel_base", 0.14), sim.get("bucket_radius", 0.05)
    ir = sim.get("ir_angles_deg", [15, 45, 90, 150, -150, -90, -45, -15])
    ax.set_aspect("equal")
    ax.axis("off")
    ax.set_xlim(-0.46, 0.46)
    ax.set_ylim(-0.33, 0.66)
    up = 90.0

    def p(r, a_deg):
        a = math.radians(up + a_deg)
        return np.array([r * math.cos(a), r * math.sin(a)])

    cam = p(rr, 0)
    ax.add_patch(Wedge(cam, sim.get("cam_range", 0.5), up - 17.5, up + 17.5, facecolor=C_CAM, alpha=0.10,
                       edgecolor=C_CAM, lw=0.8))
    for a in (40, -40):
        q = p(rr, a)
        ax.add_patch(Wedge(q, 0.13, up + a - 90, up + a + 90, facecolor=C_LIGHT, alpha=0.10, edgecolor="none"))
        ax.annotate("", xy=q + p(0.06, a), xytext=q, arrowprops=dict(arrowstyle="-|>", color=C_LIGHT, lw=1.4))
    for a in ir:   # the rays go on up to 2.83 m: drawn cut, with an arrow
        q, e = p(rr, a), p(rr + 0.17, a)
        ax.annotate("", xy=e, xytext=q, arrowprops=dict(arrowstyle="-|>", color=C_IR, lw=1, ls=(0, (4, 3))))
    for side in (-1, 1):
        ax.add_patch(Rectangle((side * wb / 2 - 0.008, -0.03), 0.016, 0.06, facecolor=DARK, zorder=3))
    ax.add_patch(Circle((0, 0), rr, facecolor="#E6F1FB", edgecolor="#185FA5", lw=1.5, zorder=2))
    ax.annotate("", xy=(0, 0.055), xytext=(0, -0.02), arrowprops=dict(arrowstyle="-|>", color="#185FA5", lw=1.6), zorder=4)
    ax.text(0, -0.035, "forward", ha="center", va="top", fontsize=7.5, color="#185FA5", zorder=4)
    R, phi = sim.get("plate_radius", 0.08), np.radians(np.linspace(-70, 70, 40))
    cy = rr + sim.get("plate_gap", 0.005) + R
    ax.plot(R * np.sin(phi), cy - R * np.cos(phi), color=DARK, lw=3, solid_capstyle="round", zorder=3)
    ax.add_patch(Circle((0, rr + 0.005 + 0.004 + rb + 0.003), rb, facecolor="none", edgecolor="#BA7517", lw=1, ls=(0, (3, 2))))
    for i, a in enumerate(ir):
        ax.plot(*p(rr, a), "o", ms=6, color=C_IR, zorder=5)
        t = p(rr + 0.235, a)
        ax.text(t[0], t[1], f"x{i}\nIR {a:+.0f}°".replace("-", "−"), ha="center", va="center", fontsize=8, color=C_IR)
    for a, name in ((40, "x8  light\nfront-left (+40°)"), (-40, "x9  light\nfront-right (−40°)")):
        q = p(rr, a)
        ax.plot(*q, "o", ms=8, color=C_LIGHT, mec="#854F0B", zorder=5)
        t = p(rr + 0.16, a + (22 if a > 0 else -22))
        ax.text(t[0], t[1], name, ha="center", va="center", fontsize=8, color="#854F0B")
    ax.plot(*cam, "s", ms=7, color=C_CAM, mec="#0C447C", zorder=6)
    ax.text(0.13, 0.52, "x10  camera\n35° field of view\nrange 0.5 m\n(sees buckets only;\nwalls hide them)",
            ha="left", va="center", fontsize=8, color="#0C447C")
    ax.annotate("", xy=(-wb / 2, -0.12), xytext=(wb / 2, -0.12), arrowprops=dict(arrowstyle="<->", color=DARK, lw=0.8))
    ax.text(0, -0.135, f"wheel base {wb:.2f} m", ha="center", va="top", fontsize=8, color=DARK)
    ax.annotate("", xy=(0, 0), xytext=(p(rr, 120)), arrowprops=dict(arrowstyle="<->", color=DARK, lw=0.8))
    ax.text(-0.085, -0.06, f"r = {rr:.2f} m", ha="right", va="center", fontsize=8, color=DARK)
    ax.annotate("pushing plate\n(curved, hollow forward)", xy=(0.06, 0.135), xytext=(0.17, 0.36), fontsize=8, color=DARK,
                arrowprops=dict(arrowstyle="-", color=DARK, lw=0.6))
    ax.annotate("bucket (r = 0.05 m)\nfor scale", xy=(-0.05, 0.15), xytext=(-0.33, 0.25), fontsize=8, color="#854F0B",
                arrowprops=dict(arrowstyle="-", color="#854F0B", lw=0.6))
    rng = sim.get("ir_ranges", [2.83])[0]
    leg = [Line2D([], [], color=C_IR, lw=1, ls=(0, (4, 3)), marker="o", ms=5,
                  label=f"IR distance sensor, beam ±1°, range {rng:.2f} m (cut here)"),
           Patch(facecolor=C_LIGHT, alpha=0.35, label="light sensor, half-plane it reacts to"),
           Patch(facecolor=C_CAM, alpha=0.25, edgecolor=C_CAM, label="camera field of view")]
    ax.legend(handles=leg, loc="upper left", fontsize=8, frameon=False)
    ax.set_title("The robot from above (true scale), with the input index of every sensor", fontsize=10)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--config", required=True)
    ap.add_argument("--trace", required=True)
    ap.add_argument("--layout", required=True)
    ap.add_argument("--out", required=True)
    args = ap.parse_args()
    sim = json.load(open(args.config)).get("simulator", {})
    row = next(r for r in csv.DictReader(open(args.trace, newline="")) if r["layout_seed"] == args.layout)
    fig, (a1, a2) = plt.subplots(1, 2, figsize=(14, 7), gridspec_kw={"width_ratios": [1, 1.05]})
    arena_panel(a1, arena_params(args.config), row, sim)
    robot_panel(a2, sim)
    fig.tight_layout()
    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    fig.savefig(args.out, dpi=150, bbox_inches="tight")
    print("written:", args.out)


if __name__ == "__main__":
    main()
