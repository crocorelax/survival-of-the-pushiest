@echo off
rem ============================================================================
rem REGENERATE EVERY FIGURE AND TABLE OF THE REPORT FROM THE RAW LOGS (no simulation, about 2 min).
rem Reads only files already in results\ (generations.csv, evaluation CSVs, traces) and writes the figures next to them.
rem To recompute the raw logs themselves: rerun_evolution.bat (evolution) and run_task67.bat (evaluations).
rem   Report section 4-5 (tuning):        results\serie_M\final_task*.png
rem   Report section 6 (task 6):          results\final\fitness_curves.png, test\test_boxplots.png, scenarios\*.png
rem   Report section 2 and 7 (lesions):   results\final\lesions\lesions.png
rem   Report section 7 (bonus):           results\final\robustness\robustness.png, results\serie_N\*.png
rem   Report section 5 (compute):         results\final\compute_budget.md
rem TODO (team): check that every figure of the report is in this list.
rem ============================================================================
setlocal
cd /d "%~dp0.."
where python >nul 2>nul || (echo Python is needed: pip install -r requirements.txt & pause & exit /b 1)
set RK=results\serie_K
set RM=results\serie_M
set RN=results\serie_N
set RQ=results\serie_Q
set F=results\final
set G=results\serie_M\M_D_cam_t180_mixtop\best_genome.txt
set C=experiments\serie_M\M_D_cam_t180.json

echo Tables of the evaluations...
for %%E in (%RK%\K_eval %RM%\M_eval %RN%\N_eval %RQ%\Q_eval) do if exist %%E python tools\summarize_eval.py %%E --out %%E\summary.md >nul

echo Architectures, exploit, tuning (sections 2 to 5)...
python tools\plot_compare.py %RM%\M_B_cam_t180 %RM%\M_C_cam_t180 %RM%\M_D_cam_t180 --out %RM%\M_camera_BCD.png --labels B C D
python tools\plot_compare.py %RK%\K_D_cam_t180 %RM%\M_D_cam_t180 --out %RM%\D_backward_fix.png --labels K_no_penalty M_reverse_penalty
python tools\plot_compare.py %RM%\M_D_cam_t180 %RM%\M_D_noX --out %RM%\final_task3_crossover.png --labels X3_block_crossover_R1 X0_no_crossover
python tools\plot_compare.py %RM%\M_D_sigma01 %RM%\M_D_cam_t180 %RM%\M_D_sigma04 --out %RM%\final_task4_sigma.png --labels sigma_0.1 sigma_0.2_final sigma_0.4
python tools\plot_compare.py %RM%\M_D_rate005 %RM%\M_D_cam_t180 %RM%\M_D_rate02 --out %RM%\final_task4_rate.png --labels rate_0.05 rate_0.1_final rate_0.2
python tools\plot_compare.py %RM%\M_D_k2 %RM%\M_D_cam_t180 %RM%\M_D_k5 --out %RM%\final_task5_tournament.png --labels k_2 k_3_final k_5
python tools\plot_compare.py %RM%\M_D_cam_t180 %RM%\M_D_pop100 --out %RM%\final_task5_population.png --labels pop_50_x_450_final pop_100_x_225

echo Task 6...
python tools\plot_fitness_curves.py %RM%\M_D_cam_t180 --out %F%\fitness_curves.png --title "Final configuration M_D_cam_t180 (10 independent seeds)"
python tools\plot_test.py --out %F%\test\test_boxplots.png --table %F%\test\test_table.md --title "Held-out test set (layouts 1000000-1000099)" "final robot, 60 s=%F%\test\final_t60.csv" "final robot, 180 s=%F%\test\final_t180.csv" "final robot, 8 buckets, 180 s=%F%\test\final_8buckets_t180.csv" "10 seeds of the final configuration, 180 s=%F%\test\seed*_t180.csv"
python tools\plot_trajectories.py %F%\scenarios\trace_scenarios.csv --config %C% --out %F%\scenarios\scenarios_2_3.png
python tools\plot_trajectories.py %F%\scenarios\trace_8_buckets.csv --config %C% --out %F%\scenarios\scenario_1_eight_buckets.png
python tools\plot_trajectories.py %F%\scenarios\trace_failures.csv --config %C% --out %F%\scenarios\failure_cases.png
python tools\plot_network.py %G% --config %C% --out %F%\network.png --title "Final robot: M_D_cam_t180 mix of the 5 best seeds"
python tools\plot_test.py --out %F%\lesions\lesions.png --table %F%\lesions\lesions_table.md --title "Final robot with parts of its network switched off (analysis layouts, 180 s)" "intact=%F%\lesions\intact.csv" "no camera=%F%\lesions\no_camera.csv" "no memory m1 m2=%F%\lesions\no_memory.csv" "no wheel feedback=%F%\lesions\no_wheels.csv" "no memory, no feedback=%F%\lesions\no_memory_wheels.csv"

echo Bonus and extras...
python tools\plot_test.py --out %F%\robustness\robustness.png --table %F%\robustness\robustness_table.md --title "Robustness: the final robot in changed arenas, not evolved again (test layouts, 180 s)" "normal arena=%F%\test\final_t180.csv" "gaps moved=%F%\robustness\R1_gaps_moved.csv" "T-wall moved=%F%\robustness\R2_T_moved.csv" "both=%F%\robustness\R3_both.csv"
python tools\plot_compare.py %RM%\M_D_cam_t180 %RN%\N_NEAT_cam_t180 --out %RN%\fixed_D_vs_NEAT.png --labels fixed_architecture_D NEAT
python tools\plot_neat.py %RN%\N_NEAT_cam_t180 --out %RN%\neat_structure.png > %RN%\neat_table.md
python tools\plot_compare.py %RM%\M_D_cam_t180 %RQ%\Q_D_cam_t180_plate4 --out %RQ%\manual_vs_evolved_plate.png --labels hand_designed_plate evolved_plate_seed4
python tools\compute_budget.py results --out %F%\compute_budget.md

echo.
echo All figures regenerated.
pause
