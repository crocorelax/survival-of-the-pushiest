"""Draws the neural network of an evolved robot (best_genome.txt): architectures B, C, D and NEAT.

Usage:
    python tools/plot_network.py results/serie_M/M_D_cam_t180/seed_8/best_genome.txt --config experiments/serie_M/M_D_cam_t180.json --out network.png

Left: the network as a graph (inputs on the left, hidden layer, wheel commands on the right). Blue = positive
weight, red = negative, line width = |weight|; only the strongest connections are drawn (--keep, default the 45 %
strongest) so that the structure stays readable. Dashed arrows: values fed back from the previous step (memory:
the hidden layer of C, the wheel commands and memory nodes of D, recurrent connections of NEAT).
Right (B, C, D): every weight as a heat map, and the influence of each input on the wheels
(sum over the hidden neurons of |input -> neuron| x |neuron -> wheels|).

The gene order is the one of controller.cpp (decode): neuron by neuron, each block = its incoming weights, then its
bias. An evolved plate ("plate L B" in the header) adds 2 genes at the end, they are ignored here.

Written with an AI assistant (declare it in the report).
"""
import argparse
import json
import math

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyArrowPatch

BLUE, RED, DARK, GREY = "#378ADD", "#E24B4A", "#444441", "#B4B2A9"


def read_genome(path):
    lines = open(path).read().split("\n")
    head = lines[0].split()
    info = {"arch": "B", "hidden": 9, "inputs": 11, "plate": None}
    for i, w in enumerate(head):
        if w == "arch": info["arch"] = head[i + 1]
        elif w == "hidden": info["hidden"] = int(head[i + 1])
        elif w == "inputs": info["inputs"] = int(head[i + 1])
        elif w == "plate": info["plate"] = (float(head[i + 1]), float(head[i + 2]))
    genes = [float(x) for x in lines[1:] if x.strip()]
    if info["plate"]:
        genes = genes[:-2]
    return info, genes


def input_names(config, n_in):
    """Names of the sensor inputs, in the order of sim::Observation::vector(): IR..., light L, light R, camera."""
    names = []
    try:
        sim = json.load(open(config))["simulator"]
        names = [f"IR {a:+.0f}°" for a in sim.get("ir_angles_deg", [])]
        names += ["light L", "light R"]
        if sim.get("camera_input", True):
            names += ["camera"]
    except (OSError, KeyError, ValueError):
        pass
    if len(names) != n_in:
        names = [f"x{i}" for i in range(n_in)]
    return names


def decode(arch, genes, n_in, H):
    """Weights of B, C or D as matrices (lists of rows). Same order as controller.cpp."""
    pos = 0
    def take(n):
        nonlocal pos
        out = genes[pos:pos + n]
        pos += n
        return out
    n_fb = {"B": 0, "C": 0, "D": 4}[arch]
    W_in, b_h = [], []
    for _ in range(H):
        W_in.append(take(n_in + n_fb))
        b_h.append(take(1)[0])
    W_rec = [take(H) for _ in range(H)] if arch == "C" else None
    n_y = 4 if arch == "D" else 2
    W_out, b_out = [], []
    for _ in range(n_y):
        W_out.append(take(H))
        b_out.append(take(1)[0])
    if pos != len(genes):
        raise SystemExit(f"{len(genes)} genes, expected {pos} for architecture {arch} (H = {H}, {n_in} inputs)")
    return W_in, b_h, W_rec, W_out, b_out


def draw_edge(ax, p, q, w, wmax, dashed=False, curve=0.0):
    colour = BLUE if w > 0 else RED
    ax.add_patch(FancyArrowPatch(p, q, arrowstyle="-", lw=0.4 + 3.2 * abs(w) / wmax, color=colour,
                                 alpha=0.25 + 0.6 * abs(w) / wmax, linestyle="--" if dashed else "-",
                                 connectionstyle=f"arc3,rad={curve}", zorder=1))


def draw_node(ax, xy, label, side, colour="#F1EFE8", edge=DARK):
    ax.add_patch(plt.Circle(xy, 0.018, facecolor=colour, edgecolor=edge, lw=1, zorder=3))
    if label:
        ha = {"left": "right", "right": "left", "top": "center"}[side]
        dx = {"left": -0.03, "right": 0.03, "top": 0}[side]
        dy = 0.035 if side == "top" else 0
        ax.text(xy[0] + dx, xy[1] + dy, label, ha=ha, va="center", fontsize=8, color=DARK, zorder=4)


def column(n, x, top=0.95, bottom=0.05):
    if n == 1:
        return [(x, 0.5)]
    return [(x, top - i * (top - bottom) / (n - 1)) for i in range(n)]


