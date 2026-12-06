cmake_minimum_required(VERSION 3.16)
project(SimulateurER LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# MSVC: put the C++ runtime inside the .exe (static), so that it runs on any Windows PC
# without installing anything (same as the MinGW build). Must be set before the targets.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# MSVC: the sources are UTF-8 (accents and degree signs in the window texts).
# Set before any target is created, so that every target gets it.
if(MSVC)
  add_compile_options(/utf-8)
endif()

# Simulator core: plain C++17, builds on any platform.
add_library(simcore STATIC src/sim.cpp)
target_include_directories(simcore PUBLIC src)
# Warnings: each compiler has its own options (MSVC: /W4, GCC/Clang: -Wall -Wextra).
if(MSVC)
  target_compile_options(simcore PRIVATE /W4)
else()
  target_compile_options(simcore PRIVATE -Wall -Wextra)
endif()

# Tests + speed benchmark (console program).
add_executable(sim_tests tests/test_sim.cpp)
target_link_libraries(sim_tests PRIVATE simcore)

# Team code: neural controller (Task 1) and its step-by-step tests.
add_library(controller STATIC src/controller.cpp)
target_include_directories(controller PUBLIC src)
target_link_libraries(controller PUBLIC simcore)
add_executable(controller_tests tests/test_controller.cpp)
target_link_libraries(controller_tests PRIVATE controller)

# Team code: fitness function (Task 2) and its step-by-step tests.
add_library(fitness STATIC src/fitness.cpp)
target_include_directories(fitness PUBLIC src)
target_link_libraries(fitness PUBLIC controller simcore)
add_executable(fitness_tests tests/test_fitness.cpp)
target_link_libraries(fitness_tests PRIVATE fitness)

# Team code: evolutionary algorithm (Task 3) and its step-by-step tests.
# ea_tools.cpp (parallel evaluation, logs, configuration) was written with an AI assistant.
find_package(Threads REQUIRED)
add_library(ea STATIC src/ea.cpp src/ea_tools.cpp src/neat.cpp)
target_include_directories(ea PUBLIC src)
target_link_libraries(ea PUBLIC fitness controller simcore Threads::Threads)
add_executable(ea_tests tests/test_ea.cpp)
target_link_libraries(ea_tests PRIVATE ea)
# NEAT (optional extension: the structure of the network evolves too), written with an AI assistant.
add_executable(neat_tests tests/test_neat.cpp)
target_link_libraries(neat_tests PRIVATE ea)

# Headless evolution: evolve --config experiments/E1_tournament.json --out results/E1_tournament --seeds 1-5
# Use the Release configuration for real runs (Debug is many times slower).
add_executable(evolve src/evolve_main.cpp)
target_link_libraries(evolve PRIVATE ea)

# Evaluation of a saved controller on a set of layouts (Task 6, deliverable 4):
# evaluate --config experiments\I_B.json --genome-file results\I_B\seed_1\best_genome.txt --layouts 800000-800099
add_executable(evaluate src/evaluate_main.cpp)
target_link_libraries(evaluate PRIVATE fitness controller simcore)

if(WIN32)
  enable_language(RC)
  # Windows application (WIN32 = no console window). GDI+ and user32 ship with Windows.
  add_executable(SimulateurER WIN32 src/main_win32.cpp res/app.rc)
  target_link_libraries(SimulateurER PRIVATE controller simcore gdiplus shell32)
  target_compile_definitions(SimulateurER PRIVATE UNICODE _UNICODE)
  if(MINGW)
    target_link_options(SimulateurER PRIVATE -municode)
    # Static linking: the C++ runtime is inside the .exe, so nothing has to be installed.
    foreach(t SimulateurER sim_tests controller_tests fitness_tests ea_tests neat_tests evolve evaluate)
      target_link_options(${t} PRIVATE -static -static-libgcc -static-libstdc++ -s)
    endforeach()
  endif()
endif()
