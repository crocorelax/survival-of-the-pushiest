// Checks for fitness.cpp, step by step. Build and run `fitness_tests`.
//
// While a step is not written yet, its tests print "TODO" instead of failing.
// Steps 1-3 are checked on hand-made episodes (a sim::Info filled by hand), so
// the expected values can be computed on paper; step 4 runs real episodes.
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "fitness.hpp"

using namespace fit;

static int g_fail = 0;
#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) { std::printf("    failed: %s (line %d)\n", #cond, __LINE__); ++g_fail; } \
    } while (0)

static bool near(double a, double b, double tol = 1e-9) { return std::abs(a - b) < tol; }
template <class F> static bool throws_invalid(F f) {
    try { f(); } catch (const std::invalid_argument&) { return true; } catch (const ctrl::Todo&) { throw; } catch (...) { return false; }
    return false;
}
static const double NaN = std::numeric_limits<double>::quiet_NaN();

// A hand-made episode: 4 buckets, bucket 1 pushed out, the others still inside.
static sim::Info example_episode() {
    sim::Info in;
    in.n_buckets = 4;
    in.buckets_out = 1;
    in.bucket_out_times = {NaN, 12.0, NaN, NaN};
    in.bucket_seen = {true, true, true, false};
    in.bucket_touched = {true, true, false, false};
    in.bucket_gap_dist_start = {1.0, 0.5, 0.8, 0.4};
    in.bucket_gap_dist_now = {0.5, 0.0, 1.0, 0.1};   // bucket 0 closer, bucket 2 pushed AWAY, bucket 3 closer
    in.area_covered = 0.37;
    in.step = 200;
    in.steps_touching_wall = 50;
    in.terminated_by = "time_limit";
    in.done = true;
    return in;
}

// ---------------------------------------------------------------- step 1
static void step1_stage_weights() {
    // Fitness v2 (report, section 3.10): S1 discover, S2 collect, S3 objective.
    const double expected[3][5] = {   // explore, find, touch, prog, out
        {1.5, 1, 0, 0, 3}, {0.5, 1, 0, 0, 3}, {0, 0.3, 0, 0, 3}};
    CHECK(N_STAGES == 3);
    for (int s = 1; s <= N_STAGES && s <= 3; ++s) {
        Weights w = stage_weights(s);
        const double* e = expected[s - 1];
        CHECK(near(w.explore, e[0]) && near(w.find, e[1]) && near(w.touch, e[2]) && near(w.prog, e[3]) && near(w.out, e[4]));
        CHECK(w.explore + w.find + w.touch + w.prog < w.out);   // solving the task is always the best score
    }
    CHECK(throws_invalid([] { stage_weights(0); }));
    CHECK(throws_invalid([] { stage_weights(4); }));
}

// ---------------------------------------------------------------- step 2
static void step2_measure() {
    Terms t = measure(example_episode());
    CHECK(near(t.out, 0.25));
    CHECK(near(t.find, 0.75));
    CHECK(near(t.touch, 0.5));
    CHECK(near(t.explore, 0.37));
    CHECK(near(t.wall, 0.25));
    // prog: bucket 0 -> 0.5, bucket 1 is out (not counted), bucket 2 -> 0 (pushed away), bucket 3 -> 0.75
    CHECK(near(t.prog, (0.5 + 0.0 + 0.75) / 4));
    CHECK(!t.robot_left);
}

static void step2_robot_left() {
    sim::Info in = example_episode();
    in.terminated_by = "robot_left";
    CHECK(measure(in).robot_left);
}

static void step2_no_division_by_zero() {
    sim::Info empty;                                   // no bucket, no step
    Terms t = measure(empty);
    CHECK(std::isfinite(t.find) && std::isfinite(t.touch) && std::isfinite(t.prog) && std::isfinite(t.out) &&
          std::isfinite(t.wall));
    sim::Info in = example_episode();
    in.bucket_gap_dist_start[0] = 0.0;                 // a start distance of 0 must not give inf or NaN
    CHECK(std::isfinite(measure(in).prog));
}

// ---------------------------------------------------------------- step 3
static void step3_episode_fitness() {
    Terms t;
    t.explore = 0.4; t.find = 0.5; t.touch = 0.25; t.prog = 0.2; t.out = 0.25; t.wall = 0.1;
    CHECK(near(episode_fitness(t, 1), 3 * 0.25 + 1.5 * 0.4 + 0.5 - 0.05 * 0.1));
    CHECK(near(episode_fitness(t, 2), 3 * 0.25 + 0.5 * 0.4 + 0.5 - 0.05 * 0.1));
    CHECK(near(episode_fitness(t, 3), 3 * 0.25 + 0.3 * 0.5 - 0.05 * 0.1));
    CHECK(near(episode_fitness(t, 3, 0.5), 3 * 0.25 + 0.3 * 0.5 - 0.5 * 0.1));   // the wall weight is a parameter
}

