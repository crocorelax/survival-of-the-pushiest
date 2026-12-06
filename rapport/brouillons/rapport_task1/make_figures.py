"""Figures for the report, Task 1: the robot and its sensors, the gene order of architectures A, B, C,
and the content of each type of gene block.

One colour code is used in every figure:
  sensors (robot figure and network inputs): IR = red, light = amber, camera = blue
  genes / weights: purple = into a hidden neuron, pink = recurrent (memory), teal = into a wheel
  bias = same colour as its block, hatched (genome) or dashed (network)
  grey = connections that exist but are not highlighted
Run: python make_figures.py  (writes the PNG files into figures/)
"""
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, Patch, Polygon, Rectangle, Wedge
from matplotlib.lines import Line2D

OUT = "figures"
N_IN, N_OUT, H = 11, 2, 9

# ---------------------------------------------------------------- colour code (shared by all figures)
C_IR, C_LIGHT, C_CAM = "#E24B4A", "#EF9F27", "#378ADD"          # sensors
C_HID, C_REC, C_WHEEL = "#7F77DD", "#D4537E", "#1D9E75"        # genes: into hidden / recurrent / into wheel
C_HID_L, C_REC_L, C_WHEEL_L = "#CECBF6", "#F4C0D1", "#9FE1CB"  # light versions (fills)
GREY, DARK = "#B4B2A9", "#444441"

IR_ANGLES = [15, 45, 90, 150, -150, -90, -45, -15]
IN_NAMES = [f"IR {a:+d}°".replace("-", "−") for a in IR_ANGLES] + ["Light FL", "Light FR", "Camera"]
IN_COLS = [C_IR] * 8 + [C_LIGHT] * 2 + [C_CAM]
OUT_NAMES = ["Left wheel (yL)", "Right wheel (yR)"]


def legend_weights(ax, arch, loc):
    items = [Line2D([], [], color=C_HID, lw=2, label="weight into a hidden neuron")] if arch != "A" else []
    if arch == "C":
        items.append(Line2D([], [], color=C_REC, lw=2, label="recurrent weight (memory)"))
    items += [Line2D([], [], color=C_WHEEL, lw=2, label="weight into a wheel"),
              Line2D([], [], color=DARK, lw=1.2, ls=(0, (3, 2)), label="bias (from constant input 1)"),
              Line2D([], [], color=GREY, lw=1, label="other connections (not highlighted)"),
              Line2D([], [], marker="o", ls="", mfc="white", mec=C_IR, mew=1.6, ms=8, label="IR input"),
              Line2D([], [], marker="o", ls="", mfc="white", mec=C_LIGHT, mew=1.6, ms=8, label="light input"),
              Line2D([], [], marker="o", ls="", mfc="white", mec=C_CAM, mew=1.6, ms=8, label="camera input")]
    ax.legend(handles=items, loc=loc, fontsize=7.8, frameon=False)


