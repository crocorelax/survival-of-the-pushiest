Series K (no reverse penalty), seeds 1-10, re-evaluated on the analysis layouts 700000-700029 at 180 s with the current
evaluate (which logs distance_forward and distance_backward; the K_eval files predate these columns), to show which
seeds drive backwards. Command, per seed:
evaluate --config experiments/serie_K/K_D_cam_t180.json --genome-file results/serie_K/K_D_cam_t180/seed_N/best_genome.txt --layouts 700000-700029 --time 180 --out K_D_cam_t180_sN_t180.csv
