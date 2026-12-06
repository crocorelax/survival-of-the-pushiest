@echo off
rem ============================================================================
rem Series K: 8 trainings with the new reading of the task sheet (8 "unlimited" IR distance sensors,
rem 2.83 m) and physics 2. 5 seeds each, then evaluation of every final robot on 100 layouts
rem (700000-700099) at 60 s and 180 s, then the figures.
rem
rem   K_B_cam_t60     K_B_nocam_t60        (architecture B, 60-s episodes)
rem   K_B_cam_t180    K_B_nocam_t180       (architecture B, 180-s episodes)
rem   K_C_cam_t180    K_C_nocam_t180       (architecture C, Elman)
rem   K_D_cam_t180    K_D_nocam_t180       (architecture D, Jordan + 2 memory nodes)
rem
rem About 15 h in total. Can be stopped (Ctrl+C) and started again: finished seeds are skipped.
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
rem evolve.exe / evaluate.exe older than the sources they are built from would run the old code without any
rem error: stop and ask for a rebuild (the app main_win32.cpp and the other tool are not part of them).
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
for %%C in (K_B_cam_t60 K_B_nocam_t60 K_B_cam_t180 K_B_nocam_t180 K_C_cam_t180 K_C_nocam_t180 K_D_cam_t180 K_D_nocam_t180) do (
    call :run %%C || goto :failed
)
echo.
echo Evaluation of the final robots (100 layouts, 60 s and 180 s)...
if not exist results\serie_K\K_eval mkdir results\serie_K\K_eval
for %%C in (K_B_cam_t60 K_B_nocam_t60 K_B_cam_t180 K_B_nocam_t180 K_C_cam_t180 K_C_nocam_t180 K_D_cam_t180 K_D_nocam_t180) do for %%S in (1 2 3 4 5) do for %%T in (60 180) do (
    if not exist "results\serie_K\K_eval\%%C_s%%S_t%%T.txt" (
        "%EVALUATE%" --config experiments\serie_K\%%C.json --genome-file results\serie_K\%%C\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out results\serie_K\K_eval\%%C_s%%S_t%%T.csv > results\serie_K\K_eval\%%C_s%%S_t%%T.txt
    )
)
echo.
echo All finished: %date% %time%
call :plots
pause
exit /b 0

:run
rem %1 = configuration; one seed at a time, so that an interrupted condition restarts at the right seed
for %%S in (1 2 3 4 5) do (
    if exist "results\serie_K\%1\seed_%%S\best_genome.txt" (
        echo [already done] %1 seed %%S
    ) else (
        echo.
        echo ================ %1   seed %%S   ^(%time%^)
        "%EVOLVE%" --config experiments\serie_K\%1.json --out results\serie_K\%1\seed_%%S --seeds %%S || exit /b 1
    )
)
exit /b 0

:failed
echo.
echo The last run failed: the script stops here (the finished seeds are kept).
pause
exit /b 1

:plots
where python >nul 2>nul || (echo Python not found: no figures. & exit /b 0)
python -c "import matplotlib" >nul 2>nul || (echo matplotlib missing: python -m pip install matplotlib numpy & exit /b 0)
echo Figures...
python tools\plot_compare.py results\serie_K\K_B_cam_t60 results\serie_K\K_B_nocam_t60 --out results\serie_K\K_B_t60_camera.png --labels B_camera B_no_camera
python tools\plot_compare.py results\serie_K\K_B_cam_t180 results\serie_K\K_C_cam_t180 results\serie_K\K_D_cam_t180 --out results\serie_K\K_t180_camera_BCD.png --labels B C D
python tools\plot_compare.py results\serie_K\K_B_nocam_t180 results\serie_K\K_C_nocam_t180 results\serie_K\K_D_nocam_t180 --out results\serie_K\K_t180_no_camera_BCD.png --labels B C D
python tools\plot_compare.py results\serie_K\K_B_cam_t180 results\serie_K\K_B_nocam_t180 results\serie_K\K_C_cam_t180 results\serie_K\K_C_nocam_t180 results\serie_K\K_D_cam_t180 results\serie_K\K_D_nocam_t180 --out results\serie_K\K_t180_all.png --labels B_cam B_nocam C_cam C_nocam D_cam D_nocam
python tools\summarize_eval.py results\serie_K\K_eval --out results\serie_K\K_eval\summary.md
exit /b 0
