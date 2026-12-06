@echo off
rem ============================================================================
rem NIGHT SERIES (series L + end of series K), around the final configuration K_D_cam_t180
rem (architecture D, camera, 8 "unlimited" IR, physics 2, 180-s episodes). About 8 to 9 h.
rem Can be stopped (Ctrl+C) and started again: finished runs are skipped. In order of priority:
rem   1. Task 3  L_D_noX          without crossover, seeds 1-5          (reference: K_D_cam_t180, block crossover R1)
rem   2. Task 4  L_D_rate005 / L_D_rate02 / L_D_sigma01 / L_D_sigma04   one mutation setting at a time, seeds 1-3
rem   3. Task 6  K_D_cam_t180 seeds 6-10                                (final configuration: 10 independent seeds)
rem   4. Control K_D_cam_t180_cont  the D champion (seed 5) alone, 450 more generations (same budget as the mix)
rem   5. Task 5  L_D_k2 / L_D_k5   selection pressure (tournament k), seeds 1-3
rem   6. Evaluation of every new robot on the 100 analysis layouts (700000-700099) at 60 s and 180 s,
rem      summaries and figures.
rem The held-out TEST set of task 6 is NOT used here: it is kept for the final robot only.
rem ============================================================================
setlocal
cd /d "%~dp0.."
set EVOLVE=out\build\x64-release\evolve.exe
set EVALUATE=out\build\x64-release\evaluate.exe
set L=experiments\serie_L
set RL=results\serie_L
set K=experiments\serie_K
set RK=results\serie_K
if not exist "%EVOLVE%" (
    echo %EVOLVE% not found: build the x64-Release configuration in Visual Studio first.
    pause
    exit /b 1
)
for %%T in (sim_tests controller_tests fitness_tests ea_tests) do (
    out\build\x64-release\%%T.exe >nul 2>nul || (
        echo %%T fails: run it in Visual Studio to see which test.
        pause
        exit /b 1
    )
)
echo Start: %date% %time%
if not exist %RL% mkdir %RL%
call :seeds %L%\L_D_noX.json %RL%\L_D_noX 1 5 || goto :failed
for %%C in (L_D_rate005 L_D_rate02 L_D_sigma01 L_D_sigma04) do (
    call :seeds %L%\%%C.json %RL%\%%C 1 3 || goto :failed
)
call :seeds %K%\K_D_cam_t180.json %RK%\K_D_cam_t180 6 10 || goto :failed
if not exist "%RK%\K_D_cam_t180_cont\best_genome.txt" (
    echo.
    echo ================ control: the D champion alone, 450 more generations
    "%EVOLVE%" --config %K%\K_D_cam_t180.json --out %RK%\K_D_cam_t180_cont --seeds 6 --start-stage 3 --init-from %RK%\K_D_cam_t180\seed_5\best_genome.txt || goto :failed
)
for %%C in (L_D_k2 L_D_k5) do (
    call :seeds %L%\%%C.json %RL%\%%C 1 3 || goto :failed
)

echo.
echo Evaluation (100 analysis layouts, 60 s and 180 s)...
if not exist %RL%\L_eval mkdir %RL%\L_eval
for %%C in (L_D_noX L_D_rate005 L_D_rate02 L_D_sigma01 L_D_sigma04 L_D_k2 L_D_k5) do for %%S in (1 2 3 4 5) do for %%T in (60 180) do (
    if exist "%RL%\%%C\seed_%%S\best_genome.txt" if not exist "%RL%\L_eval\%%C_s%%S_t%%T.txt" (
        "%EVALUATE%" --config %L%\%%C.json --genome-file %RL%\%%C\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out %RL%\L_eval\%%C_s%%S_t%%T.csv > %RL%\L_eval\%%C_s%%S_t%%T.txt
    )
)
for %%S in (6 7 8 9 10) do for %%T in (60 180) do (
    if not exist "%RK%\K_eval\K_D_cam_t180_s%%S_t%%T.txt" (
        "%EVALUATE%" --config %K%\K_D_cam_t180.json --genome-file %RK%\K_D_cam_t180\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out %RK%\K_eval\K_D_cam_t180_s%%S_t%%T.csv > %RK%\K_eval\K_D_cam_t180_s%%S_t%%T.txt
    )
)
for %%T in (60 180) do if not exist "%RK%\K_eval\K_D_cam_t180_cont_s6_t%%T.txt" (
    "%EVALUATE%" --config %K%\K_D_cam_t180.json --genome-file %RK%\K_D_cam_t180_cont\best_genome.txt --layouts 700000-700099 --time %%T --out %RK%\K_eval\K_D_cam_t180_cont_s6_t%%T.csv > %RK%\K_eval\K_D_cam_t180_cont_s6_t%%T.txt
)
call :plots
echo.
echo All finished: %date% %time%
pause
exit /b 0

:seeds
rem %1 = configuration file, %2 = output folder, %3 %4 = first and last seed
for /l %%S in (%3,1,%4) do (
    if exist "%2\seed_%%S\best_genome.txt" (
        echo [already done] %2 seed %%S
    ) else (
        echo.
        echo ================ %2   seed %%S
        "%EVOLVE%" --config %1 --out %2\seed_%%S --seeds %%S || exit /b 1
    )
)
exit /b 0

:failed
echo.
echo The last run failed: the script stops here (the finished runs are kept).
pause
exit /b 1

:plots
where python >nul 2>nul || (echo Python not found: no figures. & exit /b 0)
echo Figures...
python tools\summarize_eval.py %RL%\L_eval --out %RL%\L_eval\summary.md
python tools\summarize_eval.py %RK%\K_eval --out %RK%\K_eval\summary.md
python tools\plot_compare.py %RK%\K_D_cam_t180 %RL%\L_D_noX --out %RL%\task3_crossover.png --labels X3_block_crossover_R1 X0_no_crossover
python tools\plot_compare.py %RL%\L_D_rate005 %RK%\K_D_cam_t180 %RL%\L_D_rate02 --out %RL%\task4_mutation_rate.png --labels rate_0.05 rate_0.1_reference rate_0.2
python tools\plot_compare.py %RL%\L_D_sigma01 %RK%\K_D_cam_t180 %RL%\L_D_sigma04 --out %RL%\task4_mutation_sigma.png --labels sigma_0.1 sigma_0.2_reference sigma_0.4
python tools\plot_compare.py %RL%\L_D_k2 %RK%\K_D_cam_t180 %RL%\L_D_k5 --out %RL%\task5_tournament_k.png --labels k_2 k_3_reference k_5
python tools\plot_compare.py %RK%\K_B_cam_t180 %RK%\K_C_cam_t180 %RK%\K_D_cam_t180 --out %RK%\K_t180_camera_BCD_D10seeds.png --labels B C D
exit /b 0
