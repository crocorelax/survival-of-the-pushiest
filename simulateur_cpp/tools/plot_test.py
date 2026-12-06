"""Task 6: results on the held-out TEST set as box plots (success rate and time to completion).

Usage:
    python tools/plot_test.py --out test.png "final robot, 60 s=a_t60.csv" "final robot, 180 s=a_t180.csv"
           "10 seeds of the final configuration, 180 s=s1.csv;s2.csv;..." [--table test.md]

Each argument is "label=file.csv" (files written by `evaluate --out`; several files separated by ';', or a pattern
such as seed*_t180.csv, are pooled).
Left: % of the buckets pushed out in each episode (one point per layout). Right: time to clear the whole layout,
for the episodes where every bucket went out. Under each box: % of all buckets out, % of layouts cleared.
Also writes a markdown table (--table) with the same numbers and the quartiles.

Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import glob
import statistics
import textwrap

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

COLOURS = ["#378ADD", "#D4537E", "#1D9E75", "#EF9F27", "#7F77DD", "#E24B4A"]
DARK = "#444441"


def load(files):
    rows = []
    for pattern in files.split(";"):
        # a pattern (seed*_t180.csv) is expanded here because the Windows shell does not do it
        for f in sorted(glob.glob(pattern)) or [pattern]:
            rows += list(csv.DictReader(open(f, newline="")))
    pct = [100.0 * int(r["buckets_out"]) / int(r["n_buckets"]) for r in rows]
    times = [float(r["time_all_out"]) for r in rows if r["all_out"] == "1" and r["time_all_out"]]
    total = 100.0 * sum(int(r["buckets_out"]) for r in rows) / sum(int(r["n_buckets"]) for r in rows)
    cleared = 100.0 * sum(r["all_out"] == "1" for r in rows) / len(rows)
    left = sum(r["robot_left"] == "1" for r in rows)
    return {"pct": pct, "times": times, "total": total, "cleared": cleared, "left": left, "n": len(rows)}


def q(v):
    if len(v) < 2:
        return (v[0], v[0], v[0]) if v else (float("nan"),) * 3
    a, b, c = statistics.quantiles(v, n=4, method="inclusive")
    return a, b, c


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("entries", nargs="+")
    ap.add_argument("--out", required=True)
    ap.add_argument("--table", default="")
    ap.add_argument("--title", default="Held-out test set")
    args = ap.parse_args()
    data = []
    for e in args.entries:
        label, files = e.split("=", 1)
        data.append((label, load(files)))

    fig, (a1, a2) = plt.subplots(1, 2, figsize=(5 + 2.2 * len(data), 5.2))
    for ax, key, ylabel in ((a1, "pct", "% of the buckets pushed out (per episode)"),
                            (a2, "times", "time to clear the layout (s), cleared episodes")):
        vals = [d[key] for _, d in data]
        bp = ax.boxplot([v if v else [float("nan")] for v in vals], widths=0.5, patch_artist=True, showfliers=False,
                        medianprops=dict(color=DARK, lw=1.5))
        for k, patch in enumerate(bp["boxes"]):
            patch.set_facecolor(COLOURS[k % len(COLOURS)])
            patch.set_alpha(0.55)
        for k, v in enumerate(vals):
            jitter = [k + 1 + 0.18 * ((i * 0.618) % 1 - 0.5) for i in range(len(v))]
            ax.scatter(jitter, v, s=7, color=COLOURS[k % len(COLOURS)], alpha=0.6, zorder=3)
        ax.set_xticks(range(1, len(data) + 1))
        if key == "pct":
            ax.set_xticklabels([f"{textwrap.fill(l, 20)}\n{d['total']:.1f} % out\n{d['cleared']:.0f} % cleared" for l, d in data], fontsize=8)
        else:
            ax.set_xticklabels([f"{textwrap.fill(l, 20)}\n{len(d['times'])} cleared layout{'s' if len(d['times']) != 1 else ''}" for l, d in data], fontsize=8)
        ax.set_ylabel(ylabel, fontsize=9)
        for side in ("top", "right"):
            ax.spines[side].set_visible(False)
    fig.suptitle(args.title, fontsize=11, color=DARK)
    fig.tight_layout()
    fig.savefig(args.out, dpi=150)
    print("written:", args.out)

    lines = ["| Condition | Episodes | % buckets out (all) | % per episode: Q1 / median / Q3 | % layouts cleared | "
             "time to clear: Q1 / median / Q3 | robot left |", "|---|---|---|---|---|---|---|"]
    for label, d in data:
        p1, p2, p3 = q(d["pct"])
        t1, t2, t3 = q(d["times"])
        lines.append(f"| {label} | {d['n']} | {d['total']:.1f} % | {p1:.0f} / {p2:.0f} / {p3:.0f} % | {d['cleared']:.0f} % | "
                     f"{t1:.0f} / {t2:.0f} / {t3:.0f} s | {d['left']} |")
    text = "\n".join(lines) + "\n"
    print(text)
    if args.table:
        open(args.table, "w", encoding="utf-8").write(text)


if __name__ == "__main__":
    main()