# ---------------------------------------------------------------- robot
def robot_figure():
    """Top view of the robot (heading = up), true scale, with every sensor and its input index."""
    rr, wb, rb = 0.08, 0.14, 0.05
    fig, ax = plt.subplots(figsize=(8.6, 8.4))
    ax.set_aspect("equal")
    ax.axis("off")
    ax.set_xlim(-0.46, 0.46)
    ax.set_ylim(-0.33, 0.66)
    up = 90.0                                          # heading drawn upwards: sensor angle a -> screen angle 90 + a

    def p(r, a_deg):
        a = np.radians(up + a_deg)
        return np.array([r * np.cos(a), r * np.sin(a)])

    # camera cone (35 deg, 0.5 m from the front of the body)
    cam = p(rr, 0)
    ax.add_patch(Wedge(cam, 0.5, up - 17.5, up + 17.5, facecolor=C_CAM, alpha=0.10, edgecolor=C_CAM, lw=0.8))
    # light sensors: they react to the lamp over a half-plane (cos > 0); the radius is only for display
    for a in (40, -40):
        q = p(rr, a)
        ax.add_patch(Wedge(q, 0.13, up + a - 90, up + a + 90, facecolor=C_LIGHT, alpha=0.10, edgecolor="none"))
        ax.annotate("", xy=q + p(0.06, a), xytext=q, arrowprops=dict(arrowstyle="-|>", color=C_LIGHT, lw=1.4))
    # IR rays (0.2 m from the body surface)
    for i, a in enumerate(IR_ANGLES):
        q, e = p(rr, a), p(rr + 0.2, a)
        ax.plot([q[0], e[0]], [q[1], e[1]], color=C_IR, lw=1, ls=(0, (4, 3)), alpha=0.8)
    # wheels
    for side in (-1, 1):
        ax.add_patch(Rectangle((side * wb / 2 - 0.008, -0.03), 0.016, 0.06, facecolor=DARK, zorder=3))
    # body
    ax.add_patch(Circle((0, 0), rr, facecolor="#E6F1FB", edgecolor="#185FA5", lw=1.5, zorder=2))
    ax.annotate("", xy=(0, 0.055), xytext=(0, -0.02), arrowprops=dict(arrowstyle="-|>", color="#185FA5", lw=1.6), zorder=4)
    ax.text(0, -0.035, "forward", ha="center", va="top", fontsize=7.5, color="#185FA5", zorder=4)
    # pushing plate (arc R = 0.08, +-70 deg, 5 mm in front of the body) and a bucket for scale
    R, phi = 0.08, np.radians(np.linspace(-70, 70, 40))
    cy = rr + 0.005 + R
    ax.plot(R * np.sin(phi), cy - R * np.cos(phi), color=DARK, lw=3, solid_capstyle="round", zorder=3)
    ax.add_patch(Circle((0, rr + 0.005 + 0.004 + rb + 0.003), rb, facecolor="none", edgecolor="#BA7517", lw=1, ls=(0, (3, 2))))
    # sensor markers + input indices
    for i, a in enumerate(IR_ANGLES):
        ax.plot(*p(rr, a), "o", ms=6, color=C_IR, zorder=5)
        t = p(rr + 0.235, a)
        ax.text(t[0], t[1], f"x{i}\nIR {a:+d}°".replace("-", "−"), ha="center", va="center", fontsize=8, color=C_IR)
    for k, (a, name) in enumerate(((40, "x8  light\nfront-left (+40°)"), (-40, "x9  light\nfront-right (−40°)"))):
        q = p(rr, a)
        ax.plot(*q, "o", ms=8, color=C_LIGHT, mec="#854F0B", zorder=5)
        t = p(rr + 0.16, a + (22 if a > 0 else -22))
        ax.text(t[0], t[1], name, ha="center", va="center", fontsize=8, color="#854F0B")
    ax.plot(*cam, "s", ms=7, color=C_CAM, mec="#0C447C", zorder=6)
    ax.text(0.13, 0.52, "x10  camera\n35° field of view\nrange 0.5 m\n(sees buckets only;\nwalls hide them)",
            ha="left", va="center", fontsize=8, color="#0C447C")
    # dimensions
    ax.annotate("", xy=(-wb / 2, -0.12), xytext=(wb / 2, -0.12), arrowprops=dict(arrowstyle="<->", color=DARK, lw=0.8))
    ax.text(0, -0.135, "wheel base 0.14 m", ha="center", va="top", fontsize=8, color=DARK)
    ax.annotate("", xy=(0, 0), xytext=(p(rr, 120)), arrowprops=dict(arrowstyle="<->", color=DARK, lw=0.8))
    ax.text(-0.085, -0.06, "r = 0.08 m", ha="right", va="center", fontsize=8, color=DARK)
    ax.annotate("pushing plate\n(curved, hollow forward)", xy=(0.06, 0.135), xytext=(0.17, 0.36), fontsize=8, color=DARK,
                arrowprops=dict(arrowstyle="-", color=DARK, lw=0.6))
    ax.annotate("bucket (r = 0.05 m)\nfor scale", xy=(-0.05, 0.15), xytext=(-0.33, 0.25), fontsize=8, color="#854F0B",
                arrowprops=dict(arrowstyle="-", color="#854F0B", lw=0.6))
    leg = [Line2D([], [], color=C_IR, lw=1, ls=(0, (4, 3)), marker="o", ms=5, label="IR sensor, ray = 0.2 m range"),
           Patch(facecolor=C_LIGHT, alpha=0.35, label="light sensor, half-plane it reacts to"),
           Patch(facecolor=C_CAM, alpha=0.25, edgecolor=C_CAM, label="camera field of view")]
    ax.legend(handles=leg, loc="upper left", fontsize=8, frameon=False)
    fig.suptitle("The robot seen from above (true scale), with the input index of every sensor", fontsize=11, y=0.97)
    fig.savefig(f"{OUT}/robot_sensors.png", dpi=150, bbox_inches="tight")
    plt.close(fig)


