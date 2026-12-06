// Evolutionary algorithm (Task 3). See ea.hpp for what each function must do.
// Replace every `throw ctrl::Todo("TODO ...")` by your code, one step at a time,
// and run ea_tests after each step. Remove the `(void)...;` lines once you use the parameters.
#include "ea.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "ea_tools.hpp"

namespace ea {

std::vector<Block> gene_blocks(ctrl::Arch arch, int n_hidden, int n_in) {
	std::vector<Block> blocks;
	int pos = 0;

	// The blocks are in the order of the genome, which is the order of the weights in ctrl::decode.
	// The blocks are used for crossover and for the tests of the genome structure.
	switch (arch) {

		case ctrl::Arch::NEAT: // no fixed structure: NEAT has its own crossover (src/neat.cpp)
			throw std::invalid_argument("a NEAT genome has no fixed gene blocks");

	    case ctrl::Arch::A: { // no hidden layer, just the two wheels

			// 2 wheels, each with n_in weights from the inputs, plus 1 bias (11 + 1 = 12 with the default sensors)
			blocks.push_back({pos, n_in + 1, BlockKind::Wheel, 0}); pos += n_in + 1;
			blocks.push_back({pos, n_in + 1, BlockKind::Wheel, 1}); pos += n_in + 1;
			break;
		}
		case ctrl::Arch::B: { // hidden layer, no recurrent connection

			for (int j = 0; j < n_hidden; ++j) {
				// n_in weights from the inputs to this hidden neuron, plus 1 bias
				blocks.push_back({ pos, n_in + 1, BlockKind::Hidden, j }); pos += n_in + 1;
			}

			// 2 wheels, each with n_hidden weights from the hidden layer, plus 1 bias
			blocks.push_back({pos, n_hidden + 1, BlockKind::Wheel, 0}); pos += n_hidden + 1;
			blocks.push_back({pos, n_hidden + 1, BlockKind::Wheel, 1}); pos += n_hidden + 1;
			break;
		}
		case ctrl::Arch::C: {

			for (int j = 0; j < n_hidden; ++j) {
				blocks.push_back({pos, n_in + 1, BlockKind::Hidden, j}); pos += n_in + 1;
			}

			for (int j = 0; j < n_hidden; ++j) {
				// n_hidden weights from the n_hidden hidden neurons to this recurrent neuron, plus 1 bias
				blocks.push_back({pos, n_hidden, BlockKind::Recurrent, j}); pos += n_hidden;
			}
			blocks.push_back({pos, n_hidden + 1, BlockKind::Wheel, 0}); pos += n_hidden + 1;
			blocks.push_back({pos, n_hidden + 1, BlockKind::Wheel, 1}); pos += n_hidden + 1;
			break;
		}
		case ctrl::Arch::D: {
			// hidden neuron j: n_in input weights + 2 previous wheel commands + 2 previous memory values + 1 bias
			// (its feedback weights stay inside its block, so they always travel with their neuron)
			const int len = n_in + 2 + ctrl::N_MEMORY + 1;
			for (int j = 0; j < n_hidden; ++j) {
				blocks.push_back({pos, len, BlockKind::Hidden, j}); pos += len;
			}
			blocks.push_back({pos, n_hidden + 1, BlockKind::Wheel, 0}); pos += n_hidden + 1;
			blocks.push_back({pos, n_hidden + 1, BlockKind::Wheel, 1}); pos += n_hidden + 1;
			for (int k = 0; k < ctrl::N_MEMORY; ++k) {
				blocks.push_back({pos, n_hidden + 1, BlockKind::Memory, k}); pos += n_hidden + 1;
			}
			break;
		}
	}

	return blocks;
}

int select_tournament(const std::vector<Individual>& pop, int k, sim::Rng& rng) {

	if (k < 1) throw std::invalid_argument("k must be at least 1"); // tournament of size 1 is just a random individual

    
	int best = rng.integer(0, int(pop.size()) - 1); // the best of the k candidates (index in pop)
    
	for (int i = 1; i < k; ++i) { // draw k-1 more candidates (the first one is already drawn)
		int candidate = rng.integer(0, int(pop.size()) - 1); // draw a candidate (index in pop)
		if (pop[candidate].fitness > pop[best].fitness) { // if the candidate is better than the best so far, update best
            best = candidate;
        }
    }
    return best;
}

int select_truncation(const std::vector<Individual>& sorted_pop, double fraction, sim::Rng& rng) {
	if (fraction <= 0.0 || fraction > 1.0) throw std::invalid_argument("fraction must be in (0, 1]"); // fraction must be in (0, 1]

	double m = std::lround(fraction * sorted_pop.size()); // number of best individuals to consider
	m = std::max(1.0, m); // ensure at least one individual is considered

	return rng.integer(0, int(m) - 1); // return a random index among the best m individuals
}

std::vector<double> crossover(const std::vector<double>& p1, const std::vector<double>& p2, Crossover type,
                              const std::vector<Block>& blocks, bool recurrent_follows_hidden, sim::Rng& rng) {
    // TODO step 3
    // Goal: the child genotype, for the four variants of section 4.4 (Figures 4.2 and 4.4).
    // Rule R3: gene i of the child is ALWAYS gene i of p1 or gene i of p2 (genes never move).
    //
    // How:
    //   1. If p1 and p2 do not have the same size: throw std::invalid_argument.
    //   2. Start from a copy of p1:  std::vector<double> child = p1;
    //      Each time a gene / block must come from p2, copy p2's values at the same positions.
    //   3. Crossover::None -> return the copy of p1.
    //   4. Crossover::UniformGene -> for each gene i: with probability 0.5 (rng.uniform01() < 0.5),
    //      child[i] = p2[i].
    //   5. Crossover::UniformBlock and Crossover::BlockWheelsTogether -> loop over the blocks:
    //        - choose the parent of the block: with probability 0.5, p2 (else keep p1);
    //        - if p2: copy p2[b.start] ... p2[b.start + b.length - 1] into the child.
    //      Two exceptions to "choose at random":
    //        * rule R1, only for BlockWheelsTogether: the two Wheel blocks use ONE draw, made once
    //          before the loop (e.g. `bool wheels_from_p2 = rng.uniform01() < 0.5;`).
    //        * rule R2, only if recurrent_follows_hidden: a Recurrent block r_j takes the SAME parent
    //          as the Hidden block h_j with the same `neuron`. Remember the choice made for each hidden
    //          neuron (e.g. a std::vector<bool> from_p2_hidden of size "number of hidden neurons",
    //          filled when you meet the Hidden blocks, which always come before the Recurrent ones).
    //   6. Return the child.
    //
    // Tip: the tests use parents with p1[i] = i and p2[i] = -1 - i, so they can tell where each gene
    // of the child came from.

	if (p1.size() != p2.size()) throw std::invalid_argument("parents must have the same size"); // check that the parents have the same size (normal, but just in case)


    std::vector<double> child = p1; // start from a copy of p1

	if (type == Crossover::None) {
		return child; // if no crossover, return the copy of p1
	}
    else if (type == Crossover::UniformGene) {
        for (size_t i = 0; i < child.size(); ++i) {
            if (rng.uniform01() < 0.5) { // with probability 0.5, take the gene from p2
                child[i] = p2[i];
            }
        }
        return child; // return the child after uniform gene crossover
    }
	else if (type == Crossover::UniformBlock || type == Crossover::BlockWheelsTogether) {

		std::vector<bool> from_p2_hidden; // to remember the choice for each hidden neuron if recurrent_follows_hidden is true
		bool wheels_from_p2 = false; // to remember the choice for the wheels if BlockWheelsTogether is used

		if (type == Crossover::BlockWheelsTogether) {
			wheels_from_p2 = rng.uniform01() < 0.5; // choose once for both wheels
		}
		for (const auto& block : blocks) {

			bool take_from_p2 = rng.uniform01() < 0.5; // default choice for the block

			if (block.kind == BlockKind::Wheel && type == Crossover::BlockWheelsTogether) {
				take_from_p2 = wheels_from_p2; // use the same choice for both wheels
			}
			else if (block.kind == BlockKind::Recurrent && recurrent_follows_hidden) {
				take_from_p2 = from_p2_hidden[block.neuron]; // follow the choice of the corresponding hidden neuron
			}
			else if (block.kind == BlockKind::Hidden) {
				from_p2_hidden.push_back(take_from_p2); // remember the choice for this hidden neuron
			}


			if (take_from_p2) {
				std::copy(p2.begin() + block.start, p2.begin() + block.start + block.length, child.begin() + block.start);
			}
		}
		return child; // return the child after block crossover
	}

	return child; // return the child

}


void mutate(std::vector<double>& genome, double rate, double sigma, double bound, sim::Rng& rng) {

	for (double& x : genome) {
		if (rng.uniform01() < rate) { // with probability `rate`, mutate this gene
			x += rng.normal(0.0, sigma); // add Gaussian noise with mean 0 and standard deviation sigma
			x = std::clamp(x, -bound, bound); // clamp the gene to be within [-bound, bound]
		}
	}
}

// ---------------------------------------------------------------- step 5
Individual make_child(const Individual& p1, const Individual& p2, const Params& p,const std::vector<Block>& blocks, sim::Rng& rng) {

	Individual child; // create a new individual

	if (p.crossover != Crossover::None && rng.uniform01() < p.p_crossover) { // check if crossover should be applied

		child.genome = crossover(p1.genome, p2.genome, p.crossover, blocks, p.recurrent_follows_hidden, rng); // perform crossover

		//This is the part where we determine the family of the child based on the number of genes inherited from p1 and p2.
		//It is an easy way to classify the child into one of the two families based on which parent contributed more genes to its genome.
		//It is not a perfect measure of lineage, but it is a simple heuristic that works well in practice for this evolutionary algorithm.
		//It is just to create a good visualization of the lineages, it does not affect the fitness or the evolution of the population.

		// count how many genes in the child are equal to p1's genes
		int count_p1_genes = 0;
		for (size_t i = 0; i < child.genome.size(); ++i) {
			if (child.genome[i] == p1.genome[i]) {
				count_p1_genes++;
			}
		}

		// determine the family based on the count of genes from p1
		if (count_p1_genes >= double(child.genome.size()) / 2) {
			child.family = p1.family; // more than half from p1
		}
		else {
			child.family = p2.family; // more than half from p2
		}
	}
	else {
		child.genome = p1.genome; // no crossover, take genome from p1
		child.family = p1.family; // family is also from p1
	}

	mutate(child.genome, p.mutation_rate, p.mutation_sigma, p.gene_bound, rng); // apply mutation

	return child; // return the newly created child individual
}

std::vector<Individual> next_generation(std::vector<Individual> pop, const Params& p, const std::vector<Block>& blocks, sim::Rng& rng) {

	std::stable_sort(pop.begin(), pop.end(), [](const Individual& a, const Individual& b) { return a.fitness > b.fitness; }); // sort the population by fitness, best first

	std::vector<Individual> next; // new population
    
	for (int i = 0; i < p.elites; ++i) {
		Individual elite = pop[i]; // copy the elite individual
		elite.parent = i; // set parent to its own index
		next.push_back(elite); // add to the new population
	}

	// fill the rest of the new population with children
	while (int(next.size()) < p.pop_size) {

		// pick two parents based on the selection method specified in the parameters
		auto pick = [&]() {
			if (p.selection == Selection::Tournament) {
				return select_tournament(pop, p.tournament_k, rng);
			}
			else if (p.selection == Selection::Truncation) {
				return select_truncation(pop, p.truncation_fraction, rng);
			}
			else {
				throw std::invalid_argument("unknown selection method");
			}
			};

		int i1 = pick(); // index of first parent
		int i2 = pick(); // index of second parent

		Individual child = make_child(pop[i1], pop[i2], p, blocks, rng); // create child

		// set the parent index based on which parent's family the child inherited
		child.parent = (child.family == pop[i1].family) ? i1 : i2;
		next.push_back(child); // add child to the new population
	}

	return next; // return the new population

}

// ---------------------------------------------------------------- step 7
void evaluate(Individual& ind, sim::Simulator& sim, const std::vector<sim::EnvSpec>& envs, int stage,const Params& p) {
	if (envs.empty()) throw std::invalid_argument("envs cannot be empty"); // check if envs is empty

	ctrl::Controller c(network_genes(ind.genome, p), p.arch, p.n_hidden, p.n_inputs); // build the controller (without the plate genes)

	double sum = 0.0; // running sum of fitness
	ind.terms = fit::Terms(); // initialize mean terms to zero
	
	for (const auto& env : envs) {
		fit::Terms t = fit::measure(fit::run_episode(sim, c, env)); // run the episode and measure the terms
		ind.terms.explore += t.explore; // accumulate each term
		ind.terms.find += t.find;
		ind.terms.touch += t.touch;
		ind.terms.prog += t.prog;
		ind.terms.out += t.out;
		ind.terms.wall += t.wall;
		ind.terms.reverse += t.reverse;
		ind.terms.robot_left = ind.terms.robot_left || t.robot_left; // update robot_left

		sum += fit::episode_fitness(t, stage, p.w_wall, p.w_reverse); // accumulate the fitness

	}

	sum /= double(envs.size()); // average fitness
	ind.fitness = sum;
	ind.terms.explore /= double(envs.size()); // average each term
	ind.terms.find /= double(envs.size());
	ind.terms.touch /= double(envs.size());
	ind.terms.prog /= double(envs.size());
	ind.terms.out /= double(envs.size());
	ind.terms.wall /= double(envs.size());
	ind.terms.reverse /= double(envs.size());

}

double stage_term(const fit::Terms& t, int stage) {

	// Fitness v2 (report, section 3.10): leave S1 when enough buckets are found, S2 when enough are out.
	switch (stage) {
		case 1: return t.find;
		case 2: return t.out;
		case 3: return 0.0; // S3 is the last stage, never left
		default: throw std::invalid_argument("Invalid stage");
	}

}

bool update_stage(StageState& s, const Individual& best, const Params& p) {


	//As a reminder, the stages are defined as follows:
	// S1: Find the target (term: find)
	// S2: Touch the target (term: touch)
	// S3: Progress towards the target (term: prog)
	// S4: Exit the arena (term: out)
	//
	// The function checks if the best individual's term for the current stage meets the threshold defined in the parameters.

	s.generations_in_stage += 1; // increment generations in current stage

	if (s.stage >= fit::N_STAGES) return false; // if already at the last stage, do nothing

	if (stage_term(best.terms, s.stage) >= p.stage_threshold) { // check if the best individual's term for the current stage meets the threshold
		s.streak += 1; // increment streak if above threshold
	}
	else {
		s.streak = 0; // reset streak if below threshold
	}

	if (s.streak >= p.stage_patience || s.generations_in_stage >= p.stage_max_generations) { // check if we should move to the next stage
		s.stage += 1; // move to next stage
		s.streak = 0; // reset streak
		s.generations_in_stage = 0; // reset generations in stage
		return true; // stage changed
	}

	return false; // no stage change
}

RunResult run(const Params& p, const sim::Config& cfg, RunLog* log) {

	if (p.n_inputs != cfg.n_inputs()) throw std::invalid_argument("Params::n_inputs must be cfg.n_inputs()");
	sim::Rng rng(p.seed); // initialize random number generator with seed
	std::vector<Block> blocks = gene_blocks(p.arch, p.n_hidden, p.n_inputs); // get the gene blocks based on architecture and hidden neurons

	std::vector<Individual> pop; // initialize population

	for (int i = 0; i < p.pop_size; ++i) {
		Individual ind;
		ind.genome = ctrl::random_genome(p.arch, p.n_hidden, rng, p.init_range, p.n_inputs); // initialize genome randomly
		ind.family = i; // set family to its index
		pop.push_back(ind);
	}
	seed_population(pop, p, blocks, rng); // evolve --init-from: start from evolved robots instead (ea_tools.cpp)
	add_morphology(pop, blocks, p, rng); // evolve_plate: 2 more genes for the shape of the plate (ea_tools.cpp)

	StageState st; // initialize stage state
	st.stage = p.start_stage; // 1, unless the run starts from evolved robots
	RunResult result; // initialize run result

	for (int g = 0; g < p.generations; ++g) { // loop over generations

		auto envs = generation_envs(p.seed, g, p.episodes, cfg); // get environments for this generation
		int stage = st.stage; // remember the current stage

		evaluate_population(pop, envs, stage, p, cfg); // evaluate the population in parallel
		std::sort(pop.begin(), pop.end(), [](const Individual& a, const Individual& b) { return a.fitness > b.fitness; }); // sort population by fitness

		if (log) log->generation(g, stage, pop); // log the generation if logging is enabled

		update_stage(st, pop[0], p); // update the stage based on the best individual

		result.best_genome = pop[0].genome; // update best genome
		result.best_fitness = pop[0].fitness; // update best fitness
		result.final_stage = stage; // update final stage
		result.generations = g + 1; // update number of generations

		if (g < p.generations - 1) { // if not the last generation
			pop = next_generation(pop, p, blocks, rng); // create the next generation
		}
	}

	if (log) log->finish(result); // finish logging if enabled

	return result; // return the run result
}

}  // namespace ea
