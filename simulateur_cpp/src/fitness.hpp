// Fitness function (Task 2): from what happened in an episode to one number.
// Report, section 3: the measured terms, the constraints (robot left, walls, reversing) and the stage weights.
//
// The simulator only reports FACTS (sim::Info, at the end of an episode);
// turning them into a fitness is done here.
//
// Unit tests: tests/test_fitness.cpp (target fitness_tests).
#pragma once

#include <vector>

#include "controller.hpp"
#include "sim.hpp"

namespace fit {

// Fitness v2 (report, section 3): S1 discover (explore, find), S2 collect (out, keep searching),
// S3 objective (out, find kept small). The first version (fitness v1) had 5 stages (report, Appendix B).
constexpr int N_STAGES = 3;

// ---------------------------------------------------------------- stage weights
// Weights of the terms in one stage (fitness v2). touch and prog are fitness v1 terms: weight 0 in v2.
struct Weights {
    double explore = 0, find = 0, touch = 0, prog = 0, out = 0;
};

// stage = 1 ... N_STAGES. Anything else: throw std::invalid_argument.
Weights stage_weights(int stage);

// ---------------------------------------------------------------- terms
// The quantities measured on one episode, all in [0, 1].
struct Terms {
    double explore = 0;     // area covered
    double find = 0;        // distinct buckets seen / N
    double touch = 0;       // distinct buckets touched / N
    double prog = 0;        // (1/N) * sum over the buckets still inside of max(0, (d_start - d_end) / d_start)
    double out = 0;         // buckets out / N
    double wall = 0;        // fraction of the steps spent against a wall
    double reverse = 0;     // max(0, d_back - d_fwd) / (d_back + d_fwd): 0 as long as the robot drives forwards at least
                            // as far as backwards, up to 1 if it only reverses (wheel odometry, sim::Info)
    bool robot_left = false;
};

// From the facts reported by the simulator at the end of an episode (sim::Info, see sim.hpp).
// A bucket is still inside when its out time is NaN; the robot left when info.terminated_by == "robot_left".
// Every ratio is 0 when its denominator is 0 (no bucket, no step, a start distance of 0).
Terms measure(const sim::Info& info);

// ---------------------------------------------------------------- episode fitness
// Fitness of one episode in a given stage:
//   -1 if the robot left the arena, otherwise
//   w_out*out + w_explore*explore + w_find*find + w_touch*touch + w_prog*prog - w_wall*wall - w_reverse*reverse
// w_reverse: weight of the reverse penalty (0 = no penalty: all the runs before series M).
double episode_fitness(const Terms& t, int stage, double w_wall = 0.05, double w_reverse = 0.0);

// ---------------------------------------------------------------- episodes
// Run one full episode: reset the simulator AND the controller (its memory), then step until done.
// Returns the facts of the episode (sim.info() at the end).
sim::Info run_episode(sim::Simulator& sim, ctrl::Controller& controller, const sim::EnvSpec& env);

// Fitness of a controller over several layouts: the MEAN of the episode fitnesses (no reverse penalty; the EA
// itself uses ea::evaluate, which also applies w_reverse).
double evaluate(sim::Simulator& sim, ctrl::Controller& controller, const std::vector<sim::EnvSpec>& envs, int stage,
                double w_wall = 0.05);

}  // namespace fit