# ---------------------------------------------------------------- genome
def blocks(arch):
    """Genome layout: (label, n_genes, colour, light colour, kind, has_bias) in gene order."""
    out = []
    if arch == "A":
        for k in range(N_OUT):
            out.append((f"{OUT_NAMES[k]}: 11 weights + bias", N_IN + 1, C_WHEEL, C_WHEEL_L, "out", True))
        return out
    for j in range(H):
        out.append((f"h{j + 1}", N_IN + 1, C_HID, C_HID_L, "in", True))
    if arch == "C":
        for j in range(H):
            out.append((f"r{j + 1}", H, C_REC, C_REC_L, "rec", False))
    for k in range(N_OUT):
        out.append((f"y{'LR'[k]}", H + 1, C_WHEEL, C_WHEEL_L, "out", True))
    return out


def draw_genome(ax, arch):
    bl = blocks(arch)
    total = sum(b[1] for b in bl)
    x, groups = 0, {}
    for label, n, col, light, kind, bias in bl:
        w = n - 1 if bias else n
        ax.add_patch(Rectangle((x, 0), w, 1, facecolor=light, edgecolor="none"))
        if bias:   # last gene of the block = bias, hatched
            ax.add_patch(Rectangle((x + w, 0), 1, 1, facecolor=light, edgecolor=col, hatch="////", lw=0))
        ax.add_patch(Rectangle((x, 0), n, 1, facecolor="none", edgecolor=col, lw=1.2))
        ax.text(x + w / 2, 0.5, label, ha="center", va="center", fontsize=8.5, color="#26215C" if kind == "in" else
                ("#4B1528" if kind == "rec" else "#04342C"))
        g = groups.setdefault(kind, [x, x + n])
        g[1] = x + n
        x += n
    names = {"in": "into hidden neurons (h1 … h9)", "rec": "recurrent (r1 … r9)", "out": "into wheels (yL, yR)"}
    for kind, (a, b) in groups.items():
        ax.plot([a, b], [-0.15, -0.15], color=DARK, lw=1)
        ax.plot([a, a], [-0.08, -0.22], color=DARK, lw=1)
        ax.plot([b, b], [-0.08, -0.22], color=DARK, lw=1)
        ax.text((a + b) / 2, -0.4, f"genes {int(a)}–{int(b) - 1}\n{names[kind]}", ha="center", va="top", fontsize=9)
    ax.set_xlim(-1, total + 1)
    ax.set_ylim(-1.3, 1.6)
    ax.text(0, 1.25, "gene 0", fontsize=8.5, ha="left", color=DARK)
    ax.text(total, 1.25, f"gene {total - 1}  (G = {total})", fontsize=8.5, ha="right", color=DARK)
    ax.text(total / 2, 1.25, "hatched cell = bias of the block", fontsize=8.5, ha="center", color=DARK)
    ax.axis("off")