def graph_fixed(ax, arch, W_in, W_rec, W_out, names, keep):
    n_in, H, n_y = len(names), len(W_in), len(W_out)
    fb_names = ["yL(t-1)", "yR(t-1)", "m1(t-1)", "m2(t-1)"] if arch == "D" else []
    left = column(n_in + len(fb_names), 0.12)
    hid = column(H, 0.5, 0.85, 0.15)
    out_names = ["yL (left wheel)", "yR (right wheel)", "m1 (memory)", "m2 (memory)"][:n_y]
    right = column(n_y, 0.85, 0.75, 0.25)
    edges = [(abs(w), "in", i, j, w) for j, row in enumerate(W_in) for i, w in enumerate(row)]
    edges += [(abs(w), "out", j, o, w) for o, row in enumerate(W_out) for j, w in enumerate(row)]
    if W_rec:
        edges += [(abs(w), "rec", k, j, w) for j, row in enumerate(W_rec) for k, w in enumerate(row)]
    edges.sort(reverse=True)
    wmax = edges[0][0] if edges else 1
    for a, kind, s, t, w in edges[:max(1, int(keep * len(edges)))]:
        if kind == "in":
            draw_edge(ax, left[s], hid[t], w, wmax, dashed=s >= n_in)
        elif kind == "out":
            draw_edge(ax, hid[s], right[t], w, wmax)
        else:
            draw_edge(ax, hid[s], hid[t], w, wmax, dashed=True, curve=0.6)
    for i, xy in enumerate(left):
        fb = i >= n_in
        draw_node(ax, xy, (names + fb_names)[i], "left", "#FAEEDA" if fb else "#F1EFE8")
    for j, xy in enumerate(hid):
        draw_node(ax, xy, f"h{j + 1}", "top", "#E6F1FB")
    for o, xy in enumerate(right):
        draw_node(ax, xy, out_names[o], "right", "#E1F5EE" if o < 2 else "#FAEEDA")
    if arch == "D":   # the outputs are read back at the next step
        ax.annotate("", xy=(0.12, 0.02), xytext=(0.85, 0.2), arrowprops=dict(arrowstyle="->", ls="--", color=GREY,
                    connectionstyle="arc3,rad=-0.25"))
        ax.text(0.5, 0.0, "yL, yR, m1, m2 fed back at the next step (dashed inputs)", ha="center", fontsize=8, color=GREY)


def graph_neat(ax, genes, n_in, names, keep):
    n_hidden, n_conn = int(genes[1]), int(genes[2])
    conns = [genes[3 + 5 * k: 8 + 5 * k] for k in range(n_conn)]
    conns = [(int(c[0]), int(c[1]), c[2], c[3] != 0, c[4]) for c in conns]
    conns.sort(key=lambda c: c[4])
    # recurrent = closes a loop of feed-forward connections (same rule as controller.cpp decode_neat)
    nxt = {}
    def reaches(a, b):
        stack, seen = [a], set()
        while stack:
            v = stack.pop()
            if v == b: return True
            if v in seen: continue
            seen.add(v)
            stack += nxt.get(v, [])
        return False
    kinds = []
    for i, o, w, en, _ in conns:
        if not en:
            continue
        rec = i == o or reaches(o, i)
        if not rec:
            nxt.setdefault(i, []).append(o)
        kinds.append((i, o, w, rec))
    # depth of the hidden nodes (longest feed-forward path from the inputs) to place them in columns
    depth = {v: 0 for v in range(n_in + 1)}
    for _ in range(n_hidden + 3):
        for i, o, w, rec in kinds:
            if not rec and i in depth:
                depth[o] = max(depth.get(o, 0), depth[i] + 1)
    hidden = list(range(n_in + 3, n_in + 3 + n_hidden))
    max_d = max([depth.get(h, 1) for h in hidden] + [1])
    pos = {}
    for i, xy in enumerate(column(n_in + 1, 0.12)):
        pos[i] = xy
    by_depth = {}
    for h in hidden:
        by_depth.setdefault(depth.get(h, 1), []).append(h)
    for d, hs in by_depth.items():
        x = 0.25 + 0.5 * (d - 0.5) / max_d
        for h, xy in zip(hs, column(len(hs), x, 0.88, 0.12)):
            pos[h] = xy
    pos[n_in + 1], pos[n_in + 2] = (0.88, 0.62), (0.88, 0.38)
    kinds.sort(key=lambda k: -abs(k[2]))
    wmax = abs(kinds[0][2]) if kinds else 1
    for i, o, w, rec in kinds[:max(1, int(keep * len(kinds)))]:
        if i in pos and o in pos:
            draw_edge(ax, pos[i], pos[o], w, wmax, dashed=rec, curve=0.5 if rec else 0.0)
    for i in range(n_in + 1):
        draw_node(ax, pos[i], (names + ["bias"])[i], "left")
    for h in hidden:
        if h in pos:
            draw_node(ax, pos[h], "", "top", "#E6F1FB")
    draw_node(ax, pos[n_in + 1], "yL (left wheel)", "right", "#E1F5EE")
    draw_node(ax, pos[n_in + 2], "yR (right wheel)", "right", "#E1F5EE")
    return n_hidden, sum(1 for c in conns if c[3]), sum(1 for k in kinds if k[3])


