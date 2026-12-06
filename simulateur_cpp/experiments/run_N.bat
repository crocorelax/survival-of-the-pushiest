@echo off
rem ============================================================================
rem SERIES N (NEAT, optional extension): the final configuration (camera, 8 "unlimited" IR, physics 2, 180-s
rem episodes, fitness v2 with the reverse penalty, 50 individuals x 450 generations) but the STRUCTURE of the
rem network evolves too (src/neat.cpp). Seeds 1-5, then evaluation on the 100 analysis layouts at 60 s and 180 s,
rem summary and figures:
rem   results\serie_N\fixed_D_vs_NEAT.png    validation curves: fixed architecture D vs NEAT
rem   results\serie_N\neat_structure.png     species, hidden nodes and connections over the generations
rem About 2 to 3 h. Can be stopped and started again: finished runs are skipped.
rem ============================================================================
setlocal
cd /d "%~dp0.."
set EVOLVE=out\build\x64-release\evolve.exe
set EVALUATE=out\build\x64-release\evaluate.exe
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
for /l %%S in (1,1,5) do (
    if exist "%RN%\N_NEAT_cam_t180\seed_%%S\best_genome.txt" (
        echo [already done] N_NEAT_cam_t180 seed %%S
    ) else (
        echo.
        echo ================ N_NEAT_cam_t180   seed %%S
        "%EVOLVE%" --config %N%\N_NEAT_cam_t180.json --out %RN%\N_NEAT_cam_t180\seed_%%S --seeds %%S || goto :failed
    )
)
echo.
echo Evaluation (100 analysis layouts, 60 s and 180 s)...
if not exist %RN%\N_eval mkdir %RN%\N_eval
for /l %%S in (1,1,5) do for %%T in (60 180) do (
    if not exist "%RN%\N_eval\N_NEAT_cam_t180_s%%S_t%%T.txt" (
        "%EVALUATE%" --config %N%\N_NEAT_cam_t180.json --genome-file %RN%\N_NEAT_cam_t180\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out %RN%\N_eval\N_NEAT_cam_t180_s%%S_t%%T.csv > %RN%\N_eval\N_NEAT_cam_t180_s%%S_t%%T.txt
    )
)
where python >nul 2>nul && (
    python tools\summarize_eval.py %RN%\N_eval --out %RN%\N_eval\summary.md
    python tools\plot_compare.py results\serie_M\M_D_cam_t180 %RN%\N_NEAT_cam_t180 --out %RN%\fixed_D_vs_NEAT.png --labels fixed_architecture_D NEAT
    python tools\plot_neat.py %RN%\N_NEAT_cam_t180 --out %RN%\neat_structure.png > %RN%\neat_table.md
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
