@echo off
rem ==========================================================================================
rem  Runs every experiment of Task 3 (5 seeds each), then makes the figures.
rem
rem  Double-click it, or from the simulateur_cpp folder:   experiments\archive\physique1\run_all.bat
rem  Needs the x64-Release build (Visual Studio: configuration x64-Release, Build All).
rem
rem  A condition already finished (results\archive\physique1\<name>\seed_5\best_genome.txt exists) is skipped:
rem  you can stop the script (Ctrl+C) and start it again later, it continues where it stopped.
rem  To run a condition again, delete its folder in results\archive\physique1\.
rem
rem  Written with an AI assistant (declare it in the report).
rem ==========================================================================================
setlocal
cd /d "%~dp0..\..\.."
set EVOLVE=out\build\x64-release\evolve.exe
if not exist "%EVOLVE%" (
    echo %EVOLVE% not found: build the x64-Release configuration in Visual Studio first.
    pause
    exit /b 1
)
rem An exe older than the sources would run the new configurations with the old code, without any error
rem (e.g. a 12-IR configuration read by an 11-input network): stop and ask for a rebuild.
powershell -NoProfile -Command "$old = { param($exe, $skip) $s = (Get-ChildItem src -File | Where-Object { $skip -notcontains $_.Name } | Sort-Object LastWriteTime | Select-Object -Last 1).LastWriteTime; (Get-Item ('out\build\x64-release\' + $exe + '.exe')).LastWriteTime -lt $s }; if (& $old 'evolve' @('main_win32.cpp', 'evaluate_main.cpp')) { exit 1 }; if (& $old 'evaluate' @('main_win32.cpp', 'evolve_main.cpp')) { exit 1 }"
if errorlevel 1 (
    echo The exes are older than the sources in src: rebuild the x64-Release configuration in Visual Studio first.
    pause
    exit /b 1
)
rem The tests must pass first: a run with an unfinished or outdated fitness would look normal but be wrong.
for %%T in (fitness_tests ea_tests) do (
    out\build\x64-release\%%T.exe >nul 2>nul || (
        echo %%T fails: run it in Visual Studio to see which test, fix the code, then start again.
        pause
        exit /b 1
    )
)
echo Start: %date% %time%

rem ---- E1: selection (no crossover), architectures A, B, C
rem ---- E2: crossover X1, X2, X3 in B, with both selections (X0 = E1)
rem ---- E4: architecture C, rule R2 or not        E5: architecture A with crossover
rem ---- F2: fitness v2 (section 3.10), tournament + block crossover R1/R2, architectures A, B, C
rem      E1 to E5 were run with fitness v1: once fitness.cpp is v2, do not delete their results
rem      (a new run of them would use fitness v2).
rem ---- G: as F2, with long-range narrow-beam front IR sensors (+-35 deg, 2 m, beam +-1 deg)
for %%C in (
    F2_A F2_B F2_C
    G_A G_B G_C
    E1_truncation E1_tournament
    E1A_truncation E1A_tournament
    E1C_truncation E1C_tournament
    E2_tournament_uniform_gene E2_tournament_uniform_block E2_tournament_block_wheels_together
    E2_truncation_uniform_gene E2_truncation_uniform_block E2_truncation_block_wheels_together
    E4_C_without_R2 E4_C_with_R2
    E5_A_uniform_gene
) do (
    call :run %%C 1-5 5 || goto :failed
)
rem ---- H: as G, 450 generations (x3), 10 seeds        I: island model (5 islands of 50), 5 seeds
rem      One run of I_B costs as much as 5 runs of H_B. Longest part: start it in the evening.
call :run H_B 1-10 10 || goto :failed
call :run I_B 1-5 5 || goto :failed
call :run H_A 1-10 10 || goto :failed
call :run H_C 1-10 10 || goto :failed
rem ---- I50: island model with a migration every 50 generations only (islands stay separate longer)
call :run I50_B 1-5 5 || goto :failed
rem ---- ablation: I50_B without the bucket camera (it always reads 0)
call :run I50_B_nocam 1-5 5 || goto :failed
rem ---- J: no camera input at all, but 4 more long-range front IR (+-5, +-20 deg): 14 inputs, 155 genes.
rem      Physics 1 (seeds 2-4 were run by hand); not run again here: physics 2 below replaces it.
rem call :run J_B_nocam_ir12 1-5 5 || goto :failed
rem ---- PHYSICS 2 (contact_max_move 0.002: no more "teleports" at the ends of the walls, see sim.hpp)
rem      The robots evolved with physics 1 used the bug (it kept them inside at the gaps): evolve again.
call :run I50_B_phys2 1-5 5 || goto :failed
call :run J_B_nocam_ir12_phys2 1-5 5 || goto :failed
call :run I50_B_nocam_phys2 1-5 5 || goto :failed
rem ---- genetic families: seed 1 of H_B and I_B run again, writing every genome every 5 generations
rem      (same seed, same code: the runs are identical to results\archive\physique1\H_B\seed_1 and results\archive\physique1\I_B\seed_1)
if not exist "results\archive\physique1\H_B_genomes\best_genome.txt" (
    "%EVOLVE%" --config experiments\archive\physique1\H_B.json --out results\archive\physique1\H_B_genomes --seeds 1 --log-genomes 5 || goto :failed
)
if not exist "results\archive\physique1\I_B_genomes\best_genome.txt" (
    "%EVOLVE%" --config experiments\archive\physique1\I_B.json --out results\archive\physique1\I_B_genomes --seeds 1 --log-genomes 5 || goto :failed
)
rem ---- evaluation of the final robots on 100 layouts (seeds 700000-700099), at 60 s and 180 s
if not exist results\archive\physique1\eval_duree mkdir results\archive\physique1\eval_duree
for %%C in (I50_B I50_B_nocam I50_B_phys2 J_B_nocam_ir12_phys2 I50_B_nocam_phys2) do for %%S in (1 2 3 4 5) do for %%T in (60 180) do (
    if not exist "results\archive\physique1\eval_duree\%%C_s%%S_t%%T.txt" (
        out\build\x64-release\evaluate.exe --config experiments\archive\physique1\%%C.json --genome-file results\archive\physique1\%%C\seed_%%S\best_genome.txt --layouts 700000-700099 --time %%T --out results\archive\physique1\eval_duree\%%C_s%%S_t%%T.csv > results\archive\physique1\eval_duree\%%C_s%%S_t%%T.txt
    )
)
echo.
echo All runs finished: %date% %time%
call :plots
pause
exit /b 0