# ---------------------------------------------------------------- network
def draw_network(ax, arch):
    n_ctx = H if arch == "C" else 0                     # context units = copy of h(t-1), drawn as extra inputs
    n_col0 = N_IN + n_ctx
    ys_in = [1 - i / (n_col0 - 1) for i in range(n_col0)]
    ax.set_xlim(-0.6, 3.2 if arch != "A" else 2.2)
    ax.set_ylim(-0.1 if arch == "C" else -0.05, 1.12)
    ax.axis("off")
    if arch == "A":
        layers = [(0, ys_in), (1, [0.68, 0.32])]
    else:
        layers = [(0, ys_in), (1, [0.95 - 0.9 * j / (H - 1) for j in range(H)]), (2, [0.68, 0.32])]
    for li in range(len(layers) - 1):
        (x0, y0s), (x1, y1s) = layers[li], layers[li + 1]
        into_wheel = li == len(layers) - 2
        main = C_WHEEL if into_wheel else C_HID
        for j, y1 in enumerate(y1s):
            hl = j == 0                                  # highlight everything going INTO the first neuron
            for i, y0 in enumerate(y0s):
                rec = li == 0 and i >= N_IN
                col = (C_REC if rec else main) if hl else GREY
                ax.plot([x0, x1], [y0, y1], color=col, lw=1.4 if hl else 0.35, alpha=1 if hl else 0.45, zorder=1)
            ax.plot([x0 + 0.5, x1], [1.08, y1], color=main if hl else GREY, lw=1.2 if hl else 0.35, ls=(0, (3, 2)),
                    alpha=1 if hl else 0.45, zorder=1)
        ax.plot([x0 + 0.5], [1.08], "o", ms=12, mfc="white", mec=DARK, zorder=3)
        ax.text(x0 + 0.5, 1.08, "1", ha="center", va="center", fontsize=7, zorder=4)
    for li, (x, ys) in enumerate(layers):
        for i, y in enumerate(ys):
            if li == 0:
                rec = i >= N_IN
                ec = C_REC if rec else IN_COLS[i]
                ax.plot([x], [y], "o", ms=11, mfc=C_REC_L if rec else "white", mec=ec, mew=1.6, zorder=3)
                name = f"h{i - N_IN + 1}(t−1)" if rec else f"x{i}  {IN_NAMES[i]}"
                ax.text(x - 0.05, y, name, ha="right", va="center", fontsize=7.8, color=ec)
            elif li == len(layers) - 1:
                ax.plot([x], [y], "o", ms=13, mfc=C_WHEEL_L, mec=C_WHEEL, mew=1.3, zorder=3)
                ax.text(x + 0.05, y, OUT_NAMES[i], ha="left", va="center", fontsize=8.5)
            else:
                ax.plot([x], [y], "o", ms=14, mfc=C_HID_L, mec=C_HID, mew=1.3, zorder=3)
                ax.text(x, y, f"h{i + 1}", ha="center", va="center", fontsize=6.5, zorder=4)
    if arch == "C":
        ax.text(-0.05, ys_in[-1] - 0.035, "context units = copy of the hidden layer\nat the previous step (the memory)",
                ha="right", va="top", fontsize=7.8, color=C_REC)
    note = {"A": "highlighted: the genes of block yL (genes 0–11)",
            "B": "highlighted: the genes going INTO h1 (block h1) and INTO yL (block yL)",
            "C": "highlighted: the genes going INTO h1 (blocks h1 and r1) and INTO yL (block yL)"}[arch]
    ax.text(0.5 if arch == "A" else 1.0, -0.05 if arch != "C" else -0.09, note, ha="center", va="top", fontsize=8.5, color=DARK)
    legend_weights(ax, arch, "center right")


def figure(arch, title):
    tall = arch == "C"
    fig = plt.figure(figsize=(12, 9.6 if tall else 7.6))
    ax1 = fig.add_axes([0.1, 0.30 if tall else 0.36, 0.88, 0.64 if tall else 0.57])
    ax2 = fig.add_axes([0.05, 0.02, 0.9, 0.22 if tall else 0.27])
    draw_network(ax1, arch)
    draw_genome(ax2, arch)
    fig.suptitle(title, fontsize=12, y=0.985)
    fig.savefig(f"{OUT}/gene_order_{arch}.png", dpi=150)
    plt.close(fig)


