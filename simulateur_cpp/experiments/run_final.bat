@echo off
rem ============================================================================
rem FINAL CONFIGURATION M_D_cam_t180: the tuning evidence of tasks 3 to 5, on the final configuration
rem (the earlier sweeps of series L were made without the reverse penalty). About 10 h, by priority:
rem   1. Task 3  M_D_noX                    without crossover, seeds 1-5
rem   2. Task 4  M_D_sigma01, M_D_sigma04   mutation step, seeds 1-3
rem   3. Task 4  M_D_rate005, M_D_rate02    mutation rate, seeds 1-3
rem   4. Task 5  M_D_k2, M_D_k5             tournament size, seeds 1-3
rem   5. mix of the 5 best seeds of M_D_cam_t180 BY VALIDATION (8, 10, 1, 6, 9), stage 3, 450 generations
rem   6. Task 5  M_D_pop100                 100 individuals x 225 generations (same budget), seeds 1-3
rem   7. evaluation on the 100 analysis layouts at 60 s and 180 s, summary, figures
rem Can be stopped and started again: finished runs are skipped.
rem ============================================================================
setlocal
cd /d "%~dp0.."
set EVOLVE=out\build\x64-release\evolve.exe
set EVALUATE=out\build\x64-release\evaluate.exe
set M=experiments\serie_M
set RM=results\serie_M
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
call :seeds M_D_noX 1 5 || goto :failed
for %%C in (M_D_sigma01 M_D_sigma04 M_D_rate005 M_D_rate02 M_D_k2 M_D_k5) do (
    call :seeds %%C 1 3 || goto :failed
)
if not exist "%RM%\M_D_cam_t180_mixtop\best_genome.txt" (
    echo.
    echo ================ mix of the 5 best seeds of M_D_cam_t180 ^(by validation^)
    "%EVOLVE%" --config %M%\M_D_cam_t180.json --out %RM%\M_D_cam_t180_mixtop --seeds 11 --start-stage 3 --init-from %RM%\M_D_cam_t180\seed_8\best_genome.txt %RM%\M_D_cam_t180\seed_10\best_genome.txt %RM%\M_D_cam_t180\seed_1\best_genome.txt %RM%\M_D_cam_t180\seed_6\best_genome.txt %RM%\M_D_cam_t180\seed_9\best_genome.txt || goto :failed
)
call :seeds M_D_pop100 1 3 || goto :failed

echo.
echo Evaluation (100 analysis layouts, 60 s and 180 s)...
for %%C in (M_D_noX M_D_sigma01 M_D_sigma04 M_D_rate005 M_D_rate02 M_D_k2 M_D_k5 M_D_pop100) do for %%S in (1 2 3 4 5) do for %%T in (60 180) do (
    if exist "%RM%\%%C\seed_%%S\best_genome.txt" if not exist "%RM%\M_eval\%%C_s%%S_t%%T.txt" (
        "%EVALUATE%" --config %M%\%%C.json --genome-file %RM%\%%C\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out %RM%\M_eval\%%C_s%%S_t%%T.csv > %RM%\M_eval\%%C_s%%S_t%%T.txt
    )
)
for %%T in (60 180) do if not exist "%RM%\M_eval\M_D_cam_t180_mixtop_s11_t%%T.txt" (
    "%EVALUATE%" --config %M%\M_D_cam_t180.json --genome-file %RM%\M_D_cam_t180_mixtop\best_genome.txt --layouts 700000-700099 --time %%T --out %RM%\M_eval\M_D_cam_t180_mixtop_s11_t%%T.csv > %RM%\M_eval\M_D_cam_t180_mixtop_s11_t%%T.txt
)
where python >nul 2>nul && (
    python tools\summarize_eval.py %RM%\M_eval --out %RM%\M_eval\summary.md
    python tools\plot_compare.py %RM%\M_D_cam_t180 %RM%\M_D_noX --out %RM%\final_task3_crossover.png --labels X3_block_crossover_R1 X0_no_crossover
    python tools\plot_compare.py %RM%\M_D_sigma01 %RM%\M_D_cam_t180 %RM%\M_D_sigma04 --out %RM%\final_task4_sigma.png --labels sigma_0.1 sigma_0.2_final sigma_0.4
    python tools\plot_compare.py %RM%\M_D_rate005 %RM%\M_D_cam_t180 %RM%\M_D_rate02 --out %RM%\final_task4_rate.png --labels rate_0.05 rate_0.1_final rate_0.2
    python tools\plot_compare.py %RM%\M_D_k2 %RM%\M_D_cam_t180 %RM%\M_D_k5 --out %RM%\final_task5_tournament.png --labels k_2 k_3_final k_5
    python tools\plot_compare.py %RM%\M_D_cam_t180 %RM%\M_D_pop100 --out %RM%\final_task5_population.png --labels pop_50_x_450_final pop_100_x_225
)
echo.
echo All finished: %date% %time%
pause
exit /b 0

:seeds
rem %1 = configuration name (experiments\serie_M\%1.json), %2 %3 = first and last seed
for /l %%S in (%2,1,%3) do (
    if exist "%RM%\%1\seed_%%S\best_genome.txt" (
        echo [already done] %1 seed %%S
    ) else (
        echo.
        echo ================ %1   seed %%S
        "%EVOLVE%" --config %M%\%1.json --out %RM%\%1\seed_%%S --seeds %%S || exit /b 1
    )
)
exit /b 0

:failed
echo.
echo The last run failed: the script stops here (the finished runs are kept).
pause
exit /b 1
