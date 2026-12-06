# Task 7: success scenarios, and Task 6: failure cases (held-out test set, 180-s episodes)

Test set: 100 layouts (1000000 to 1000099), never used before (neither in evolution, validation nor analysis). Robot: `results\serie_M\M_D_cam_t180_mixtop\best_genome.txt`.

| Scenario | Layout seed | Buckets out | Time | Place in the test-set distribution | Replay in the app |
|---|---|---|---|---|---|
| 1. Many buckets (8) | 1000012 | 8 / 8 | 160 s | median clearing time of the 24 / 100 cleared 8-bucket layouts (24 % cleared, 75 % of the buckets out) | `SimulateurER.exe --config experiments\serie_M\M_D_cam_t180.json --genome-file results\serie_M\M_D_cam_t180_mixtop\best_genome.txt --time 180 --seed 1000012 --buckets 8` |
| 2. Bucket near a corner (0.22 m from it) | 1000009 | 4 / 4 | 141 s | the corner bucket went out in 3 of the 4 layouts with a bucket < 0.25 m from a corner (75 %) | `SimulateurER.exe --config experiments\serie_M\M_D_cam_t180.json --genome-file results\serie_M\M_D_cam_t180_mixtop\best_genome.txt --time 180 --seed 1000009` |
| 3. Unseen start (test set) | 1000027 | 5 / 5 | 132 s | median clearing time (percentile 51) of the 53 / 100 cleared test layouts | `SimulateurER.exe --config experiments\serie_M\M_D_cam_t180.json --genome-file results\serie_M\M_D_cam_t180_mixtop\best_genome.txt --time 180 --seed 1000027` |

## Failure cases

- Robot left the arena: 5 / 100 episodes (1000006, 1000013, 1000026, 1000053, 1000060).
- Less than half of the buckets out AND more than 60 s against a wall (stuck): 0 / 100.
- Bucket starting < 0.25 m from a corner left inside: 1 / 4.
- Layouts not cleared in 180 s: 47 / 100.

| Worst layouts | Buckets out | Time against a wall | Robot left | Replay |
|---|---|---|---|---|
| 1000099 | 0 / 7 | 10 s | no | `SimulateurER.exe --config experiments\serie_M\M_D_cam_t180.json --genome-file results\serie_M\M_D_cam_t180_mixtop\best_genome.txt --time 180 --seed 1000099` |
| 1000060 | 1 / 7 | 7 s | yes | `SimulateurER.exe --config experiments\serie_M\M_D_cam_t180.json --genome-file results\serie_M\M_D_cam_t180_mixtop\best_genome.txt --time 180 --seed 1000060` |
| 1000053 | 1 / 6 | 9 s | yes | `SimulateurER.exe --config experiments\serie_M\M_D_cam_t180.json --genome-file results\serie_M\M_D_cam_t180_mixtop\best_genome.txt --time 180 --seed 1000053` |

Figures: `scenarios_2_3.png`, `scenario_1_eight_buckets.png`, `failure_cases.png`

The strategy of each scenario (light, T-wall, wall following, ...) is described from the replay in the app.
