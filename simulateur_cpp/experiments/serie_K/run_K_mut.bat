@echo off
rem ============================================================================
rem D with more exploration (mutation rate 0.2, sigma 0.4, tournament k = 2), with and without the camera.
rem   1. K_D_cam_t180_mut and K_D_nocam_t180_mut, seeds 1-5
rem   2. their mixed seed 6 (built from their 5 champions, stage 3), results\serie_K\<CONFIG>_mix
rem   3. evaluation on the same 100 layouts at 60 s and 180 s, summary, figures (compared with K_D_*_t180)
rem About 4 h. Can be stopped and started again: finished runs are skipped.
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
for %%C in (K_D_cam_t180_mut K_D_nocam_t180_mut) do for %%S in (1 2 3 4 5) do (
    if exist "results\serie_K\%%C\seed_%%S\best_genome.txt" (
        echo [already done] %%C seed %%S
    ) else (
        echo.
        echo ================ %%C   seed %%S
        "%EVOLVE%" --config experiments\serie_K\%%C.json --out results\serie_K\%%C\seed_%%S --seeds %%S || goto :failed
    )
)
for %%C in (K_D_cam_t180_mut K_D_nocam_t180_mut) do (
    if exist "results\serie_K\%%C_mix\best_genome.txt" (
        echo [already done] %%C_mix
    ) else (
        echo.
        echo ================ %%C   mixed seed 6
        "%EVOLVE%" --config experiments\serie_K\%%C.json --out results\serie_K\%%C_mix --seeds 6 --start-stage 3 --init-from results\serie_K\%%C\seed_1\best_genome.txt results\serie_K\%%C\seed_2\best_genome.txt results\serie_K\%%C\seed_3\best_genome.txt results\serie_K\%%C\seed_4\best_genome.txt results\serie_K\%%C\seed_5\best_genome.txt || goto :failed
    )
)
echo.
echo Evaluation (100 layouts, 60 s and 180 s)...
if not exist results\serie_K\K_eval mkdir results\serie_K\K_eval
for %%C in (K_D_cam_t180_mut K_D_nocam_t180_mut) do for %%T in (60 180) do (
    for %%S in (1 2 3 4 5) do if not exist "results\serie_K\K_eval\%%C_s%%S_t%%T.txt" (
        "%EVALUATE%" --config experiments\serie_K\%%C.json --genome-file results\serie_K\%%C\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out results\serie_K\K_eval\%%C_s%%S_t%%T.csv > results\serie_K\K_eval\%%C_s%%S_t%%T.txt
    )
    if not exist "results\serie_K\K_eval\%%C_mix_s6_t%%T.txt" (
        "%EVALUATE%" --config experiments\serie_K\%%C.json --genome-file results\serie_K\%%C_mix\best_genome.txt --layouts 700000-700099 --time %%T --out results\serie_K\K_eval\%%C_mix_s6_t%%T.csv > results\serie_K\K_eval\%%C_mix_s6_t%%T.txt
    )
)
where python >nul 2>nul && (
    python tools\summarize_eval.py results\serie_K\K_eval --out results\serie_K\K_eval\summary.md
    python tools\plot_compare.py results\serie_K\K_D_cam_t180 results\serie_K\K_D_cam_t180_mut results\serie_K\K_D_nocam_t180 results\serie_K\K_D_nocam_t180_mut --out results\serie_K\K_D_mutation.png --labels D_cam D_cam_more_mutation D_nocam D_nocam_more_mutation
)
echo.
echo All finished: %date% %time%
pause
exit /b 0

:failed
echo.
echo The last run failed: the script stops here (the finished runs are kept).
pause
exit /b 1
