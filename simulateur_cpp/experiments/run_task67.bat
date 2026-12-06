@echo off
rem ============================================================================
rem FINAL EVALUATION (tasks 5, 6 and 7, optional robustness test). No evolution: only evaluations of saved robots
rem and figures. About 30-45 min. Everything goes to results\final.
rem
rem   Final robot:          results\serie_M\M_D_cam_t180_mixtop  (mix of the 5 best seeds of the final configuration)
rem   Final configuration:  experiments\serie_M\M_D_cam_t180     (10 independent seeds)
rem   TEST set:             layouts 1000000-1000099, never used before (evolution: layouts of seeds 1-11 per
rem                         generation; validation: 900000-900019; analysis: 700000-700099)
rem
rem   1. results\serie_Q: evaluation of the series Q robots (plate comparison), if not done by run_Q.bat
rem   2. test\    the final robot on the test set at 60 s and 180 s, with 8 buckets, and the 10 seeds of the final
rem               configuration; box plots test_boxplots.png + test_table.md                        (Task 6)
rem   3. fitness_curves.png: best and mean fitness per generation, 10 seeds, inter-quartile band     (Task 6)
rem   4. scenarios\  3 success scenarios + failure cases chosen by fixed rules, trajectories, scenarios.md (Tasks 6, 7)
rem   5. lesions\    the final robot with its camera / memory / wheel feedback switched off (analysis layouts)
rem   6. robustness\ the final robot in 3 changed arenas (gaps moved, T moved, both), test layouts   (bonus)
rem   7. network.png: the network of the final robot; compute_budget.md: total compute             (Task 5)
rem Can be started again: finished evaluations are skipped.
rem ============================================================================
setlocal
cd /d "%~dp0.."
set EVALUATE=out\build\x64-release\evaluate.exe
set G=results\serie_M\M_D_cam_t180_mixtop\best_genome.txt
set C=experiments\serie_M\M_D_cam_t180.json
set F=results\final
set TEST=1000000-1000099
if not exist "%EVALUATE%" (
    echo %EVALUATE% not found: build the x64-Release configuration in Visual Studio first.
    pause
    exit /b 1
)
powershell -NoProfile -Command "$s = (Get-ChildItem src -File | Where-Object { @('main_win32.cpp', 'evolve_main.cpp') -notcontains $_.Name } | Sort-Object LastWriteTime | Select-Object -Last 1).LastWriteTime; if ((Get-Item 'out\build\x64-release\evaluate.exe').LastWriteTime -lt $s) { exit 1 }"
if errorlevel 1 (
    echo evaluate.exe is older than the sources in src: rebuild the x64-Release configuration in Visual Studio first.
    pause
    exit /b 1
)
where python >nul 2>nul || (echo Python is needed for the figures. & pause & exit /b 1)
for %%D in (%F% %F%\test %F%\scenarios %F%\lesions %F%\robustness) do if not exist %%D mkdir %%D
echo Start: %date% %time%

rem ---- 1. series Q (plate comparison), evaluation if run_Q.bat stopped before it
if not exist results\serie_Q\Q_eval mkdir results\serie_Q\Q_eval
for /l %%S in (1,1,10) do for %%T in (60 180) do (
    if exist "results\serie_Q\Q_D_cam_t180_plate4\seed_%%S\best_genome.txt" if not exist "results\serie_Q\Q_eval\Q_D_cam_t180_plate4_s%%S_t%%T.txt" (
        "%EVALUATE%" --config experiments\serie_Q\Q_D_cam_t180_plate4.json --genome-file results\serie_Q\Q_D_cam_t180_plate4\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out results\serie_Q\Q_eval\Q_D_cam_t180_plate4_s%%S_t%%T.csv > results\serie_Q\Q_eval\Q_D_cam_t180_plate4_s%%S_t%%T.txt
    )
)
for %%T in (60 180) do if exist "results\serie_Q\Q_D_cam_t180_plate4_mixtop\best_genome.txt" if not exist "results\serie_Q\Q_eval\Q_D_cam_t180_plate4_mixtop_s11_t%%T.txt" (
    "%EVALUATE%" --config experiments\serie_Q\Q_D_cam_t180_plate4.json --genome-file results\serie_Q\Q_D_cam_t180_plate4_mixtop\best_genome.txt --layouts 700000-700099 --time %%T --out results\serie_Q\Q_eval\Q_D_cam_t180_plate4_mixtop_s11_t%%T.csv > results\serie_Q\Q_eval\Q_D_cam_t180_plate4_mixtop_s11_t%%T.txt
)
python tools\summarize_eval.py results\serie_Q\Q_eval --out results\serie_Q\Q_eval\summary.md >nul
python tools\plot_compare.py results\serie_M\M_D_cam_t180 results\serie_Q\Q_D_cam_t180_plate4 --out results\serie_Q\manual_vs_evolved_plate.png --labels hand_designed_plate evolved_plate_seed4 >nul

