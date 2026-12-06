"""Summary table of the evaluation CSV files written by `evaluate` (one file per configuration, seed and duration).

Usage:
    python tools/summarize_eval.py results/K_eval --out results/K_eval/summary.md

File names must look like <CONFIG>_s<SEED>_t<SECONDS>.csv (as written by experiments/run_K.bat).
For each configuration and duration, over the 5 final robots (one per seed):
  * % of the buckets pushed out (each robot: all its buckets out / all buckets, on the 100 layouts),
    median and inter-quartile range over the seeds, and the best seed;
  * % of the layouts fully cleared, and the median time to clear them;
  * episodes where the robot left the arena, and mean seconds spent against a wall.

Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import re
import statistics
from collections import defaultdict
from pathlib import Path


def quartiles(values):
    """Median, first and third quartile (same convention as plot_compare.py: inclusive method)."""
    if len(values) == 1:
        return values[0], values[0], values[0]
    q1, q2, q3 = statistics.quantiles(values, n=4, method="inclusive")
    return q2, q1, q3


def read_robot(path):
    """One CSV = one robot on N layouts -> its own figures."""
    rows = list(csv.DictReader(open(path, newline="")))
    buckets = sum(int(r["n_buckets"]) for r in rows)
    out = sum(int(r["buckets_out"]) for r in rows)
    cleared = [r for r in rows if r["all_out"] == "1"]
    times = [float(r["time_all_out"]) for r in cleared if r["time_all_out"]]
    return {
        "pct_out": 100.0 * out / buckets if buckets else 0.0,
        "pct_cleared": 100.0 * len(cleared) / len(rows) if rows else 0.0,
        "times": times,
        "left": sum(int(r["robot_left"]) for r in rows),
        "episodes": len(rows),
        "wall_s": statistics.mean(float(r["seconds_against_wall"]) for r in rows) if rows else 0.0,
        # seconds driving backwards (column added on 25/11; older files do not have it)
        "back_s": statistics.mean(float(r["seconds_reversing"]) for r in rows) if rows and "seconds_reversing" in rows[0] else None,
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("folder")
    ap.add_argument("--out", default=None, help="markdown file (default: print only)")
    args = ap.parse_args()

    groups = defaultdict(dict)   # (config, seconds) -> {seed: robot}
    for f in sorted(Path(args.folder).glob("*.csv")):
        m = re.match(r"(.+)_s(\d+)_t(\d+)\.csv$", f.name)
        if m:
            groups[(m.group(1), int(m.group(3)))][int(m.group(2))] = read_robot(f)

    lines = ["| Configuration | Test duration | Robots | % buckets out, median (IQR) | best seed | "
             "% layouts cleared (median) | median time to clear | left the arena | s against a wall | s reversing |",
             "|---|---|---|---|---|---|---|---|---|---|"]
    for (config, seconds), robots in sorted(groups.items()):
        pct = [r["pct_out"] for r in robots.values()]
        med, q1, q3 = quartiles(pct)
        best_seed = max(robots, key=lambda s: robots[s]["pct_out"])
        cleared = statistics.median(r["pct_cleared"] for r in robots.values())
        times = [t for r in robots.values() for t in r["times"]]
        t_txt = f"{statistics.median(times):.0f} s" if times else "-"
        left = sum(r["left"] for r in robots.values())
        episodes = sum(r["episodes"] for r in robots.values())
        wall = statistics.mean(r["wall_s"] for r in robots.values())
        backs = [r["back_s"] for r in robots.values() if r["back_s"] is not None]
        back_txt = f"{statistics.mean(backs):.1f}" if backs else "-"
        lines.append(f"| {config} | {seconds} s | {len(robots)} | {med:.1f} % ({q1:.1f}-{q3:.1f}) | "
                     f"{best_seed} ({robots[best_seed]['pct_out']:.1f} %) | {cleared:.0f} % | {t_txt} | "
                     f"{left} / {episodes} | {wall:.1f} | {back_txt} |")
    text = "\n".join(lines) + "\n"
    print(text)
    if args.out:
        Path(args.out).write_text(text, encoding="utf-8")


if __name__ == "__main__":
    main()
