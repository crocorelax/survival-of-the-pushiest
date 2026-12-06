@echo off
rem ============================================================================
rem SERIES Q + N2: the plate evolved by the best seed of series P (seed 4: 16.3 cm, bent 35.5 deg, almost flat),
rem now FIXED, on the same layouts as series M (layout_footprint):
rem   1. Q_D_cam_t180_plate4   the final configuration (architecture D) with that plate, seeds 1-10   ~4 h
rem   2. its mix of the 5 best seeds (by validation), as M_D_cam_t180_mixtop                         ~25 min
rem   3. N2_NEAT_cam_t180_plate4   NEAT tuned for NEAT: 150 individuals x 750 generations, rarer structural
rem      mutations, 10 species; same plate, seeds 1-5                                                 ~8-10 h
rem   4. evaluation on the 100 analysis layouts at 60 s and 180 s, summaries and figures:
rem      results\serie_Q\manual_vs_evolved_plate.png   10 seeds hand-designed plate (M) vs 10 seeds evolved plate (Q)
rem      results\serie_N\D_vs_NEAT2.png                 fixed architecture D vs tuned NEAT (same plate)
rem      results\serie_N\neat2_structure.png            species, hidden nodes, connections
rem Can be stopped and started again: finished runs are skipped (stop after step 2 if time is short).
rem ============================================================================
setlocal
cd /d "%~dp0.."
set EVOLVE=out\build\x64-release\evolve.exe
set EVALUATE=out\build\x64-release\evaluate.exe
set Q=experiments\serie_Q
set RQ=results\serie_Q
set N=experiments\serie_N
set RN=results\serie_N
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
call :seeds %Q%\Q_D_cam_t180_plate4.json %RQ%\Q_D_cam_t180_plate4 1 10 || goto :failed
if not exist "%RQ%\Q_D_cam_t180_plate4_mixtop\best_genome.txt" (
    echo.
    echo ================ Q_D_cam_t180_plate4   mix of the 5 best seeds ^(by validation^)
    "%EVOLVE%" --config %Q%\Q_D_cam_t180_plate4.json --out %RQ%\Q_D_cam_t180_plate4_mixtop --seeds 11 --start-stage 3 --init-from-top 5 %RQ%\Q_D_cam_t180_plate4 || goto :failed
)
call :seeds %N%\N2_NEAT_cam_t180_plate4.json %RN%\N2_NEAT_cam_t180_plate4 1 5 || goto :failed

echo.
echo Evaluation (100 analysis layouts, 60 s and 180 s)...
if not exist %RQ%\Q_eval mkdir %RQ%\Q_eval
if not exist %RN%\N_eval mkdir %RN%\N_eval
for /l %%S in (1,1,10) do for %%T in (60 180) do (
    if not exist "%RQ%\Q_eval\Q_D_cam_t180_plate4_s%%S_t%%T.txt" (
        "%EVALUATE%" --config %Q%\Q_D_cam_t180_plate4.json --genome-file %RQ%\Q_D_cam_t180_plate4\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out %RQ%\Q_eval\Q_D_cam_t180_plate4_s%%S_t%%T.csv > %RQ%\Q_eval\Q_D_cam_t180_plate4_s%%S_t%%T.txt
    )
)
for %%T in (60 180) do if not exist "%RQ%\Q_eval\Q_D_cam_t180_plate4_mixtop_s11_t%%T.txt" (
    "%EVALUATE%" --config %Q%\Q_D_cam_t180_plate4.json --genome-file %RQ%\Q_D_cam_t180_plate4_mixtop\best_genome.txt --layouts 700000-700099 --time %%T --out %RQ%\Q_eval\Q_D_cam_t180_plate4_mixtop_s11_t%%T.csv > %RQ%\Q_eval\Q_D_cam_t180_plate4_mixtop_s11_t%%T.txt
)
for /l %%S in (1,1,5) do for %%T in (60 180) do (
    if not exist "%RN%\N_eval\N2_NEAT_cam_t180_plate4_s%%S_t%%T.txt" (
        "%EVALUATE%" --config %N%\N2_NEAT_cam_t180_plate4.json --genome-file %RN%\N2_NEAT_cam_t180_plate4\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out %RN%\N_eval\N2_NEAT_cam_t180_plate4_s%%S_t%%T.csv > %RN%\N_eval\N2_NEAT_cam_t180_plate4_s%%S_t%%T.txt
    )
)
where python >nul 2>nul && (
    python tools\summarize_eval.py %RQ%\Q_eval --out %RQ%\Q_eval\summary.md
    python tools\summarize_eval.py %RN%\N_eval --out %RN%\N_eval\summary.md
    python tools\plot_compare.py results\serie_M\M_D_cam_t180 %RQ%\Q_D_cam_t180_plate4 --out %RQ%\manual_vs_evolved_plate.png --labels hand_designed_plate evolved_plate_seed4
    python tools\plot_compare.py %RQ%\Q_D_cam_t180_plate4 %RN%\N2_NEAT_cam_t180_plate4 --out %RN%\D_vs_NEAT2.png --labels fixed_architecture_D NEAT_150x750
    python tools\plot_neat.py %RN%\N2_NEAT_cam_t180_plate4 --out %RN%\neat2_structure.png > %RN%\neat2_table.md
)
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
