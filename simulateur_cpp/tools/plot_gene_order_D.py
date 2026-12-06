"""Report figure 2: architecture D (Jordan network + 2 memory nodes) and the order of its 184 genes.

Usage:
    python tools/plot_gene_order_D.py --out results/figures_rapport/fig2_gene_order_D.png

Top: the network. Inputs x0..x10, plus the 4 outputs of the previous step fed back (yL, yR, m1, m2 at t-1), into
the 9 hidden neurons; the hidden layer feeds the 4 outputs; only yL and yR drive the wheels. Highlighted: the genes
of block h1 (into h1) and of block yL (into yL). Bottom: the genome, gene by gene order (controller.cpp, decode D):
  9 hidden blocks  h_j = [11 input weights, yL(t-1), yR(t-1), m1(t-1), m2(t-1), bias]   = 9 x 16 = 144 genes
  4 output blocks  yL, yR, m1, m2 = [9 weights from h1..h9, bias]                        = 4 x 10 =  40 genes
Same colour code as the Task 1 figures. Written with an AI assistant (declare it in the report).
"""
import argparse
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Patch, Rectangle

N_IN, H = 11, 9
C_IR, C_LIGHT, C_CAM = "#E24B4A", "#EF9F27", "#378ADD"
C_HID, C_REC, C_WHEEL, C_MEM = "#7F77DD", "#D4537E", "#1D9E75", "#BA7517"
C_HID_L, C_REC_L, C_WHEEL_L, C_MEM_L = "#CECBF6", "#F4C0D1", "#9FE1CB", "#FAE3C0"
GREY, DARK = "#B4B2A9", "#444441"
IR = [15, 45, 90, 150, -150, -90, -45, -15]
IN_NAMES = [f"IR {a:+d}°".replace("-", "−") for a in IR] + ["light FL", "light FR", "camera"]
IN_COLS = [C_IR] * 8 + [C_LIGHT] * 2 + [C_CAM]
FB = ["yL(t−1)", "yR(t−1)", "m1(t−1)", "m2(t−1)"]
OUTS = [("yL", "left wheel", C_WHEEL, C_WHEEL_L), ("yR", "right wheel", C_WHEEL, C_WHEEL_L),
        ("m1", "memory 1", C_MEM, C_MEM_L), ("m2", "memory 2", C_MEM, C_MEM_L)]


def draw_network(ax):
    n0 = N_IN + 4
    y_in = [1 - i / (n0 - 1) for i in range(n0)]
    y_h = [0.95 - 0.9 * j / (H - 1) for j in range(H)]
    y_out = [0.8, 0.6, 0.4, 0.2]
    X0, X1, X2 = 0.0, 1.0, 2.0
    ax.set_xlim(-0.75, 2.9)
    ax.set_ylim(-0.12, 1.12)
    ax.axis("off")
    for j, yh in enumerate(y_h):           # input + feedback -> hidden
        for i, yi in enumerate(y_in):
            hl = j == 0
            col = (C_REC if i >= N_IN else C_HID) if hl else GREY
            ax.plot([X0, X1], [yi, yh], color=col, lw=1.3 if hl else 0.3, alpha=1 if hl else 0.4, zorder=1)
        ax.plot([0.5, X1], [1.08, yh], color=C_HID if j == 0 else GREY, lw=1.1 if j == 0 else 0.3,
                ls=(0, (3, 2)), alpha=1 if j == 0 else 0.4, zorder=1)
    for k, yo in enumerate(y_out):        # hidden -> outputs
        for yh in y_h:
            hl = k == 0
            ax.plot([X1, X2], [yh, yo], color=C_WHEEL if hl else GREY, lw=1.3 if hl else 0.3,
                    alpha=1 if hl else 0.4, zorder=1)
        ax.plot([1.5, X2], [1.08, yo], color=C_WHEEL if k == 0 else GREY, lw=1.1 if k == 0 else 0.3,
                ls=(0, (3, 2)), alpha=1 if k == 0 else 0.4, zorder=1)
    for xb in (0.5, 1.5):
        ax.plot([xb], [1.08], "o", ms=12, mfc="white", mec=DARK, zorder=3)
        ax.text(xb, 1.08, "1", ha="center", va="center", fontsize=7, zorder=4)
    for i, y in enumerate(y_in):
        fb = i >= N_IN
        ec = C_REC if fb else IN_COLS[i]
        ax.plot([X0], [y], "o", ms=10, mfc=C_REC_L if fb else "white", mec=ec, mew=1.5, zorder=3)
        name = FB[i - N_IN] if fb else f"x{i}  {IN_NAMES[i]}"
        ax.text(X0 - 0.05, y, name, ha="right", va="center", fontsize=7.8, color=ec)
    for j, y in enumerate(y_h):
        ax.plot([X1], [y], "o", ms=14, mfc=C_HID_L, mec=C_HID, mew=1.3, zorder=3)
        ax.text(X1, y, f"h{j + 1}", ha="center", va="center", fontsize=6.5, zorder=4)
    for (name, role, col, light), y in zip(OUTS, y_out):
        ax.plot([X2], [y], "o", ms=14, mfc=light, mec=col, mew=1.3, zorder=3)
        ax.text(X2 + 0.06, y, f"{name}  {role}", ha="left", va="center", fontsize=8.5)
    # feedback loop: the 4 outputs go back to the input column at the next step
    ax.annotate("", xy=(X0 - 0.02, y_in[-1] - 0.06), xytext=(X2, y_out[-1] - 0.06),
                arrowprops=dict(arrowstyle="-|>", color=C_REC, lw=1.2, ls=(0, (4, 3)),
                                connectionstyle="arc3,rad=-0.25"))
    ax.text(1.0, -0.1, "the 4 outputs are kept and fed back as inputs at the next step (t−1)", ha="center",
            va="top", fontsize=8.3, color=C_REC)
    ax.text(2.06, 0.08, "only yL and yR drive the wheels;\nm1, m2 are free memory outputs", ha="left", va="center",
            fontsize=8, color=DARK)
    leg = [Line2D([], [], color=C_HID, lw=1.5, label="block h1: weights from the inputs into h1"),
           Line2D([], [], color=C_REC, lw=1.5, label="block h1: weights from the fed-back outputs into h1"),
           Line2D([], [], color=C_WHEEL, lw=1.5, label="block yL: weights from h1..h9 into yL"),
           Line2D([], [], color=DARK, lw=1, ls=(0, (3, 2)), label="bias (input fixed at 1)")]
    ax.legend(handles=leg, loc="upper right", fontsize=8, frameon=False)