:run
rem   %1 = condition, %2 = seeds (e.g. 1-10), %3 = last seed (to know if the condition is finished)
if exist "results\archive\physique1\%1\seed_%3\best_genome.txt" (
    echo [already done] %1
    exit /b 0
)
echo.
echo ================ %1   seeds %2   (%time%)
"%EVOLVE%" --config experiments\archive\physique1\%1.json --out results\archive\physique1\%1 --seeds %2
exit /b %errorlevel%

:failed
echo.
echo The last run failed: the script stops here (the finished conditions are kept).
pause
exit /b 1

:plots
where python >nul 2>nul || (echo Python not found: no figures. & exit /b 0)
python -c "import matplotlib" >nul 2>nul || (echo matplotlib missing, install it with:  python -m pip install matplotlib numpy & exit /b 0)
echo.
echo Figures...
python tools\plot_compare.py results\archive\physique1\E1A_truncation results\archive\physique1\E1A_tournament results\archive\physique1\E1_truncation results\archive\physique1\E1_tournament results\archive\physique1\E1C_truncation results\archive\physique1\E1C_tournament --out results\archive\physique1\E1_ABC.png --labels A_truncation A_tournament B_truncation B_tournament C_truncation C_tournament
python tools\plot_compare.py results\archive\physique1\E1_tournament results\archive\physique1\E2_tournament_uniform_gene results\archive\physique1\E2_tournament_uniform_block results\archive\physique1\E2_tournament_block_wheels_together --out results\archive\physique1\E2_tournament.png --labels X0_none X1_gene X2_block X3_block_R1
python tools\plot_compare.py results\archive\physique1\E1_truncation results\archive\physique1\E2_truncation_uniform_gene results\archive\physique1\E2_truncation_uniform_block results\archive\physique1\E2_truncation_block_wheels_together --out results\archive\physique1\E2_truncation.png --labels X0_none X1_gene X2_block X3_block_R1
python tools\plot_compare.py results\archive\physique1\E4_C_without_R2 results\archive\physique1\E4_C_with_R2 --out results\archive\physique1\E4.png --labels C_without_R2 C_with_R2
python tools\plot_compare.py results\archive\physique1\E1A_tournament results\archive\physique1\E5_A_uniform_gene --out results\archive\physique1\E5.png --labels A_X0_none A_X1_gene
python tools\plot_compare.py results\archive\physique1\F2_A results\archive\physique1\F2_B results\archive\physique1\F2_C --out results\archive\physique1\F2_ABC.png --labels A_v2 B_v2 C_v2
python tools\plot_compare.py results\archive\physique1\E1A_tournament results\archive\physique1\F2_A results\archive\physique1\E2_tournament_block_wheels_together results\archive\physique1\F2_B results\archive\physique1\E4_C_with_R2 results\archive\physique1\F2_C --out results\archive\physique1\F2_v1_vs_v2.png --labels A_v1 A_v2 B_v1 B_v2 C_v1 C_v2
python tools\plot_compare.py results\archive\physique1\G_A results\archive\physique1\G_B results\archive\physique1\G_C --out results\archive\physique1\G_ABC.png --labels A_G B_G C_G
python tools\plot_compare.py results\archive\physique1\H_A results\archive\physique1\H_B results\archive\physique1\H_C --out results\archive\physique1\H_ABC.png --labels A_450gen B_450gen C_450gen
python tools\plot_compare.py results\archive\physique1\H_B results\archive\physique1\I_B --out results\archive\physique1\H_vs_I.png --labels B_one_population B_5_islands
python tools\plot_compare.py results\archive\physique1\H_B results\archive\physique1\I_B results\archive\physique1\I50_B --out results\archive\physique1\H_vs_I_vs_I50.png --labels B_one_population B_islands_mig10 B_islands_mig50
python tools\plot_compare.py results\archive\physique1\I50_B results\archive\physique1\I50_B_nocam --out results\archive\physique1\camera_vs_nocamera.png --labels with_camera without_camera
python tools\plot_compare.py results\archive\physique1\I50_B results\archive\physique1\I50_B_phys2 --out results\archive\physique1\physics1_vs_physics2.png --labels physics1 physics2
python tools\plot_compare.py results\archive\physique1\I50_B_phys2 results\archive\physique1\I50_B_nocam_phys2 results\archive\physique1\J_B_nocam_ir12_phys2 --out results\archive\physique1\phys2_camera_vs_ir12.png --labels camera_8IR nocam_8IR nocam_12IR
python tools\plot_lineages.py results\archive\physique1\I50_B\seed_1 --by-island --out results\archive\physique1\I50_B\seed_1\lineages_islands.png >nul
for %%C in (H_B I_B I50_B) do python tools\plot_family_tree.py results\archive\physique1\%%C\seed_1 >nul
python tools\plot_species.py results\archive\physique1\H_B_genomes >nul
python tools\plot_species.py results\archive\physique1\I_B_genomes >nul
python tools\plot_lineages.py results\archive\physique1\I_B\seed_1 --by-island --out results\archive\physique1\I_B\seed_1\lineages_islands.png >nul
python tools\plot_lineages.py results\archive\physique1\I_B\seed_1 --refound-every 30 >nul
python tools\plot_lineages.py results\archive\physique1\H_B\seed_1 --refound-every 30 >nul
python tools\plot_compare.py results\archive\physique1\F2_A results\archive\physique1\G_A results\archive\physique1\F2_B results\archive\physique1\G_B results\archive\physique1\F2_C results\archive\physique1\G_C --out results\archive\physique1\F2_vs_G.png --labels A_F2 A_G B_F2 B_G C_F2 C_G
for %%C in (
    E1_truncation E1_tournament E1A_truncation E1A_tournament E1C_truncation E1C_tournament
    E2_tournament_uniform_gene E2_tournament_uniform_block E2_tournament_block_wheels_together
    E2_truncation_uniform_gene E2_truncation_uniform_block E2_truncation_block_wheels_together
    E4_C_without_R2 E4_C_with_R2 E5_A_uniform_gene F2_A F2_B F2_C G_A G_B G_C
) do python tools\plot_lineages.py results\archive\physique1\%%C\seed_1 --refound-every 20 >nul
echo Figures written in results\archive\physique1\  (E1_ABC.png, E2_*.png, E4.png, E5.png, F2_ABC.png, F2_v1_vs_v2.png, G_ABC.png, F2_vs_G.png, H_ABC.png, H_vs_I.png, H_vs_I_vs_I50.png,
echo family_tree.png in H_B, I_B, I50_B seed_1, species.png in H_B_genomes and I_B_genomes,
echo and lineages.png in each results\archive\physique1\...\seed_1)
exit /b 0