// Series M: reversing is free as long as the robot drives forwards at least as far; beyond, a penalty
static void reverse_penalty() {
    sim::Info in = example_episode();
    in.distance_forward = 3.0; in.distance_backward = 1.0;
    CHECK(near(measure(in).reverse, 0.0));                       // mostly forwards: no penalty
    in.distance_forward = 1.0; in.distance_backward = 3.0;
    CHECK(near(measure(in).reverse, 0.5));                       // (3 - 1) / (3 + 1)
    in.distance_forward = 0.0; in.distance_backward = 0.0;
    CHECK(near(measure(in).reverse, 0.0));                       // did not move: no division by zero
    Terms t;
    t.out = 0.25; t.reverse = 0.5;
    CHECK(near(episode_fitness(t, 3), 3 * 0.25));                // default weight 0: runs before series M unchanged
    CHECK(near(episode_fitness(t, 3, 0.05, 0.5), 3 * 0.25 - 0.5 * 0.5));
    Terms worst;                                                 // nothing done, always on a wall, only reversing
    worst.wall = 1; worst.reverse = 1;
    CHECK(episode_fitness(worst, 1, 0.05, 0.5) > -1);            // leaving the arena (-1) stays the worst outcome
}

static void step3_robot_left_is_worst() {
    Terms t;
    t.out = 1; t.find = 1; t.touch = 1; t.explore = 1; t.prog = 1;
    t.robot_left = true;
    for (int s = 1; s <= N_STAGES; ++s) CHECK(near(episode_fitness(t, s), -1));
    Terms bad;                                         // the worst episode inside: nothing done, always on a wall
    bad.wall = 1;
    for (int s = 1; s <= N_STAGES; ++s) CHECK(episode_fitness(bad, s) > -1);
}

// ---------------------------------------------------------------- step 4
static void step4_run_episode() {
    sim::Config cfg;
    sim::Simulator s(cfg);
    sim::Rng r(1);
    ctrl::Controller c(ctrl::random_genome(ctrl::Arch::C, 9, r), ctrl::Arch::C, 9);
    sim::EnvSpec a = sim::generate_env(3, cfg), b = sim::generate_env(4, cfg);
    sim::Info first = run_episode(s, c, a);
    CHECK(first.done && first.step <= cfg.n_steps());
    run_episode(s, c, b);                              // something else in between
    sim::Info again = run_episode(s, c, a);
    // same layout -> same episode: only true if run_episode resets the simulator AND the controller's memory
    CHECK(again.step == first.step && near(again.distance_travelled, first.distance_travelled) &&
          again.buckets_out == first.buckets_out);
}

// The controller must receive the NEW observation at every step (the one returned by sim.step),
// otherwise the robot drives blind with the first observation of the episode.
static void step4_run_episode_uses_each_new_observation() {
    sim::Config cfg;
    sim::Simulator s(cfg);
    sim::Rng r(6);
    auto g = ctrl::random_genome(ctrl::Arch::B, 9, r, 2.0);
    sim::EnvSpec env = sim::generate_env(21, cfg);
    ctrl::Controller c1(g, ctrl::Arch::B, 9), c2(g, ctrl::Arch::B, 9);
    // reference loop, written here in the test
    std::vector<double> obs = s.reset(env);
    c1.reset();
    while (!s.done) {
        auto y = c1(obs);
        obs = s.step(y[0], y[1]);
    }
    sim::Info expected = s.info();
    sim::Info got = run_episode(s, c2, env);
    CHECK(got.step == expected.step && near(got.distance_travelled, expected.distance_travelled) &&
          near(got.area_covered, expected.area_covered));
}

static void step4_evaluate_is_the_mean() {
    sim::Config cfg;
    sim::Simulator s(cfg);
    sim::Rng r(2);
    ctrl::Controller c(ctrl::random_genome(ctrl::Arch::B, 9, r), ctrl::Arch::B, 9);
    std::vector<sim::EnvSpec> envs = {sim::generate_env(10, cfg), sim::generate_env(11, cfg), sim::generate_env(12, cfg)};
    for (int stage : {1, N_STAGES}) {
        double sum = 0;
        for (const auto& e : envs) sum += episode_fitness(measure(run_episode(s, c, e)), stage);
        CHECK(near(evaluate(s, c, envs, stage), sum / envs.size()));
    }
}

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"step1_stage_weights", step1_stage_weights},
        {"step2_measure", step2_measure},
        {"step2_robot_left", step2_robot_left},
        {"step2_no_division_by_zero", step2_no_division_by_zero},
        {"step3_episode_fitness", step3_episode_fitness},
        {"step3_robot_left_is_worst", step3_robot_left_is_worst},
        {"step4_run_episode", step4_run_episode},
        {"step4_run_episode_uses_each_new_observation", step4_run_episode_uses_each_new_observation},
        {"step4_evaluate_is_the_mean", step4_evaluate_is_the_mean},
        {"reverse_penalty", reverse_penalty},
    };
    int ok = 0, todo = 0, failed = 0;
    for (const auto& [name, fn] : tests) {
        int before = g_fail;
        try {
            fn();
            bool good = g_fail == before;
            std::printf("%s %s\n", good ? "ok  " : "FAIL", name);
            (good ? ok : failed)++;
        } catch (const ctrl::Todo& e) {
            std::printf("TODO %s  (%s)\n", name, e.what());
            ++todo;
        } catch (const std::exception& e) {
            std::printf("FAIL %s  (exception: %s)\n", name, e.what());
            ++failed;
        }
    }
    std::printf("\n%d ok, %d TODO, %d failed\n", ok, todo, failed);
    return failed ? 1 : 0;
}