def draw_genome(ax):
    x = 0
    for j in range(H):
        ax.add_patch(Rectangle((x, 0), N_IN, 1, facecolor=C_HID_L, edgecolor="none"))
        ax.add_patch(Rectangle((x + N_IN, 0), 4, 1, facecolor=C_REC_L, edgecolor="none"))
        ax.add_patch(Rectangle((x + N_IN + 4, 0), 1, 1, facecolor=C_HID_L, edgecolor=C_HID, hatch="////", lw=0))
        ax.add_patch(Rectangle((x, 0), N_IN + 5, 1, facecolor="none", edgecolor=C_HID, lw=1.2))
        ax.text(x + 8, 0.5, f"h{j + 1}", ha="center", va="center", fontsize=8.5, color="#26215C")
        x += N_IN + 5
    for name, _, col, light in OUTS:
        ax.add_patch(Rectangle((x, 0), H, 1, facecolor=light, edgecolor="none"))
        ax.add_patch(Rectangle((x + H, 0), 1, 1, facecolor=light, edgecolor=col, hatch="////", lw=0))
        ax.add_patch(Rectangle((x, 0), H + 1, 1, facecolor="none", edgecolor=col, lw=1.2))
        ax.text(x + 5, 0.5, name, ha="center", va="center", fontsize=8.5, color="#04342C")
        x += H + 1
    total = x
    for a, b, txt in ((0, H * (N_IN + 5), "genes 0–143: 9 hidden blocks of 16\n[11 inputs, yL, yR, m1, m2 at t−1, bias]"),
                      (H * (N_IN + 5), total, "genes 144–183: 4 output blocks of 10\n[h1 … h9, bias]")):
        ax.plot([a, b], [-0.15, -0.15], color=DARK, lw=1)
        ax.plot([a, a], [-0.08, -0.22], color=DARK, lw=1)
        ax.plot([b, b], [-0.08, -0.22], color=DARK, lw=1)
        ax.text((a + b) / 2, -0.35, txt, ha="center", va="top", fontsize=9)
    ax.set_xlim(-1, total + 1)
    ax.set_ylim(-1.3, 1.6)
    ax.text(0, 1.25, "gene 0", fontsize=8.5, ha="left", color=DARK)
    ax.text(total, 1.25, f"gene {total - 1}  (G = {total})", fontsize=8.5, ha="right", color=DARK)
    ax.text(total / 2, 1.25, "purple = from the sensors, pink = from the fed-back outputs, hatched = bias",
            fontsize=8.5, ha="center", color=DARK)
    ax.axis("off")
    return total


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True)
    args = ap.parse_args()
    fig = plt.figure(figsize=(12, 8.4))
    ax1 = fig.add_axes([0.1, 0.30, 0.88, 0.63])
    ax2 = fig.add_axes([0.03, 0.02, 0.94, 0.24])
    draw_network(ax1)
    total = draw_genome(ax2)
    assert total == 184, total
    fig.suptitle("Architecture D: Jordan network with 2 memory nodes, and the order of its 184 genes", fontsize=12, y=0.985)
    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    fig.savefig(args.out, dpi=150)
    print("written:", args.out)


if __name__ == "__main__":
    main()