rem ---- 2. TEST set
call :eval %C% %G% %TEST% 60 %F%\test\final_t60 ""
call :eval %C% %G% %TEST% 180 %F%\test\final_t180 ""
call :eval %C% %G% %TEST% 180 %F%\test\final_8buckets_t180 "--buckets 8"
for /l %%S in (1,1,10) do (
    call :eval %C% results\serie_M\M_D_cam_t180\seed_%%S\best_genome.txt %TEST% 180 %F%\test\seed%%S_t180 ""
)
python tools\plot_test.py --out %F%\test\test_boxplots.png --table %F%\test\test_table.md --title "Held-out test set (layouts %TEST%)" "final robot, 60 s=%F%\test\final_t60.csv" "final robot, 180 s=%F%\test\final_t180.csv" "final robot, 8 buckets, 180 s=%F%\test\final_8buckets_t180.csv" "10 seeds of the final configuration, 180 s=%F%\test\seed*_t180.csv"

rem ---- 3. fitness curves
python tools\plot_fitness_curves.py results\serie_M\M_D_cam_t180 --out %F%\fitness_curves.png --title "Final configuration M_D_cam_t180 (10 independent seeds)"

rem ---- 4. scenarios and failure cases
python tools\pick_scenarios.py --evaluate %EVALUATE% --config %C% --genome %G% --test180 %F%\test\final_t180.csv --test8 %F%\test\final_8buckets_t180.csv --out-dir %F%\scenarios

rem ---- 5. lesions (analysis layouts, not the test set)
call :eval %C% %G% 700000-700099 180 %F%\lesions\intact ""
for %%L in (camera memory wheels) do call :eval %C% %G% 700000-700099 180 %F%\lesions\no_%%L "--lesion %%L"
call :eval %C% %G% 700000-700099 180 %F%\lesions\no_memory_wheels "--lesion memory,wheels"
python tools\plot_test.py --out %F%\lesions\lesions.png --table %F%\lesions\lesions_table.md --title "Final robot with parts of its network switched off (analysis layouts, 180 s)" "intact=%F%\lesions\intact.csv" "no camera=%F%\lesions\no_camera.csv" "no memory m1 m2=%F%\lesions\no_memory.csv" "no wheel feedback=%F%\lesions\no_wheels.csv" "no memory, no feedback=%F%\lesions\no_memory_wheels.csv"

rem ---- 6. robustness (bonus): changed arenas, not evolved again
for %%R in (R1_gaps_moved R2_T_moved R3_both) do (
    call :eval experiments\robustesse\%%R.json %G% %TEST% 180 %F%\robustness\%%R ""
    "%EVALUATE%" --config experiments\robustesse\%%R.json --genome-file %G% --layouts 1000027 --time 180 --trace %F%\robustness\trace_%%R.csv > nul
    python tools\plot_trajectories.py %F%\robustness\trace_%%R.csv --config experiments\robustesse\%%R.json --out %F%\robustness\trajectory_%%R.png --titles "%%R (layout 1000027)"
)
python tools\plot_test.py --out %F%\robustness\robustness.png --table %F%\robustness\robustness_table.md --title "Robustness: the final robot in changed arenas, not evolved again (test layouts, 180 s)" "normal arena=%F%\test\final_t180.csv" "gaps moved=%F%\robustness\R1_gaps_moved.csv" "T-wall moved=%F%\robustness\R2_T_moved.csv" "both=%F%\robustness\R3_both.csv"

rem ---- 7. network of the final robot, total compute
python tools\plot_network.py %G% --config %C% --out %F%\network.png --title "Final robot: M_D_cam_t180 mix of the 5 best seeds"
python tools\compute_budget.py results --out %F%\compute_budget.md

echo.
echo All finished: %date% %time%   (results in %F%)
pause
exit /b 0

:eval
rem %1 config, %2 genome, %3 layouts, %4 seconds, %5 output (without extension), %6 extra options (in quotes)
if exist "%5.txt" exit /b 0
"%EVALUATE%" --config %1 --genome-file %2 --layouts %3 --time %4 %~6 --out %5.csv > %5.txt
exit /b 0
