// Fitness function (Task 2): from what happened in an episode to one number.
//
// Written by the team. Everything here follows the report, section 3:
//   * the measured quantities (terms) .................. section 3.2
//   * the constraints (robot left, walls) .............. section 3.3
//   * the weights of the five stages and the formula ... section 3.4
//   * several episodes per genotype .................... section 3.7
//
// The simulator only reports FACTS (sim::Info, at the end of an episode);
// turning them into a fitness is done here.
//
// Check your work at every step by building and running `fitness_tests`.
#pragma once

#include <vector>

#include "controller.hpp"
#include "sim.hpp"

namespace fit {

// Fitness v2 (report, section 3.10): S1 discover (explore, find), S2 collect (out, keep searching),
// S3 objective (out, find kept small). Version 1 had 5 stages (section 3.4).
constexpr int N_STAGES = 3;

// ---------------------------------------------------------------- step 1
// Weights of the terms in one stage (table of section 3.10, fitness v2).
struct Weights {
    double explore = 0, find = 0, touch = 0, prog = 0, out = 0;
};

// stage = 1 ... N_STAGES. Anything else: throw std::invalid_argument.
Weights stage_weights(int stage);

// ---------------------------------------------------------------- step 2
// The quantities measured on one episode (section 3.2), all in [0, 1].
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
// Tips: a bucket is still inside when its out time is NaN (std::isnan);
//       the robot left when info.terminated_by == "robot_left";
//       guard against dividing by 0 (no bucket, no step, a start distance of 0).
Terms measure(const sim::Info& info);

// ---------------------------------------------------------------- step 3
// Fitness of one episode in a given stage (formula of section 3.4):
//   -1 if the robot left the arena, otherwise
//   w_out*out + w_explore*explore + w_find*find + w_touch*touch + w_prog*prog - w_wall*wall
// w_reverse: weight of the reverse penalty (0 = no penalty: all the runs before series M).
double episode_fitness(const Terms& t, int stage, double w_wall = 0.05, double w_reverse = 0.0);

// ---------------------------------------------------------------- step 4
// Run one full episode: reset the simulator AND the controller (memory of C), then step until done.
// Returns the facts of the episode (sim.info() at the end).
sim::Info run_episode(sim::Simulator& sim, ctrl::Controller& controller, const sim::EnvSpec& env);

// Fitness of a controller over several layouts (section 3.7): the MEAN of the episode fitnesses.
double evaluate(sim::Simulator& sim, ctrl::Controller& controller, const std::vector<sim::EnvSpec>& envs, int stage,
                double w_wall = 0.05);

}  // namespace fit
