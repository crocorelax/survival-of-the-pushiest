"""Task 7 (success scenarios) and Task 6 (failure cases), chosen on the held-out TEST set by fixed rules,
never by hand-picking the luckiest run.

Usage:
    python tools/pick_scenarios.py --evaluate out\\build\\x64-release\\evaluate.exe --config CONFIG --genome GENOME
           --test180 test_t180.csv --test8 test8_t180.csv --out-dir results\\final\\scenarios

Rules (all on the test layouts, 180-s episodes):
  1. Many buckets: the layouts forced to 8 buckets; among those fully cleared, the one whose clearing time is the
     MEDIAN of the cleared ones.
  2. Near a corner: the layouts whose closest bucket starts less than 0.25 m from a corner of the arena (no gap
     there); among those where that bucket was pushed out, the one with the median clearing time (or median %).
  3. Unseen start: any test layout; among the cleared ones, the one with the median clearing time.
  Failure cases: the 3 test layouts with the fewest buckets out (ties: most time against a wall), and counts of
  the typical failures (robot left the arena, stuck against walls, corner bucket left inside).
Then replays them with `evaluate --trace`, draws the trajectories (plot_trajectories.py) and writes scenarios.md:
for each one its layout seed, buckets out, time, its place in the test-set distribution, and the command that
replays it in the app.

Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import os
import statistics
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def rows_of(path):
    rows = list(csv.DictReader(open(path, newline="")))
    for r in rows:
        r["pct"] = 100.0 * int(r["buckets_out"]) / int(r["n_buckets"])
        r["time"] = float(r["time_all_out"]) if r["all_out"] == "1" and r["time_all_out"] else None
    return rows


def median_row(rows, key):
    """The row whose `key` is the median of the rows (the lower middle one for an even count)."""
    s = sorted(rows, key=lambda r: r[key])
    return s[(len(s) - 1) // 2]


def percentile_of(value, values):
    return 100.0 * sum(v <= value for v in values) / len(values)


def run(cmd):
    print(">", " ".join(cmd))
    subprocess.run(cmd, check=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--evaluate", required=True)
    ap.add_argument("--config", required=True)
    ap.add_argument("--genome", required=True)
    ap.add_argument("--test180", required=True)
    ap.add_argument("--test8", required=True)
    ap.add_argument("--out-dir", required=True)
    ap.add_argument("--corner", type=float, default=0.25)
    args = ap.parse_args()
    os.makedirs(args.out_dir, exist_ok=True)
    test, test8 = rows_of(args.test180), rows_of(args.test8)
    cleared = [r for r in test if r["time"] is not None]
    cleared8 = [r for r in test8 if r["time"] is not None]
    all_times = [r["time"] for r in cleared]

    md = ["# Task 7: success scenarios, and Task 6: failure cases (held-out test set, 180-s episodes)", "",
          f"Test set: {len(test)} layouts ({test[0]['layout_seed']} to {test[-1]['layout_seed']}), never used before "
          f"(neither in evolution, validation nor analysis). Robot: `{args.genome}`.", "",
          "| Scenario | Layout seed | Buckets out | Time | Place in the test-set distribution | Replay in the app |",
          "|---|---|---|---|---|---|"]
    replay = (lambda seed, extra="": f"`SimulateurER.exe --config {args.config} --genome-file {args.genome} --time 180 "
                                    f"--seed {seed}{extra}`")
    scen = []

    # 1. many buckets
    if cleared8:
        r = median_row(cleared8, "time")
        scen.append(("8 buckets", r, True))
        md.append(f"| 1. Many buckets (8) | {r['layout_seed']} | {r['buckets_out']} / 8 | {r['time']:.0f} s | "
                  f"median clearing time of the {len(cleared8)} / {len(test8)} cleared 8-bucket layouts "
                  f"({100 * len(cleared8) / len(test8):.0f} % cleared, "
                  f"{statistics.mean(x['pct'] for x in test8):.0f} % of the buckets out) | {replay(r['layout_seed'], ' --buckets 8')} |")
    else:
        md.append(f"| 1. Many buckets (8) | - | - | - | no 8-bucket layout fully cleared in 180 s | - |")

    # 2. near a corner
    corner = [r for r in test if float(r["corner_bucket_dist"]) < args.corner]
    corner_ok = [r for r in corner if r["corner_bucket_out"] == "1"]
    if corner_ok:
        pool = [r for r in corner_ok if r["time"] is not None]
        r = median_row(pool, "time") if pool else median_row(corner_ok, "pct")
        scen.append(("near a corner", r, False))
        tt = f"{r['time']:.0f} s" if r["time"] else "not cleared"
        md.append(f"| 2. Bucket near a corner ({float(r['corner_bucket_dist']):.2f} m from it) | {r['layout_seed']} | "
                  f"{r['buckets_out']} / {r['n_buckets']} | {tt} | the corner bucket went out in {len(corner_ok)} of the "
                  f"{len(corner)} layouts with a bucket < {args.corner} m from a corner ({100 * len(corner_ok) / max(1, len(corner)):.0f} %) "
                  f"| {replay(r['layout_seed'])} |")
    # 3. unseen start
    if cleared:
        r = median_row(cleared, "time")
        scen.append(("unseen start", r, False))
        md.append(f"| 3. Unseen start (test set) | {r['layout_seed']} | {r['buckets_out']} / {r['n_buckets']} | "
                  f"{r['time']:.0f} s | median clearing time (percentile {percentile_of(r['time'], all_times):.0f}) of "
                  f"the {len(cleared)} / {len(test)} cleared test layouts | {replay(r['layout_seed'])} |")

    # failure cases
    worst = sorted(test, key=lambda r: (r["pct"], -float(r["seconds_against_wall"])))[:3]
    left = [r for r in test if r["robot_left"] == "1"]
    stuck = [r for r in test if r["pct"] < 50 and float(r["seconds_against_wall"]) > 60]
    corner_left = [r for r in corner if r["corner_bucket_out"] == "0"]
    md += ["", "## Failure cases", "",
           f"- Robot left the arena: {len(left)} / {len(test)} episodes "
           f"({', '.join(r['layout_seed'] for r in left[:6])}{'...' if len(left) > 6 else ''}).",
           f"- Less than half of the buckets out AND more than 60 s against a wall (stuck): {len(stuck)} / {len(test)}.",
           f"- Bucket starting < {args.corner} m from a corner left inside: {len(corner_left)} / {len(corner)}.",
           f"- Layouts not cleared in 180 s: {len(test) - len(cleared)} / {len(test)}.", "",
           "| Worst layouts | Buckets out | Time against a wall | Robot left | Replay |", "|---|---|---|---|---|"]
    for r in worst:
        md.append(f"| {r['layout_seed']} | {r['buckets_out']} / {r['n_buckets']} | {float(r['seconds_against_wall']):.0f} s | "
                  f"{'yes' if r['robot_left'] == '1' else 'no'} | {replay(r['layout_seed'])} |")

    # replays and trajectory figures
    py = sys.executable
    plot = os.path.join(HERE, "plot_trajectories.py")
    normal = [r["layout_seed"] for name, r, eight in scen if not eight]
    eight = [r["layout_seed"] for name, r, e in scen if e]
    base = [args.evaluate, "--config", args.config, "--genome-file", args.genome, "--time", "180"]
    figs = []
    if normal:
        tr = os.path.join(args.out_dir, "trace_scenarios.csv")
        run(base + ["--layouts", ",".join(normal), "--trace", tr])
        titles = [f"{'2. Near a corner' if n == 'near a corner' else '3. Unseen start'} (layout {r['layout_seed']})"
                  for n, r, e in scen if not e]
        out = os.path.join(args.out_dir, "scenarios_2_3.png")
        run([py, plot, tr, "--config", args.config, "--out", out, "--layouts", ",".join(normal), "--titles", "|".join(titles)])
        figs.append(out)
    if eight:
        tr = os.path.join(args.out_dir, "trace_8_buckets.csv")
        run(base + ["--layouts", ",".join(eight), "--buckets", "8", "--trace", tr])
        out = os.path.join(args.out_dir, "scenario_1_eight_buckets.png")
        run([py, plot, tr, "--config", args.config, "--out", out, "--titles", f"1. Many buckets (layout {eight[0]}, 8 buckets)"])
        figs.append(out)
    tr = os.path.join(args.out_dir, "trace_failures.csv")
    run(base + ["--layouts", ",".join(r["layout_seed"] for r in worst), "--trace", tr])
    out = os.path.join(args.out_dir, "failure_cases.png")
    run([py, plot, tr, "--config", args.config, "--out", out, "--layouts", ",".join(r["layout_seed"] for r in worst),
         "--titles", "|".join(f"Failure: layout {r['layout_seed']}" for r in worst)])
    figs.append(out)
    md += ["", "Figures: " + ", ".join(f"`{os.path.basename(f)}`" for f in figs),
           "", "The strategy of each scenario (light, T-wall, wall following, ...) is described from the replay in the app."]
    open(os.path.join(args.out_dir, "scenarios.md"), "w", encoding="utf-8").write("\n".join(md) + "\n")
    print("\n".join(md))


if __name__ == "__main__":
    main()
