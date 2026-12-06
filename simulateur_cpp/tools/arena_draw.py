"""Drawing of the arena (walls with their gaps, T-wall, light) from an experiment file, for the trajectory figures.
Same geometry as sim.cpp (Arena::from_config). Written with an AI assistant (declare it in the report)."""
import json

import matplotlib.patches as mpatches

WALL, GAP, T_COLOUR, LIGHT = "#444441", "#1D9E75", "#5F5E5A", "#EF9F27"


def arena_params(config_path):
    sim = json.load(open(config_path)).get("simulator", {})
    return {
        "L": sim.get("arena_size", 2.0),
        "gap_width": sim.get("gap_width", 0.3),
        "gap_centres": sim.get("gap_centres", [0.5, 0.5, 0.5, 0.5]),
        "light": sim.get("light_pos", [0.05, 1.95]),
        "bar": sim.get("t_bar_length", 0.8),
        "stem": sim.get("t_stem_length", 0.5),
        "thick": sim.get("t_thickness", 0.05),
        "t_centre": sim.get("t_centre", [1.0, 1.0]),
        "robot_radius": sim.get("robot_radius", 0.08),
        "bucket_radius": sim.get("bucket_radius", 0.05),
    }


def draw_arena(ax, a):
    L, g = a["L"], a["gap_width"]
    corners = [(0, 0), (L, 0), (L, L), (0, L)]          # sides: bottom, right, top, left (sim.cpp order)
    for side in range(4):
        p0, p1 = corners[side], corners[(side + 1) % 4]
        d = ((p1[0] - p0[0]) / L, (p1[1] - p0[1]) / L)
        c = a["gap_centres"][side] * L
        s0, s1 = c - g / 2, c + g / 2
        pt = lambda s: (p0[0] + d[0] * s, p0[1] + d[1] * s)
        for u, v in ((0, s0), (s1, L)):
            (x0, y0), (x1, y1) = pt(u), pt(v)
            ax.plot([x0, x1], [y0, y1], color=WALL, lw=3, solid_capstyle="butt", zorder=2)
        (x0, y0), (x1, y1) = pt(s0), pt(s1)
        ax.plot([x0, x1], [y0, y1], color=GAP, lw=2, ls=(0, (2, 2)), zorder=2)
    cx, cy = a["t_centre"]
    h = a["thick"] + a["stem"]
    top = cy + h / 2
    ax.add_patch(mpatches.Rectangle((cx - a["bar"] / 2, top - a["thick"]), a["bar"], a["thick"], color=T_COLOUR, zorder=2))
    ax.add_patch(mpatches.Rectangle((cx - a["thick"] / 2, top - h), a["thick"], a["stem"], color=T_COLOUR, zorder=2))
    ax.plot([a["light"][0]], [a["light"][1]], marker="*", ms=14, color=LIGHT, mec=WALL, zorder=5)
    ax.set_xlim(-0.15, L + 0.15)
    ax.set_ylim(-0.15, L + 0.15)
    ax.set_aspect("equal")
    ax.set_xticks([])
    ax.set_yticks([])
    for s in ax.spines.values():
        s.set_visible(False)
