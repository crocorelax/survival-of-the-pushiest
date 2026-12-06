"""Task 5: total compute used by the evolution runs (every generations.csv under a results folder).

Usage:
    python tools/compute_budget.py results --out results/final/compute_budget.md

For each series (first folder level under results, archive included) and in total: number of runs, generations,
episodes simulated for the evolution (generations x population x K, + validation), simulated robot time, and
wall-clock time of the runs on our PC (the 'seconds' column of generations.csv; every run used all the cores).

Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import json
import os
from collections import defaultdict


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("results")
    ap.add_argument("--out", default="")
    args = ap.parse_args()
    agg = defaultdict(lambda: defaultdict(float))
    for root, _, files in os.walk(args.results):
        if "generations.csv" not in files or "params.json" not in files:
            continue
        rel = os.path.relpath(root, args.results).replace("\\", "/").split("/")
        series = "/".join(rel[:2]) if rel[0] == "archive" else rel[0]
        try:
            p = json.load(open(os.path.join(root, "params.json")))
        except (OSError, ValueError):
            continue
        rows = list(csv.DictReader(open(os.path.join(root, "generations.csv"), newline="")))
        if not rows:
            continue
        g = len(rows)
        pop = p.get("pop_size", 50) * max(1, p.get("islands", 1))
        k = p.get("episodes", 5)
        n_val = sum(1 for r in rows if r.get("validation_percent_out")) * p.get("validation_size", 20)
        episodes = g * pop * k + n_val
        a = agg[series]
        a["runs"] += 1
        a["generations"] += g
        a["episodes"] += episodes
        a["seconds"] += float(rows[-1]["seconds"])
        a["finished"] += os.path.exists(os.path.join(root, "best_genome.txt"))
    lines = ["| Series | Runs | Generations | Episodes simulated (evolution + validation) | Wall-clock time |",
             "|---|---|---|---|---|"]
    tot = defaultdict(float)
    for s in sorted(agg):
        a = agg[s]
        for key in a:
            tot[key] += a[key]
        lines.append(f"| {s} | {a['runs']:.0f} | {a['generations']:.0f} | {a['episodes'] / 1e6:.2f} M | {a['seconds'] / 3600:.1f} h |")
    lines.append(f"| **Total** | **{tot['runs']:.0f}** | **{tot['generations']:.0f}** | **{tot['episodes'] / 1e6:.2f} M** | "
                 f"**{tot['seconds'] / 3600:.0f} h** |")
    text = "\n".join(lines) + "\n"
    print(text)
    if args.out:
        os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
        open(args.out, "w", encoding="utf-8").write(text)


if __name__ == "__main__":
    main()
