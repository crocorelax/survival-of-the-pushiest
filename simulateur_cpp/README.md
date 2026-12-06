# Evolutionary Robotics, Task Sheet 1: an evolved neural controller for a bucket-clearing robot

A differential-drive robot pushes buckets out of a 2 m arena through 4 gaps. Its controller is a small neural
network whose weights are found by an evolutionary algorithm (no gradient descent). Everything is C++17
(simulator, controller, fitness, EA, NEAT); Python is used only for figures and tables.

Final result: 83.2 % of the buckets out on 100 held-out test layouts (180 s); median 55.5 % over 10 seeds.

## 1. Install and build

Requirements: Windows 10/11 64-bit, Visual Studio 2026 with "Desktop development with C++" and CMake; Python 3.10.0+.

1. Open the folder `simulateur_cpp` in Visual Studio (File > Open > Folder): CMake configures itself.
2. Choose the configuration **x64-Release** and build all (Build > Build All).
   Executables land in `out\build\x64-release\`: `evolve.exe`, `evaluate.exe`, `SimulateurER.exe` and the tests.
3. Run the unit tests: `sim_tests`, `controller_tests`, `fitness_tests`, `ea_tests`, `neat_tests` (all must pass).
4. Python tools: `python -m pip install -r requirements.txt`.

## 2. Watch the final robot (visual mode, live demo)

```
out\build\x64-release\SimulateurER.exe --config experiments\serie_M\M_D_cam_t180.json --genome-file results\serie_M\M_D_cam_t180_mixtop\best_genome.txt --time 180
```

Keys: N / P next / previous layout (new random environment), R restart, H sensor rays, + / − speed, Space pause,
T episode length (60 → 120 → 180 → 300 s), M who drives (random input → network → keyboard), arrows drive by hand,
Esc quit. `--seed N` replays layout N, `--buckets N` forces the number of buckets.

## 3. Commands (headless)

| What | Command |
| --- | --- |
| Evolve | `evolve --config experiments\serie_M\M_D_cam_t180.json --out results\my_run --seeds 1-10` |
| Evaluate a saved robot | `evaluate --config CONFIG --genome-file best_genome.txt --layouts 1000000-1000099 --time 180 --out eval.csv` |
| Options of evaluate | `--buckets N`, `--trace FILE` (positions every step), `--lesion camera,memory,wheels` |

Per-episode metrics written by `evaluate`: buckets out, time to clear, wall hits, time against walls, robot left,
area covered, distance forwards and backwards (`src/evaluate_main.cpp`).

## 4. Reproduce the report

| Script (in `experiments\`) | What it does | Time |
| --- | --- | --- |
| `rerun_evolution.bat` | the final evolution from scratch (10 seeds + final robot) into `results\rerun\` | ~20 h |
| `run_task67.bat` | every evaluation of tasks 6 and 7 (test set, scenarios, lesions, robustness) into `results\final\` | ~45 min |
| `regenerate_figures.bat` | every figure and table of the report from the raw logs, no simulation | ~2 min |

**Seeds.** Evolution: run seeds 1–10 (layouts drawn from the run seed and the generation); final robot: seed 11.
Validation: layouts 900000–900019. Analysis: 700000–700099. Test (only for the final evaluation): 1000000–1000099.

**Expected spread.** A re-run should give a median of about 55 % over the 10 seeds (seed-to-seed IQR 53.4–63.0 %,
single seeds from about 30 % to 75 %). Results are identical for the same seed and the same build; another compiler
or OS changes the last floating-point digits, so compare distributions (report, Appendix A).

## 5. Folder layout

| Folder | Content |
| --- | --- |
| `src/` | `sim.*` simulator, `controller.*` networks A–D and NEAT decoding, `fitness.*`, `ea.*` + `ea_tools.*` EA, `neat.*`, `evolve_main.cpp`, `evaluate_main.cpp`, `main_win32.cpp` app |
| `tests/` | unit tests of each module |
| `experiments/` | every configuration file (all hyperparameters) and run script; index in `experiments/LISEZMOI.md` |
| `results/` | best genomes, `generations.csv`, `params.json` of every run; evaluations; `final/` = tasks 6 and 7. The runs of the first physics model (`results/archive/`) are kept on my PC but not in the repository |
| `tools/` | Python figures and tables (`plot_*.py`, `summarize_eval.py`, `pick_scenarios.py`, `compute_budget.py`) |

## 6. Use of AI

Solo project. Parts of the code and of the tools were written with an AI assistant (Claude, Anthropic); each such
file says so in its header. The full list is in the report (section "Use of AI tools" and Appendix E). I have reviewed and can
explain all of the code.