BLOCK_TYPES = {
    # name: (title, cell texts, block colour, light colour, sensor colour per cell)
    "wheel_from_inputs": ("Block y_k (architecture A): weights INTO wheel k, directly from the 11 inputs (12 genes)",
                          [f"w(x{i}→y_k)\n{IN_NAMES[i]}" for i in range(N_IN)] + ["bias\nb_k"],
                          C_WHEEL, C_WHEEL_L, IN_COLS + [None]),
    "hidden": ("Block h_j (architectures B and C): weights INTO hidden neuron j (12 genes)",
               [f"w(x{i}→h_j)\n{IN_NAMES[i]}" for i in range(N_IN)] + ["bias\nb_j"],
               C_HID, C_HID_L, IN_COLS + [None]),
    "recurrent": ("Block r_j (architecture C): recurrent weights INTO hidden neuron j (9 genes)",
                  [f"w(h{k + 1}(t−1)→h_j)" for k in range(H)], C_REC, C_REC_L, [C_REC] * H),
    "wheel_from_hidden": ("Block y_k (architectures B and C): weights INTO wheel k, from the 9 hidden neurons (10 genes)",
                          [f"w(h{k + 1}→y_k)" for k in range(H)] + ["bias\nb_k"], C_WHEEL, C_WHEEL_L,
                          [C_HID] * H + [None]),
}


def block_figure(kind):
    """One block type, gene by gene. Hatched = bias; coloured strip = what feeds that weight."""
    title, cells, col, light, src = BLOCK_TYPES[kind]
    fig, ax = plt.subplots(figsize=(11, 1.9))
    for i, txt in enumerate(cells):
        bias = txt.startswith("bias")
        ax.add_patch(Rectangle((i, 0), 1, 1, facecolor=light, edgecolor=col if bias else "white",
                               hatch="////" if bias else None, lw=0))
        ax.add_patch(Rectangle((i, 0), 1, 1, facecolor="none", edgecolor="white", lw=1.5))
        if src[i]:
            ax.add_patch(Rectangle((i + 0.04, 0.04), 0.92, 0.1, facecolor=src[i], edgecolor="none"))
        ax.text(i + 0.5, 0.56, txt, ha="center", va="center", fontsize=6.6, color="#1c1c1c",
                bbox=dict(facecolor="white", edgecolor="none", alpha=0.7, pad=0.6) if bias else None)
        ax.text(i + 0.5, -0.12, f"{i}", ha="center", va="top", fontsize=7, color=DARK)
    ax.add_patch(Rectangle((0, 0), len(cells), 1, facecolor="none", edgecolor=col, lw=1.2))
    ax.set_xlim(0, 12)
    ax.set_ylim(-0.75, 1.4)
    ax.text(0, 1.2, title, fontsize=9.5, va="center", color=col)
    strip = {"wheel_from_inputs": "strip = sensor feeding the weight (red IR, amber light, blue camera)",
             "hidden": "strip = sensor feeding the weight (red IR, amber light, blue camera)",
             "recurrent": "strip = fed by the hidden layer at the previous step (pink, context units); no bias here",
             "wheel_from_hidden": "strip = fed by a hidden neuron (purple)"}[kind]
    ax.text(0, -0.42, ("number = position in the block   ·   " + ("" if kind == "recurrent" else "hatched = bias   ·   ") + strip), ha="left", va="top",
            fontsize=7.5, color=DARK)
    ax.axis("off")
    fig.savefig(f"{OUT}/block_{kind}.png", dpi=150, bbox_inches="tight")
    plt.close(fig)


if __name__ == "__main__":
    robot_figure()
    figure("A", "Architecture A (no hidden layer): gene order, G = 2·(11+1) = 24")
    figure("B", "Architecture B (one hidden layer, H = 9): gene order, G = 9·(11+1) + 2·(9+1) = 128")
    figure("C", "Architecture C (one recurrent hidden layer, H = 9): gene order, G = 9·(11+1) + 9² + 2·(9+1) = 209")
    for kind in BLOCK_TYPES:
        block_figure(kind)
