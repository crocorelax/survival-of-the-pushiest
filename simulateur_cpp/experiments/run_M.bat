@echo off
rem ============================================================================
rem SERIES M: fitness penalty for reversing MORE than driving forwards (ea key w_reverse = 0.5, wheel odometry).
rem Everything else as series K (camera, 8 "unlimited" IR, physics 2, 180-s episodes). In order of priority:
rem   1. M_D_cam_t180 seeds 1-10   (to compare with the 10 seeds of K_D_cam_t180)   ~3 h
rem   2. its mixed seed 6 (results\serie_M\M_D_cam_t180_mix)                         ~20 min
rem   3. M_B_cam_t180 and M_C_cam_t180, seeds 1-5                                     ~3 h
rem   4. evaluation on the 100 analysis layouts at 60 s and 180 s, summary, figures
rem Can be stopped and started again: finished runs are skipped (stop after step 2 if time is short).
rem ============================================================================
setlocal
cd /d "%~dp0.."
set EVOLVE=out\build\x64-release\evolve.exe
set EVALUATE=out\build\x64-release\evaluate.exe
set M=experiments\serie_M
set RM=results\serie_M
set RK=results\serie_K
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
for %%T in (sim_tests controller_tests fitness_tests ea_tests) do (
    out\build\x64-release\%%T.exe >nul 2>nul || (
        echo %%T fails: run it in Visual Studio to see which test.
        pause
        exit /b 1
    )
)
echo Start: %date% %time%
if not exist %RM% mkdir %RM%
call :seeds %M%\M_D_cam_t180.json %RM%\M_D_cam_t180 1 10 || goto :failed
if not exist "%RM%\M_D_cam_t180_mix\best_genome.txt" (
    echo.
    echo ================ M_D_cam_t180   mixed seed 6
    "%EVOLVE%" --config %M%\M_D_cam_t180.json --out %RM%\M_D_cam_t180_mix --seeds 6 --start-stage 3 --init-from %RM%\M_D_cam_t180\seed_1\best_genome.txt %RM%\M_D_cam_t180\seed_2\best_genome.txt %RM%\M_D_cam_t180\seed_3\best_genome.txt %RM%\M_D_cam_t180\seed_4\best_genome.txt %RM%\M_D_cam_t180\seed_5\best_genome.txt || goto :failed
)
call :seeds %M%\M_B_cam_t180.json %RM%\M_B_cam_t180 1 5 || goto :failed
call :seeds %M%\M_C_cam_t180.json %RM%\M_C_cam_t180 1 5 || goto :failed
echo.
echo Evaluation (100 analysis layouts, 60 s and 180 s)...
if not exist %RM%\M_eval mkdir %RM%\M_eval
for %%C in (M_D_cam_t180 M_B_cam_t180 M_C_cam_t180) do for /l %%S in (1,1,10) do for %%T in (60 180) do (
    if exist "%RM%\%%C\seed_%%S\best_genome.txt" if not exist "%RM%\M_eval\%%C_s%%S_t%%T.txt" (
        "%EVALUATE%" --config %M%\%%C.json --genome-file %RM%\%%C\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out %RM%\M_eval\%%C_s%%S_t%%T.csv > %RM%\M_eval\%%C_s%%S_t%%T.txt
    )
)
for %%T in (60 180) do if exist "%RM%\M_D_cam_t180_mix\best_genome.txt" if not exist "%RM%\M_eval\M_D_cam_t180_mix_s6_t%%T.txt" (
    "%EVALUATE%" --config %M%\M_D_cam_t180.json --genome-file %RM%\M_D_cam_t180_mix\best_genome.txt --layouts 700000-700099 --time %%T --out %RM%\M_eval\M_D_cam_t180_mix_s6_t%%T.csv > %RM%\M_eval\M_D_cam_t180_mix_s6_t%%T.txt
)
where python >nul 2>nul && (
    python tools\summarize_eval.py %RM%\M_eval --out %RM%\M_eval\summary.md
    python tools\plot_compare.py %RK%\K_D_cam_t180 %RM%\M_D_cam_t180 --out %RM%\D_backward_fix.png --labels K_no_penalty M_reverse_penalty
    python tools\plot_compare.py %RM%\M_B_cam_t180 %RM%\M_C_cam_t180 %RM%\M_D_cam_t180 --out %RM%\M_camera_BCD.png --labels B C D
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
