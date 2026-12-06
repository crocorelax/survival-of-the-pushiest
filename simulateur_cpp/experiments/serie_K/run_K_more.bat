@echo off
rem ============================================================================
rem Series K, more runs (about 5 h; can be stopped and started again, finished runs are skipped):
rem  1. CONTROL of the mixed seed: the D champion (K_D_cam_t180 seed 5) ALONE continues for 450 generations
rem     (seed 6, stage 3), results\serie_K\K_D_cam_t180_cont. Same budget as K_D_cam_t180_mix, but no other champion:
rem     if the mix still does better, the gain comes from combining the champions, not from more generations.
rem  2. Seeds 6-10 of K_D_cam_t180, K_C_cam_t180, K_B_cam_t180 (10 independent seeds per architecture).
rem  3. Evaluation of the new robots on the same 100 layouts at 60 s and 180 s, summary and figures.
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
if not exist "results\serie_K\K_D_cam_t180_cont\best_genome.txt" (
    echo.
    echo ================ control: D champion alone, 450 more generations
    "%EVOLVE%" --config experiments\serie_K\K_D_cam_t180.json --out results\serie_K\K_D_cam_t180_cont --seeds 6 --start-stage 3 --init-from results\serie_K\K_D_cam_t180\seed_5\best_genome.txt || goto :failed
) else echo [already done] K_D_cam_t180_cont
for %%C in (K_D_cam_t180 K_C_cam_t180 K_B_cam_t180) do for %%S in (6 7 8 9 10) do (
    if exist "results\serie_K\%%C\seed_%%S\best_genome.txt" (
        echo [already done] %%C seed %%S
    ) else (
        echo.
        echo ================ %%C   seed %%S
        "%EVOLVE%" --config experiments\serie_K\%%C.json --out results\serie_K\%%C\seed_%%S --seeds %%S || goto :failed
    )
)
echo.
echo Evaluation (100 layouts, 60 s and 180 s)...
for %%T in (60 180) do if not exist "results\serie_K\K_eval\K_D_cam_t180_cont_s6_t%%T.txt" (
    "%EVALUATE%" --config experiments\serie_K\K_D_cam_t180.json --genome-file results\serie_K\K_D_cam_t180_cont\best_genome.txt --layouts 700000-700099 --time %%T --out results\serie_K\K_eval\K_D_cam_t180_cont_s6_t%%T.csv > results\serie_K\K_eval\K_D_cam_t180_cont_s6_t%%T.txt
)
for %%C in (K_D_cam_t180 K_C_cam_t180 K_B_cam_t180) do for %%S in (6 7 8 9 10) do for %%T in (60 180) do (
    if not exist "results\serie_K\K_eval\%%C_s%%S_t%%T.txt" (
        "%EVALUATE%" --config experiments\serie_K\%%C.json --genome-file results\serie_K\%%C\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out results\serie_K\K_eval\%%C_s%%S_t%%T.csv > results\serie_K\K_eval\%%C_s%%S_t%%T.txt
    )
)
where python >nul 2>nul && (
    python tools\summarize_eval.py results\serie_K\K_eval --out results\serie_K\K_eval\summary.md
    python tools\plot_compare.py results\serie_K\K_B_cam_t180 results\serie_K\K_C_cam_t180 results\serie_K\K_D_cam_t180 --out results\serie_K\K_t180_camera_BCD_10seeds.png --labels B C D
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
