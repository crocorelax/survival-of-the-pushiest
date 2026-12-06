"""Figures for the report, Task 3 (selection and crossover).

Same colour code as Task 1: purple = genes into a hidden neuron, pink = recurrent genes (memory),
teal = genes into a wheel. In the crossover figures, a dark cell = gene inherited from parent 1,
a light cell = gene inherited from parent 2.
Run: python make_figures.py  (writes PNG files into figures/)
"""
import os

import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, FancyBboxPatch, Patch, Rectangle

OUT = "figures"
os.makedirs(OUT, exist_ok=True)
C_IR, C_CAM = "#E24B4A", "#378ADD"
C_HID, C_REC, C_WHEEL = "#7F77DD", "#D4537E", "#1D9E75"
C_HID_L, C_REC_L, C_WHEEL_L = "#CECBF6", "#F4C0D1", "#9FE1CB"
GREY, DARK = "#B4B2A9", "#444441"
N_POP = 50


# ---------------------------------------------------------------- selection pressure
def p_tournament(n, k):
    """Probability that the individual of rank r (1 = best) wins one tournament of size k (drawn with replacement)."""
    r = np.arange(1, n + 1)
    return ((n - r + 1) ** k - (n - r) ** k) / n ** k


def p_truncation(n, frac):
    m = int(round(frac * n))
    p = np.zeros(n)
    p[:m] = 1.0 / m
    return p


