// Evolutionary algorithm (Task 3, and the provisional mutation of Task 4).
//
// Written by the team. Everything here follows the report, section 4:
//   * parent selection: truncation and tournament ........ section 4.2
//   * replacement: generational + elitism ................ section 4.3
//   * crossover X0..X3 and the rules R1, R2, R3 .......... section 4.4
//   * stage change of the staged fitness ................. section 3.5
//
// The helpers that are NOT part of the algorithm (parallel evaluation, CSV logs, configuration file,
// validation set) are in ea_tools.hpp. They were written with an AI assistant: declare it in the report.
//
// Check your work at every step by building and running `ea_tests`.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "controller.hpp"
#include "fitness.hpp"
#include "sim.hpp"

namespace ea {

enum class Selection { Truncation, Tournament };

// The crossover variants compared in experiment E2 (report, table of section 4.4).
enum class Crossover {
    None,                  // X0: mutation only
    UniformGene,           // X1: each gene from parent 1 or parent 2
    UniformBlock,          // X2: each block (whole neuron) from parent 1 or parent 2
    BlockWheelsTogether,   // X3: like X2, but yL and yR always from the same parent (rule R1)
};

// All the hyperparameters of one run. They are read from the "ea" section of the configuration
// file (ea_tools.hpp, load_params), never hard-coded. Defaults = provisional values of section 4.5.
struct Params {
    // network (Task 1)
    ctrl::Arch arch = ctrl::Arch::B;
    int n_hidden = 9;
    int n_inputs = ctrl::N_INPUTS;    // not a config key: set from sim::Config::n_inputs() (evolve does it)
    double init_range = 1.0;          // initial genes in [-init_range, init_range]
    double gene_bound = 5.0;          // genes always stay in [-gene_bound, gene_bound]

    // budget
    int pop_size = 50;
    int generations = 150;
    int episodes = 5;                 // K: layouts per individual and per generation (section 3.7)

    // selection and replacement (sections 4.2, 4.3)
    Selection selection = Selection::Tournament;
    int tournament_k = 3;
    double truncation_fraction = 0.2; // best 20 %
    int elites = 2;

    // crossover (section 4.4)
    Crossover crossover = Crossover::None;
    double p_crossover = 0.5;         // probability that a child is made by crossover
    bool recurrent_follows_hidden = true;   // rule R2 (architecture C only)

    // mutation (provisional, Task 4)
    double mutation_rate = 0.1;       // probability that one gene is mutated
    double mutation_sigma = 0.2;      // standard deviation of the Gaussian step

    // staged fitness (section 3.5)
    double w_wall = 0.05;
    double w_reverse = 0.0;           // penalty for reversing more than driving forwards (fitness.hpp, Terms::reverse)
    double stage_threshold = 0.5;     // fitness v2 (section 3.10); 0.8 in version 1
    int stage_patience = 3;           // generations in a row above the threshold
    int stage_max_generations = 50;   // maximum number of generations in one stage (60 in version 1)

    // measures (section 4.5)
    int validation_size = 20;         // fixed validation layouts
    uint64_t validation_seed = 900000;
    int validation_every = 10;        // generations between two validations

    // island model (ea_tools.cpp, run_islands): `islands` populations of pop_size individuals evolve side by side
    // on the same layouts; every migration_interval generations, each island receives a copy of the best
    // individual of every other island (they replace its worst individuals). islands = 1: a single population.
    int islands = 1;
    int migration_interval = 10;

    uint64_t seed = 1;                // seed of the run (initial population, layouts, selection, ...)
    int threads = 0;                  // 0 = all the cores of the machine

    // Start from evolved robots (evolve --init-from, ea_tools.cpp seed_population): the initial population is
    // built from these genomes instead of random ones. Empty: random initial population (the default).
    std::vector<std::vector<double>> init_genomes;   // not a configuration key: given on the command line
    int start_stage = 1;              // stage of the first generation (e.g. 3 when starting from evolved robots)

    // Evolved plate (morphology): 2 more genes at the END of the genome, after the network (ea_tools.cpp,
    // add_morphology): plate length and plate bend, mapped linearly from [-gene_bound, gene_bound] to
    // [0, plate_length_max] and [0, plate_bend_max_deg]. The network only reads the genes before them.
    bool evolve_plate = false;
    double plate_length_max = 0.40;   // m (0 = no plate)
    double plate_bend_max_deg = 180.0;   // half circle at most: beyond, the plate would close on a bucket (grasping)

