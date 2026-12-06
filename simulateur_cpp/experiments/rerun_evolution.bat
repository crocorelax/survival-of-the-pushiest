@echo off
rem ============================================================================
rem RE-RUN THE FINAL EVOLUTION FROM SCRATCH (required by the task sheet). About 20 h on our PC.
rem Writes to results\rerun\ and never touches the results of the report.
rem   1. the final configuration experiments\serie_M\M_D_cam_t180.json, seeds 1-10   (~19 h)
rem   2. the final robot: a population started from the 5 best of those seeds by validation, stage 3, seed 11
rem   3. evaluation of all of them on the 100 analysis layouts at 180 s, and a comparison with the report
rem Expected: a median over the 10 seeds within the spread of the report (53.4-63.0 %, median 55.5 %).
rem Same seeds give the same runs on the same platform; Linux and Windows builds differ slightly (floating point).
rem Can be stopped and started again: finished runs are skipped.
rem ============================================================================
setlocal
cd /d "%~dp0.."
set EVOLVE=out\build\x64-release\evolve.exe
set EVALUATE=out\build\x64-release\evaluate.exe
set C=experiments\serie_M\M_D_cam_t180.json
set R=results\rerun
if not exist "%EVOLVE%" (
    echo %EVOLVE% not found: build the x64-Release configuration in Visual Studio first.
    pause
    exit /b 1
)
for %%T in (sim_tests controller_tests fitness_tests ea_tests neat_tests) do (
    out\build\x64-release\%%T.exe >nul 2>nul || (
        echo %%T fails: run it in Visual Studio to see which test.
        pause
        exit /b 1
    )
)
if not exist %R%\eval mkdir %R%\eval
echo Start: %date% %time%
for /l %%S in (1,1,10) do (
    if not exist "%R%\M_D_cam_t180\seed_%%S\best_genome.txt" (
        echo ================ seed %%S
        "%EVOLVE%" --config %C% --out %R%\M_D_cam_t180\seed_%%S --seeds %%S || goto :failed
    )
)
if not exist "%R%\M_D_cam_t180_mixtop\best_genome.txt" (
    echo ================ final robot: mix of the 5 best seeds by validation
    "%EVOLVE%" --config %C% --out %R%\M_D_cam_t180_mixtop --seeds 11 --start-stage 3 --init-from-top 5 %R%\M_D_cam_t180 || goto :failed
)
for /l %%S in (1,1,10) do if not exist "%R%\eval\M_D_cam_t180_s%%S_t180.txt" (
    "%EVALUATE%" --config %C% --genome-file %R%\M_D_cam_t180\seed_%%S\best_genome.txt --layouts 700000-700099 --time 180 --out %R%\eval\M_D_cam_t180_s%%S_t180.csv > %R%\eval\M_D_cam_t180_s%%S_t180.txt
)
if not exist "%R%\eval\M_D_cam_t180_mixtop_s11_t180.txt" (
    "%EVALUATE%" --config %C% --genome-file %R%\M_D_cam_t180_mixtop\best_genome.txt --layouts 700000-700099 --time 180 --out %R%\eval\M_D_cam_t180_mixtop_s11_t180.csv > %R%\eval\M_D_cam_t180_mixtop_s11_t180.txt
)
python tools\summarize_eval.py %R%\eval --out %R%\eval\summary.md
python tools\plot_compare.py results\serie_M\M_D_cam_t180 %R%\M_D_cam_t180 --out %R%\report_vs_rerun.png --labels report rerun
echo.
echo All finished: %date% %time%   Compare %R%\eval\summary.md with results\serie_M\M_eval\summary.md
pause
exit /b 0
:failed
echo A run failed.
pause
exit /b 1