def heat(ax, M, xlabels, ylabels, title):
    vmax = max(abs(w) for row in M for w in row) or 1
    im = ax.imshow(M, cmap="RdBu", vmin=-vmax, vmax=vmax, aspect="auto")
    ax.set_xticks(range(len(xlabels)))
    ax.set_xticklabels(xlabels, rotation=60, ha="right", fontsize=7)
    ax.set_yticks(range(len(ylabels)))
    ax.set_yticklabels(ylabels, fontsize=7)
    ax.set_title(title, fontsize=9.5)
    return im


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("genome")
    ap.add_argument("--config", default="", help="the experiment file of the run (for the names of the inputs)")
    ap.add_argument("--out", required=True)
    ap.add_argument("--keep", type=float, default=0.45, help="fraction of the strongest connections drawn")
    ap.add_argument("--title", default="")
    args = ap.parse_args()
    info, genes = read_genome(args.genome)
    arch, H, n_in = info["arch"], info["hidden"], info["inputs"]
    names = input_names(args.config, n_in)
    title = args.title or args.genome

    if arch == "NEAT":
        fig, ax = plt.subplots(figsize=(10, 7))
        ax.set_xlim(-0.12, 1.12); ax.set_ylim(-0.05, 1.02); ax.axis("off")
        nh, nc, nr = graph_neat(ax, genes, n_in, names, args.keep)
        fig.suptitle(f"{title}\nNEAT: {nh} hidden nodes, {nc} enabled connections ({nr} recurrent, dashed); "
                     f"blue +, red -, width = |w|; {int(100 * args.keep)} % strongest drawn", fontsize=9.5, color=DARK)
    else:
        W_in, b_h, W_rec, W_out, b_out = decode(arch, genes, n_in, H)
        fig = plt.figure(figsize=(16, 7.5))
        ax = fig.add_axes([0.0, 0.03, 0.47, 0.88])
        ax.set_xlim(-0.12, 1.15); ax.set_ylim(-0.04, 1.0); ax.axis("off")
        graph_fixed(ax, arch, W_in, W_rec, W_out, names, args.keep)
        fb = ["yL(t-1)", "yR(t-1)", "m1(t-1)", "m2(t-1)"] if arch == "D" else []
        hl = [f"h{j + 1}" for j in range(H)]
        a1 = fig.add_axes([0.53, 0.42, 0.27, 0.48])
        heat(a1, [row + [b] for row, b in zip(W_in, b_h)], names + fb + ["bias"], hl, "inputs -> hidden neurons")
        outs = ["yL", "yR", "m1", "m2"][:len(W_out)]
        a2 = fig.add_axes([0.85, 0.42, 0.13, 0.48])
        im = heat(a2, [[W_out[o][j] for o in range(len(W_out))] for j in range(H)] + [list(b_out)],
                  outs, hl + ["bias"], "hidden -> outputs")
        fig.colorbar(im, ax=[a1, a2], fraction=0.02, pad=0.01).set_label("weight", fontsize=8)
        # influence of each sensor on the wheels
        infl = []
        for i in range(n_in + len(fb)):
            infl.append(sum(abs(W_in[j][i]) * (abs(W_out[0][j]) + abs(W_out[1][j])) for j in range(H)))
        a3 = fig.add_axes([0.56, 0.07, 0.42, 0.22])
        a3.bar(range(len(infl)), infl, color=[GREY if i >= n_in else BLUE for i in range(len(infl))])
        a3.set_xticks(range(len(infl)))
        a3.set_xticklabels(names + fb, rotation=45, ha="right", fontsize=7)
        a3.set_title("influence on the wheels: sum over h of |input->h| x (|h->yL| + |h->yR|)", fontsize=9)
        for side in ("top", "right"):
            a3.spines[side].set_visible(False)
        extra = f", evolved plate {100 * info['plate'][0]:.0f} cm {info['plate'][1]:.0f}°" if info["plate"] else ""
        fig.suptitle(f"{title}\narchitecture {arch}, {H} hidden neurons, {len(genes)} weights{extra}; graph: blue +, "
                     f"red -, width = |w|, {int(100 * args.keep)} % strongest drawn", fontsize=9.5, color=DARK)
    fig.savefig(args.out, dpi=150)
    print("written:", args.out)


if __name__ == "__main__":
    main()
