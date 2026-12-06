@echo off
rem ============================================================================
rem SERIES P (morphological evolution): the final configuration M_D_cam_t180, but the shape of the pushing plate
rem evolves with the network (2 more genes: length 0-40 cm, bend 0-180 deg). Seeds 1-5 (same layouts as
rem M_D_cam_t180), then evaluation on the 100 analysis layouts at 60 s and 180 s, summary and figures:
rem   results\serie_P\fixed_vs_evolved_plate.png   validation curves, fixed plate vs evolved plate
rem   results\serie_P\plate_evolution.png          length and bend over the generations, final plates
rem About 2 to 3 h. Can be stopped and started again: finished runs are skipped.
rem ============================================================================
setlocal
cd /d "%~dp0.."
set EVOLVE=out\build\x64-release\evolve.exe
set EVALUATE=out\build\x64-release\evaluate.exe
set P=experiments\serie_P
set RP=results\serie_P
if not exist "%EVOLVE%" (
    echo %EVOLVE% not found: build the x64-Release configuration in Visual Studio first.
    pause
    exit /b 1
)
powershell -NoProfile -Command "$old = { param($exe, $skip) $s = (Get-ChildItem src -File | Where-Object { $skip -notcontains $_.Name } | Sort-Object LastWriteTime | Select-Object -Last 1).LastWriteTime; (Get-Item ('out\build\x64-release\' + $exe + '.exe')).LastWriteTime -lt $s }; if (& $old 'evolve' @('main_win32.cpp', 'evaluate_main.cpp')) { exit 1 }; if (& $old 'evaluate' @('main_win32.cpp', 'evolve_main.cpp')) { exit 1 }"
if errorlevel 1 (
    echo The exes are older than the sources in src: rebuild the x64-Release configuration in Visual Studio first.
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
echo Start: %date% %time%
for /l %%S in (1,1,5) do (
    if exist "%RP%\P_D_cam_t180_plate\seed_%%S\best_genome.txt" (
        echo [already done] P_D_cam_t180_plate seed %%S
    ) else (
        echo.
        echo ================ P_D_cam_t180_plate   seed %%S
        "%EVOLVE%" --config %P%\P_D_cam_t180_plate.json --out %RP%\P_D_cam_t180_plate\seed_%%S --seeds %%S || goto :failed
    )
)
echo.
echo Evaluation (100 analysis layouts, 60 s and 180 s)...
if not exist %RP%\P_eval mkdir %RP%\P_eval
for /l %%S in (1,1,5) do for %%T in (60 180) do (
    if not exist "%RP%\P_eval\P_D_cam_t180_plate_s%%S_t%%T.txt" (
        "%EVALUATE%" --config %P%\P_D_cam_t180_plate.json --genome-file %RP%\P_D_cam_t180_plate\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out %RP%\P_eval\P_D_cam_t180_plate_s%%S_t%%T.csv > %RP%\P_eval\P_D_cam_t180_plate_s%%S_t%%T.txt
    )
)
where python >nul 2>nul && (
    python tools\summarize_eval.py %RP%\P_eval --out %RP%\P_eval\summary.md
    python tools\plot_compare.py results\serie_M\M_D_cam_t180 %RP%\P_D_cam_t180_plate --out %RP%\fixed_vs_evolved_plate.png --labels fixed_plate evolved_plate
    python tools\plot_plate.py %RP%\P_D_cam_t180_plate --out %RP%\plate_evolution.png > %RP%\plate_table.md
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
