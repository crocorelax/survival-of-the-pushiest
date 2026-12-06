@echo off
rem ============================================================================
rem Series K, "mixed" seed 6: for each of the 8 configurations, one more run (seed 6) whose initial population
rem is built from the 5 champions of that configuration (seeds 1-5): the 5 champions themselves, mutated copies
rem and children of two different champions (evolve --init-from, ea_tools.cpp seed_population). It starts in
rem stage 3 (the champions already explore and find buckets). Results in results\serie_K\<CONFIG>_mix (kept apart from
rem the 5 independent seeds, so that the statistics of run_K stay those of 5 independent runs).
rem Then evaluation on the same 100 layouts at 60 s and 180 s (results\serie_K\K_eval\<CONFIG>_mix_s6_t*.csv).
rem About 2 to 3 h. Can be stopped and started again: finished runs are skipped.
rem ============================================================================
setlocal
cd /d "%~dp0..\.."
set EVOLVE=out\build\x64-release\evolve.exe
set EVALUATE=out\build\x64-release\evaluate.exe
if not exist "%EVOLVE%" (
    echo %EVOLVE% not found: build the x64-Release configuration in Visual Studio first.
    pause
    exit /b 1
)
echo Start: %date% %time%
for %%C in (K_B_cam_t60 K_B_nocam_t60 K_B_cam_t180 K_B_nocam_t180 K_C_cam_t180 K_C_nocam_t180 K_D_cam_t180 K_D_nocam_t180) do (
    call :mix %%C || goto :failed
)
echo.
echo Evaluation (100 layouts, 60 s and 180 s)...
if not exist results\serie_K\K_eval mkdir results\serie_K\K_eval
for %%C in (K_B_cam_t60 K_B_nocam_t60 K_B_cam_t180 K_B_nocam_t180 K_C_cam_t180 K_C_nocam_t180 K_D_cam_t180 K_D_nocam_t180) do for %%T in (60 180) do (
    if not exist "results\serie_K\K_eval\%%C_mix_s6_t%%T.txt" (
        "%EVALUATE%" --config experiments\serie_K\%%C.json --genome-file results\serie_K\%%C_mix\best_genome.txt --layouts 700000-700099 --time %%T --out results\serie_K\K_eval\%%C_mix_s6_t%%T.csv > results\serie_K\K_eval\%%C_mix_s6_t%%T.txt
    )
)
where python >nul 2>nul && python tools\summarize_eval.py results\serie_K\K_eval --out results\serie_K\K_eval\summary.md
echo.
echo All finished: %date% %time%
pause
exit /b 0

:mix
rem %1 = configuration
if exist "results\serie_K\%1_mix\best_genome.txt" (
    echo [already done] %1_mix
    exit /b 0
)
for %%S in (1 2 3 4 5) do if not exist "results\serie_K\%1\seed_%%S\best_genome.txt" (
    echo %1 seed %%S is missing: run run_K.bat first.
    exit /b 1
)
echo.
echo ================ %1   mixed seed 6   ^(%time%^)
"%EVOLVE%" --config experiments\serie_K\%1.json --out results\serie_K\%1_mix --seeds 6 --start-stage 3 --init-from results\serie_K\%1\seed_1\best_genome.txt results\serie_K\%1\seed_2\best_genome.txt results\serie_K\%1\seed_3\best_genome.txt results\serie_K\%1\seed_4\best_genome.txt results\serie_K\%1\seed_5\best_genome.txt
exit /b %errorlevel%

:failed
echo.
echo The last run failed: the script stops here (the finished runs are kept).
pause
exit /b 1