def selection_figure():
    n = N_POP
    r = np.arange(1, n + 1)
    fig, ax = plt.subplots(figsize=(10, 4.4))
    curves = [("truncation, best 20 %", p_truncation(n, 0.2), DARK, "-"),
              ("tournament, k = 2", p_tournament(n, 2), "#9FC5EB", "-"),
              ("tournament, k = 3", p_tournament(n, 3), C_CAM, "-"),
              ("tournament, k = 5", p_tournament(n, 5), "#185FA5", "-")]
    for name, p, col, ls in curves:
        half = p[n // 2:].sum() * 100
        ax.plot(r, p * 100, ls, color=col, lw=2, drawstyle="steps-mid" if "trunc" in name else "default",
                label=f"{name}   (parents from the worse half: {half:.1f} %)")
    ax.axvline(n / 2 + 0.5, color=GREY, lw=0.8, ls=":")
    ax.text(n / 2 + 1, 9.2, "worse half of the population", fontsize=8.5, color=DARK)
    ax.set_xlabel(f"rank in the population (1 = best, population of {n})")
    ax.set_ylabel("chance of being chosen as a parent (%)")
    ax.set_xlim(0.5, n + 0.5)
    ax.set_ylim(0, 10.5)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    ax.legend(fontsize=8.5, frameon=False)
    ax.set_title("Selection pressure: chance of each rank to be chosen for one parent slot", fontsize=10.5)
    fig.tight_layout()
    fig.savefig(f"{OUT}/selection_pressure.png", dpi=150)
    plt.close(fig)


# ---------------------------------------------------------------- crossover operators (gene level)
def blocks(arch):
    b = [(f"h{j}", 12, C_HID, C_HID_L) for j in range(1, 10)]
    if arch == "C":
        b += [(f"r{j}", 9, C_REC, C_REC_L) for j in range(1, 10)]
    b += [("yL", 10, C_WHEEL, C_WHEEL_L), ("yR", 10, C_WHEEL, C_WHEEL_L)]
    return b


def per_gene(arch, block_origin):
    out = []
    for (_, n, _, _), o in zip(blocks(arch), block_origin):
        out += [o] * n
    return out


def draw_row(ax, y, arch, origin, label, note, names=False):
    x = 0
    g = 0
    for name, n, c, cl in blocks(arch):
        for i in range(n):
            ax.add_patch(Rectangle((x + i, y), 1, 0.7, facecolor=c if origin[g + i] == 0 else cl,
                                   edgecolor="white", lw=0.15))
        ax.add_patch(Rectangle((x, y), n, 0.7, fill=False, edgecolor=DARK, lw=0.7))
        if names:
            ax.text(x + n / 2, y + 0.85, name, ha="center", va="bottom", fontsize=7.5, color=DARK)
        x += n
        g += n
    ax.text(-3, y + 0.35, label, ha="right", va="center", fontsize=9)
    ax.text(x + 3, y + 0.35, note, ha="left", va="center", fontsize=8.3, color=DARK)
    return x


def crossover_figure_B():
    rng = np.random.default_rng(3)
    G = 128
    hid = [0, 1, 1, 0, 1, 0, 0, 1, 0]
    rows = [("Parent 1", [0] * G, "", True),
            ("Parent 2", [1] * G, "", False),
            ("One-point", [0] * 41 + [1] * (G - 41), "cut at a random gene: here inside h4, which is cut in two", False),
            ("Uniform, gene by gene", list(rng.integers(0, 2, G)), "every neuron is a mix of both parents", False),
            ("Uniform, block by block", per_gene("B", hid + [0, 1]),
             "whole neurons, but yL and yR may come from different parents", False),
            ("Block by block,\nwheels together (R1)", per_gene("B", hid + [0, 0]),
             "whole neurons, and yL, yR always from the same parent", False)]
    fig, ax = plt.subplots(figsize=(15, 5.2))
    for i, (lab, o, note, names) in enumerate(rows):
        y = (len(rows) - 1 - i) * 1.25 - (0.35 if i >= 2 else 0)
        draw_row(ax, y, "B", o, lab, note, names)
    ax.axhline((len(rows) - 2) * 1.25 - 0.4, xmin=0.02, xmax=0.6, color=GREY, lw=0.8)
    ax.set_xlim(-30, 215)
    ax.set_ylim(-0.7, len(rows) * 1.25 + 0.2)
    ax.axis("off")
    ax.legend(handles=[Patch(facecolor=C_HID, label="from parent 1 (dark)"),
                       Patch(facecolor=C_HID_L, label="from parent 2 (light)")],
              loc="upper right", fontsize=8.5, frameon=False)
    ax.set_title("Crossover operators on the genotype of architecture B (128 genes, blocks h1...h9, yL, yR)",
                 fontsize=10.5)
    fig.tight_layout()
    fig.savefig(f"{OUT}/crossover_operators_B.png", dpi=150)
    plt.close(fig)


def crossover_figure_C():
    hid = [0, 1, 1, 0, 1, 0, 0, 1, 0]
    rec_free = [1, 1, 0, 0, 0, 1, 0, 0, 1]
    rows = [("Parent 1", [0] * 209, "", True),
            ("Parent 2", [1] * 209, "", False),
            ("Block by block,\nh_j and r_j independent", per_gene("C", hid + rec_free + [0, 0]),
             "the memory of h1, h2, h5, h8, h9 comes\nfrom the other parent than its input weights", False),
            ("Block by block,\nr_j follows h_j (R2)", per_gene("C", hid + hid + [0, 0]),
             "each hidden neuron keeps all its\nincoming weights from one parent", False)]
    fig, ax = plt.subplots(figsize=(15, 3.9))
    for i, (lab, o, note, names) in enumerate(rows):
        y = (len(rows) - 1 - i) * 1.25 - (0.35 if i >= 2 else 0)
        draw_row(ax, y, "C", o, lab, note, names)
    ax.set_xlim(-38, 300)
    ax.set_ylim(-0.7, len(rows) * 1.25 + 0.2)
    ax.axis("off")
    ax.set_title("Architecture C (209 genes): the incoming weights of hidden neuron j are split between block h_j "
                 "(inputs, bias) and block r_j (memory)", fontsize=10.5)
    fig.tight_layout()
    fig.savefig(f"{OUT}/crossover_operators_C.png", dpi=150)
    plt.close(fig)


# ---------------------------------------------------------------- competing conventions
def net(ax, x0, title, roles, note=None):
    ax.add_patch(FancyBboxPatch((x0 - 0.15, 0.55), 0.7, 2.9, boxstyle="round,pad=0.02,rounding_size=0.1",
                                facecolor="#F1EFE8", edgecolor=GREY))
    ax.text(x0 + 0.2, 2.0, "sensors", ha="center", va="center", rotation=90, fontsize=9, color=DARK)
    hy = [2.75, 1.25]
    for (role, col, src), y in zip(roles, hy):
        for yy in (yy for yy in (0.9, 1.6, 2.4, 3.1)):
            ax.plot([x0 + 0.55, x0 + 1.55], [yy, y], color=GREY, lw=0.7)
        ax.add_patch(Circle((x0 + 1.75, y), 0.22, facecolor=col, edgecolor=DARK, lw=0.8, alpha=0.9))
        ax.text(x0 + 1.75, y + 0.33, role, ha="center", va="bottom", fontsize=8.5, zorder=5,
                bbox=dict(facecolor="white", edgecolor="none", pad=1.0))
        if src:
            ax.text(x0 + 1.75, y - 0.33, src, ha="center", va="top", fontsize=7.5, color=DARK, zorder=5,
                    bbox=dict(facecolor="white", edgecolor="none", pad=1.0))
        for yo in (2.4, 1.6):
            ax.plot([x0 + 1.97, x0 + 2.75], [y, yo], color=C_WHEEL, lw=0.9, alpha=0.7)
    for yo, lab in ((2.4, "yL"), (1.6, "yR")):
        ax.add_patch(Circle((x0 + 2.95, yo), 0.18, facecolor=C_WHEEL_L, edgecolor=DARK, lw=0.8))
        ax.text(x0 + 2.95, yo, lab, ha="center", va="center", fontsize=7.5)
    ax.text(x0 + 1.5, 3.85, title, ha="center", fontsize=10, weight="bold")
    if note:
        ax.text(x0 + 1.5, 0.15, note, ha="center", va="center", fontsize=8.5, color="#A32D2D")


def conventions_figure():
    fig, ax = plt.subplots(figsize=(13, 4.3))
    ax.set_xlim(-0.4, 13)
    ax.set_ylim(-0.2, 4.2)
    ax.axis("off")
    net(ax, 0.0, "Parent 1", [("h1: bucket detector", C_CAM, ""), ("h2: wall detector", C_IR, "")],
        "behaves well")
    net(ax, 4.4, "Parent 2", [("h1: wall detector", C_IR, ""), ("h2: bucket detector", C_CAM, "")],
        "same behaviour, neurons in another order")
    net(ax, 8.8, "Child (block crossover)", [("h1: bucket detector", C_CAM, "block h1 from parent 1"),
                                             ("h2: bucket detector", C_CAM, "block h2 from parent 2")],
        "two bucket detectors, no wall detector")
    ax.text(4.1, 2.0, "×", fontsize=22, ha="center", va="center", color=DARK)
    ax.text(8.45, 2.0, "→", fontsize=22, ha="center", va="center", color=DARK)
    ax.set_title("Competing conventions: two genotypes for the same behaviour, and a child that has lost a role",
                 fontsize=10.5)
    fig.savefig(f"{OUT}/competing_conventions.png", dpi=150, bbox_inches="tight")
    plt.close(fig)


# ---------------------------------------------------------------- experiment plan
def plan_figure():
    fig, ax = plt.subplots(figsize=(13, 4.0))
    ax.set_xlim(0, 13)
    ax.set_ylim(0, 4.0)
    ax.axis("off")
    boxes = [
        (0.1, 1.4, "#888780", "E0  Calibration\nnoise of the fitness, time\nper generation, enough\ngenerations?"),
        (2.75, 1.4, C_CAM, "E1  Selection (arch. B)\ntruncation 20 %\nvs tournament k = 3\n(no crossover)"),
        (5.4, 1.4, C_HID, "E2  Crossover (arch. B)\nnone / uniform gene /\nuniform block /\nblock + wheels together"),
        (8.3, 2.65, "#EF9F27", "E3  Interaction\nbest crossover with the\nother selection scheme"),
        (8.3, 1.4, C_REC, "E4  Architecture C\nr_j follows h_j or not"),
        (8.3, 0.15, C_WHEEL, "E5  (optional) Arch. A\ncontrol without hidden\nneurons"),
    ]
    for x0, y0, col, txt in boxes:
        h = 1.15 if x0 > 8 else 1.5
        yy = y0 if x0 > 8 else 1.2
        ax.add_patch(FancyBboxPatch((x0, yy), 2.4, h, boxstyle="round,pad=0.02,rounding_size=0.12",
                                    facecolor=col, alpha=0.16, edgecolor=col, lw=1.4))
        ax.text(x0 + 1.2, yy + h / 2, txt, ha="center", va="center", fontsize=8.5)
    for xa, xb in ((2.5, 2.75), (5.15, 5.4)):
        ax.annotate("", xy=(xb, 1.95), xytext=(xa, 1.95), arrowprops=dict(arrowstyle="-|>", color=DARK))
    for yb in (3.2, 1.95, 0.7):
        ax.annotate("", xy=(8.3, yb), xytext=(7.8, 1.95), arrowprops=dict(arrowstyle="-|>", color=DARK))
    ax.text(11.0, 1.95, "each condition:\n5 seeds, same budget\n(population × K × generations)\n\ncompared on a fixed\n"
            "validation set", ha="left", va="center", fontsize=8.5, color=DARK)
    ax.set_title("Experiment plan for Task 3: one question per experiment, the winner of one step is used in the next",
                 fontsize=10.5)
    fig.savefig(f"{OUT}/experiment_plan.png", dpi=150, bbox_inches="tight")
    plt.close(fig)


if __name__ == "__main__":
    selection_figure()
    crossover_figure_B()
    crossover_figure_C()
    conventions_figure()
    plan_figure()
    for k in (2, 3, 5):
        p = p_tournament(N_POP, k)
        print(f"k={k}: best {100*p[0]:.2f} %, median {100*p[N_POP//2-1]:.2f} %, worst {100*p[-1]:.4f} %, "
              f"worse half {100*p[N_POP//2:].sum():.1f} %")
