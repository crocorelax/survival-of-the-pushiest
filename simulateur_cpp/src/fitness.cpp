// Fitness function (Task 2). See fitness.hpp for what each function must do.
// Replace every `throw ctrl::Todo("TODO ...")` by your code, one step at a time,
// and run fitness_tests after each step. Remove the `(void)...;` lines once you use the parameters.
#include "fitness.hpp"

#include <cmath>
#include <stdexcept>
#include <algorithm>

namespace fit {


Weights stage_weights(int stage) {

    // Fitness v2 (report, section 3.10): S1 discover, S2 collect, S3 objective.
    Weights w;
	w.out = 3.0; // the objective, the same in every stage

    switch (stage) {
	case 1: // discover: explore new areas and find buckets
		w.explore = 1.5;
		w.find = 1.0;
		return w;

	case 2: // collect: push buckets out, keep exploring and searching
		w.explore = 0.5;
		w.find = 1.0;
		return w;

	case 3: // objective: buckets out, with a small reward for searching so that it is not forgotten
		w.find = 0.3;
		return w;
    }

	throw std::invalid_argument("unknown stage");
}

Terms measure(const sim::Info& info) {

	Terms t;

	t.explore = info.area_covered;
	t.wall = info.step > 0 ? double(info.steps_touching_wall) / info.step : 0.0;
	t.robot_left = (info.terminated_by == "robot_left");
	// reversing is allowed (to get away from a wall), reversing MORE than driving forwards is not:
	// the camera and the plate are at the front
	const double d_fwd = info.distance_forward, d_back = info.distance_backward;
	t.reverse = (d_back > d_fwd) ? (d_back - d_fwd) / (d_back + d_fwd) : 0.0;

	if (info.n_buckets <= 0) return t;

    double N = double(info.n_buckets);

	t.out = double(info.buckets_out) / N;

    for(bool seen : info.bucket_seen) {
        if(seen) {
            t.find += 1.0;
        }
    }
    t.find /= N;

    for(bool touched : info.bucket_touched) {
        if(touched) {
            t.touch += 1.0;
        }
    }
    t.touch /= N;

	for (size_t i = 0; i < info.bucket_out_times.size(); ++i) {
		if (!std::isnan(info.bucket_out_times[i])) continue;
		double d0 = info.bucket_gap_dist_start[i];
		double d1 = info.bucket_gap_dist_now[i];
		if (d0 <= 0) continue;
		t.prog += std::max(0.0, (d0 - d1) / d0);
	}
	t.prog /= N;

	return t;
}

double episode_fitness(const Terms& t, int stage, double w_wall, double w_reverse) {

	if (t.robot_left) return -1.0;
	Weights w = stage_weights(stage);
	return w.out * t.out + w.explore * t.explore + w.find * t.find + w.touch * t.touch + w.prog * t.prog - w_wall * t.wall - w_reverse * t.reverse;

}

sim::Info run_episode(sim::Simulator& sim, ctrl::Controller& controller, const sim::EnvSpec& env) {

	std::vector<double> obs = sim.reset(env);
	controller.reset();
	while (!sim.done) {
		auto wheels = controller(obs);
		obs = sim.step(wheels[0], wheels[1]);
	}
	return sim.info();
}

double evaluate(sim::Simulator& sim, ctrl::Controller& controller, const std::vector<sim::EnvSpec>& envs, int stage, double w_wall) {

	if (envs.empty()) {
		throw std::invalid_argument("envs is empty");
	}

	double sum = 0.0;
	for (const sim::EnvSpec& env : envs) {
		sim::Info info = run_episode(sim, controller, env);
		Terms t = measure(info);
		sum += episode_fitness(t, stage, w_wall);
	}
	return sum / envs.size();
}

}  // namespace fit
