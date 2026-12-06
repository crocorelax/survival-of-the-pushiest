"""Export the best genotype of each family of the LAST generation of a run, to watch them one by one in the
window app (SimulateurER --genome-file ...) and to sort them into behaviour families by hand.

Needs genomes.csv (evolve ... --log-genomes N; with N larger than the number of generations, only the first and
the last generations are written, e.g. --log-genomes 1000).

Three ways to group the individuals of the last generation:
  species  genetic families: genotypes closer than --delta (RMS gene difference) to the centre of the group,
           as in tools/plot_species.py
  island   the island they live on (island model only)
  ancestor the individual of the first generation they descend from (family column of population.csv)
For each group of at least --min-size individuals, the best one (highest fitness in that generation) is written
as a genome file with the same format as best_genome.txt, plus summary.md with the command lines to watch them.

Run:  python tools/export_families.py results/I50_B_genomes  [--delta 0.4] [--config experiments/I50_B.json]
Written with an AI assistant (declare it in the report).
"""
import argparse
import csv
import json
import os
import sys
from collections import defaultdict

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from plot_species import read_genomes, speciate  # noqa: E402


def last_generation_info(run_dir, g):
    info = {}
    with open(os.path.join(run_dir, "population.csv"), newline="") as f:
        for row in csv.DictReader(f):
            if int(row["generation"]) == g:
                info[int(row["rank"])] = (float(row["fitness"]), int(row["family"]), int(row.get("island") or 0))
    return info


def export(run_dir, delta=0.4, min_size=3, config=None, out=None):
    gens, G = read_genomes(run_dir)
    g = gens[-1]
    X = G[g]
    P = len(X)
    with open(os.path.join(run_dir, "params.json")) as fh:
        params = json.load(fh)
    arch, hidden = params["arch"], params["n_hidden"]
    info = last_generation_info(run_dir, g)
    species = speciate(gens, G, delta)[g]
    groupings = {
        "species": {i: int(species[i]) for i in range(P)},
        "island": {i: info[i][2] for i in range(P)},
        "ancestor": {i: info[i][1] for i in range(P)},
    }
    out = out or os.path.join(run_dir, "families")
    os.makedirs(out, exist_ok=True)
    cfg = config or "experiments\\<the configuration of this run>.json"
    lines = [f"# Best genome of each family, generation {g} of {run_dir}", "",
             "Ranks and fitness are those of that generation (mean over its 5 layouts: noisy, a rank 3 can be as good "
             "as a rank 1). Watch them on several layouts (N / P in the app) before sorting them into behaviours.", ""]
    for kind, groups in groupings.items():
        members = defaultdict(list)
        for i in range(P):                                   # rank order: the first member is the best
            members[groups[i]].append(i)
        big = sorted([(key, m) for key, m in members.items() if len(m) >= min_size], key=lambda t: t[1][0])
        lines += [f"## By {kind} ({len(big)} groups of at least {min_size}, "
                  f"{P - sum(len(m) for _, m in big)} individuals in smaller groups)", "",
                  "| file | size | best rank | best fitness | mean fitness | islands (count) | watch it |", "|---|---|---|---|---|---|---|"]
        for k, (key, m) in enumerate(big):
            best = m[0]
            label = key if kind == "island" else k + 1          # islands keep their own number
            name = f"{kind}_{label}_size{len(m)}.txt"
            path = os.path.join(out, name)
            with open(path, "w") as fh:
                fh.write(f"# arch {arch} hidden {hidden} genes {len(X[best])} fitness {info[best][0]} "
                         f"group {kind} {label} size {len(m)} rank {best} generation {g}\n")
                for x in X[best]:
                    fh.write(f"{float(x)!r}\n")
            isl = defaultdict(int)
            for i in m:
                isl[info[i][2]] += 1
            isl_txt = " ".join(f"{a}:{b}" for a, b in sorted(isl.items()))
            rel = os.path.join(out, name).replace("/", "\\")
            lines.append(f"| {name} | {len(m)} | {best} | {info[best][0]:.3f} | "
                         f"{np.mean([info[i][0] for i in m]):.3f} | {isl_txt} | "
                         f"`out\\build\\x64-release\\SimulateurER.exe --config {cfg} --genome-file {rel}` |")
        lines.append("")
    with open(os.path.join(out, "summary.md"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("run_dir")
    ap.add_argument("--delta", type=float, default=0.4)
    ap.add_argument("--min-size", type=int, default=3)
    ap.add_argument("--config", help="configuration file of the run, only to write the command lines")
    ap.add_argument("--out")
    a = ap.parse_args()
    print(export(a.run_dir, a.delta, a.min_size, a.config, a.out))