    // NEAT (src/neat.cpp; "algorithm": "neat" and "arch": "NEAT"): the structure of the network evolves too.
    // Same fitness, stages, layouts, episodes and evaluation as the other runs; its own reproduction (species).
    bool neat = false;
    double neat_c1 = 1.0, neat_c2 = 1.0, neat_c3 = 0.4;   // compatibility distance: excess, disjoint, weight difference
    double neat_delta = 1.0;                // initial compatibility threshold (then adapted to get neat_target_species)
    double neat_delta_step = 0.05;          // change of the threshold per generation (also its minimum)
    int neat_target_species = 5;
    double neat_p_crossover = 0.75;         // a child of two parents (else: a mutated copy of one parent)
    double neat_p_interspecies = 0.02;      // the second parent comes from another species
    double neat_p_weight = 0.8;             // the weights of a child are perturbed
    double neat_weight_sigma = 0.3;         // Gaussian step of a weight perturbation
    double neat_p_weight_replace = 0.1;     // ... or the weight is drawn again in [-init_range, init_range]
    double neat_p_add_connection = 0.08;    // structural mutation: new connection
    double neat_p_add_node = 0.03;          // structural mutation: a connection is split by a new hidden node
    double neat_p_toggle = 0.01;            // a connection is switched on / off
    bool neat_recurrent = true;             // allow connections that close a loop (memory)
    double neat_survival = 0.3;             // best fraction of each species allowed to reproduce
    int neat_elite_min = 5;                 // species of at least this size keep their champion unchanged
    int neat_stagnation = 20;               // a species that has not improved for this many generations dies
};

// One member of the population.
struct Individual {
    std::vector<double> genome;
    double fitness = 0;      // mean episode fitness over the K layouts of this generation
    fit::Terms terms;        // mean of each term over the same layouts (used by the stage change)
    int family = -1;         // index of its ancestor in the initial population (lineage figure)
    int parent = -1;         // rank, in the previous generation (sorted best first), of the parent it got
                             // its family from; an elite: its own rank. -1 in the initial population.
    int island = 0;          // island model only: the island it lives on
};

// ---------------------------------------------------------------- step 1
// The blocks of the genotype, in the gene order of section 2.6 (Figures 2.2 to 2.10).
enum class BlockKind { Hidden, Recurrent, Wheel, Memory, Morph };   // Memory: architecture D, memory node m_k;
                                                                   // Morph: the genes of the evolved plate
struct Block {
    int start = 0;           // index of the first gene of the block
    int length = 0;          // number of genes
    BlockKind kind = BlockKind::Wheel;
    int neuron = 0;          // Hidden / Recurrent: j - 1 for h_j / r_j (0 ... H-1). Wheel: 0 = yL, 1 = yR
};

// A: yL, yR.   B: h_1 ... h_H, yL, yR.   C: h_1 ... h_H, r_1 ... r_H, yL, yR.
std::vector<Block> gene_blocks(ctrl::Arch arch, int n_hidden, int n_in = ctrl::N_INPUTS);

// ---------------------------------------------------------------- step 2
// Index of the parent chosen by ONE tournament of size k (k drawn WITH replacement).
// k < 1: throw std::invalid_argument.
int select_tournament(const std::vector<Individual>& pop, int k, sim::Rng& rng);

// Index of the parent chosen by truncation: uniformly among the best `fraction` of the population.
// `sorted_pop` is sorted best first. fraction outside (0, 1]: throw std::invalid_argument.
int select_truncation(const std::vector<Individual>& sorted_pop, double fraction, sim::Rng& rng);

// ---------------------------------------------------------------- step 3
// Child genotype from two parent genotypes (rules R1, R2, R3 of section 4.4).
// Different lengths: throw std::invalid_argument.
std::vector<double> crossover(const std::vector<double>& p1, const std::vector<double>& p2, Crossover type,
                              const std::vector<Block>& blocks, bool recurrent_follows_hidden, sim::Rng& rng);

// ---------------------------------------------------------------- step 4
// Provisional Gaussian mutation (to be discussed in Task 4): each gene, with probability `rate`,
// gets a step drawn from N(0, sigma), then is clipped to [-bound, bound].
void mutate(std::vector<double>& genome, double rate, double sigma, double bound, sim::Rng& rng);

// ---------------------------------------------------------------- step 5
// One child: crossover (with probability p_crossover) or copy of p1, then mutation.
// Its family is the family of the parent that gave it the most genes.
Individual make_child(const Individual& p1, const Individual& p2, const Params& p,
                      const std::vector<Block>& blocks, sim::Rng& rng);

// ---------------------------------------------------------------- step 6
// Generational replacement with elitism: the next population (same size), from the current one
// (evaluated, in any order).
std::vector<Individual> next_generation(std::vector<Individual> pop, const Params& p,
                                        const std::vector<Block>& blocks, sim::Rng& rng);

// ---------------------------------------------------------------- step 7
// Evaluate one individual on the layouts of this generation: sets ind.fitness and ind.terms.
// `sim` is a simulator owned by the calling thread (ea_tools.cpp runs several of them in parallel).
void evaluate(Individual& ind, sim::Simulator& sim, const std::vector<sim::EnvSpec>& envs, int stage,
              const Params& p);

// ---------------------------------------------------------------- step 8
// Stage change of the staged fitness (section 3.5).
struct StageState {
    int stage = 1;                  // 1 ... fit::N_STAGES
    int streak = 0;                 // generations in a row where the best reached the threshold
    int generations_in_stage = 0;
};

// The term watched in each stage (fitness v2): S1 find, S2 out. S3 (last stage): 0.
double stage_term(const fit::Terms& t, int stage);

// Called once per generation with the BEST individual. Returns true if the stage changed.
bool update_stage(StageState& s, const Individual& best, const Params& p);

// ---------------------------------------------------------------- step 9
class RunLog;   // ea_tools.hpp

struct RunResult {
    std::vector<double> best_genome;   // best individual of the last generation
    double best_fitness = 0;
    int final_stage = 1;
    int generations = 0;               // generations actually run
};

// The whole evolutionary loop (Task 5 pseudocode). `log` may be nullptr (no files written).
RunResult run(const Params& p, const sim::Config& cfg, RunLog* log);

}  // namespace ea
