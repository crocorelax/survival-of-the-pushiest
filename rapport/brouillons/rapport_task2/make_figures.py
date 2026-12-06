"""Figures for the report, Task 2 (fitness): the staged fitness schedule.

Same colour code as Task 1 where it applies (teal = the real objective).
Run: python make_figures.py  (writes PNG files into figures/)
"""
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

OUT = "figures"
os.makedirs(OUT, exist_ok=True)
DARK, GREY = "#444441", "#B4B2A9"

STAGES = ["S1\nexplore and\nfind buckets", "S2\ntouch buckets", "S3\npush buckets\ntowards a gap",
          "S4\npush buckets\nout", "S5\nreal objective\nonly"]
# weight of each scaffolding term in each stage (the objective "buckets out" keeps w_out = 3 in every stage)
TERMS = {
    "explore (area covered)": ([1.0, 0.0, 0.0, 0.0, 0.0], "#7F77DD"),
    "find (distinct buckets seen)": ([1.0, 0.3, 0.0, 0.0, 0.0], "#378ADD"),
    "touch (distinct buckets touched)": ([0.0, 1.0, 0.3, 0.0, 0.0], "#D4537E"),
    "progress (buckets closer to a gap)": ([0.0, 0.0, 1.0, 0.3, 0.0], "#EF9F27"),
}
W_OUT = 3.0


def schedule_figure():
    fig, ax = plt.subplots(figsize=(11, 4.6))
    x = range(len(STAGES))
    n = len(TERMS)
    width = 0.8 / (n + 1)
    for k, (name, (w, col)) in enumerate(TERMS.items()):
        ax.bar([i + (k - n / 2) * width for i in x], w, width, color=col, label=name)
    ax.bar([i + (n / 2) * width for i in x], [W_OUT] * len(STAGES), width, color="#1D9E75",
           label="buckets out (the objective, always present)")
    ax.set_xticks(list(x))
    ax.set_xticklabels(STAGES, fontsize=9)
    ax.set_ylabel("weight in the fitness")
    ax.set_ylim(0, 4.3)
    ax.axhline(0, color=DARK, lw=0.8)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    ax.legend(fontsize=8.5, frameon=False, loc="upper center", ncol=3)
    ax.set_title("Weights of the fitness terms in each stage (the previous stage is kept at 0.3, then removed)",
                 fontsize=10.5)
    fig.text(0.5, 0.005, "In every stage: robot leaving the arena = worst score (-1); small penalty for time spent "
             "against a wall.", ha="center", fontsize=8.5, color=DARK)
    fig.tight_layout(rect=(0, 0.04, 1, 1))
    fig.savefig(f"{OUT}/fitness_weights.png", dpi=150)
    plt.close(fig)


def flow_figure():
    fig, ax = plt.subplots(figsize=(12, 3.6))
    ax.set_xlim(0, 12)
    ax.set_ylim(0, 3.6)
    ax.axis("off")
    cols = ["#7F77DD", "#D4537E", "#EF9F27", "#1D9E75", "#0F6E56"]
    xs = [0.2, 2.6, 5.0, 7.4, 9.8]
    for i, (x0, label, col) in enumerate(zip(xs, STAGES, cols)):
        ax.add_patch(FancyBboxPatch((x0, 1.55), 1.95, 1.5, boxstyle="round,pad=0.02,rounding_size=0.12",
                                    facecolor=col, alpha=0.18, edgecolor=col, lw=1.4))
        ax.text(x0 + 0.975, 2.3, label, ha="center", va="center", fontsize=9, color="#1c1c1c")
        if i < len(xs) - 1:
            ax.annotate("", xy=(xs[i + 1] - 0.05, 2.3), xytext=(x0 + 2.0, 2.3),
                        arrowprops=dict(arrowstyle="-|>", color=DARK, lw=1.2))
    ax.add_patch(FancyBboxPatch((0.2, 0.25), 11.55, 0.9, boxstyle="round,pad=0.02,rounding_size=0.12",
                                facecolor="#F1EFE8", edgecolor=GREY, lw=1))
    ax.text(5.975, 0.7, "Constraints active in every stage: the robot must stay inside the arena (leaving = worst "
            "score)  ·  small penalty for time spent against a wall", ha="center", va="center", fontsize=9,
            color=DARK)
    ax.text(5.975, 3.35, "Each arrow = criterion to move on: the best individual reaches at least 80 % on the term of the current stage,\n"
            "over its K episodes, for 3 generations in a row (or a maximum number of generations is reached)",
            ha="center", va="center", fontsize=8.5, color=DARK)
    fig.savefig(f"{OUT}/fitness_stages.png", dpi=150, bbox_inches="tight")
    plt.close(fig)


def schedule_figure_v2():
    """Fitness version 2 (section 3.10): three stages, the search is rewarded until the end."""
    stages = ["S1\ndiscover\n(explore, find)", "S2\ncollect\n(push out, keep searching)", "S3\nobjective"]
    terms = {
        "explore (area covered)": ([1.5, 0.5, 0.0], "#7F77DD"),
        "find (distinct buckets seen)": ([1.0, 1.0, 0.3], "#378ADD"),
    }
    fig, ax = plt.subplots(figsize=(8.5, 4.4))
    x = range(len(stages))
    n = len(terms)
    width = 0.8 / (n + 1)
    for k, (name, (w, col)) in enumerate(terms.items()):
        ax.bar([i + (k - n / 2) * width for i in x], w, width, color=col, label=name)
    ax.bar([i + (n / 2) * width for i in x], [W_OUT] * len(stages), width, color="#1D9E75",
           label="buckets out (the objective, always present)")
    ax.set_xticks(list(x))
    ax.set_xticklabels(stages, fontsize=9)
    ax.set_ylabel("weight in the fitness")
    ax.set_ylim(0, 4.3)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    ax.legend(fontsize=8.5, frameon=False, loc="upper center", ncol=2)
    ax.set_title("Fitness version 2: weights in each stage (leave S1 at 50 % found, S2 at 50 % out)", fontsize=10.5)
    fig.text(0.5, 0.005, "In every stage: robot leaving the arena = worst score (-1); small penalty for time spent "
             "against a wall.", ha="center", fontsize=8.5, color=DARK)
    fig.tight_layout(rect=(0, 0.04, 1, 1))
    fig.savefig(f"{OUT}/fitness_weights_v2.png", dpi=150)
    plt.close(fig)


if __name__ == "__main__":
    schedule_figure()
    flow_figure()
    schedule_figure_v2()
