// Helpers of the evolutionary algorithm that are NOT the algorithm itself:
// configuration file, layouts of each generation, parallel evaluation, measures and CSV logs.
//
// Written with an AI assistant (declare it in the report). The team's code calls these functions
// from ea::run (step 9 of ea.cpp); you do not need to modify them.
#pragma once

#include <fstream>
#include <string>
#include <vector>

#include "ea.hpp"

namespace ea {

// ---------------------------------------------------------------- configuration
Selection parse_selection(const std::string& s);   // "tournament" | "truncation"
Crossover parse_crossover(const std::string& s);   // "none" | "uniform_gene" | "uniform_block" | "block_wheels_together"
std::string to_string(Selection s);
std::string to_string(Crossover c);

// Reads the keys of the "ea" section of a JSON configuration file into p (unknown keys are listed in
// `unknown`). Returns false if the file cannot be read. Example: experiments/E1_tournament.json.
bool load_params(const std::string& path, Params& p, std::vector<std::string>* unknown = nullptr);

// The parameters as a JSON object (written next to the logs, so that every run documents itself).
std::string params_json(const Params& p);

// True for a key of the "ea" section (used by evolve to spot keys that nobody understands).
bool is_param_key(const std::string& key);

// ---------------------------------------------------------------- layouts
// The K layouts of one generation. They depend only on (run seed, generation), not on the
// condition: run number s of every condition sees the same layouts (paired seeds, section 4.5).
std::vector<sim::EnvSpec> generation_envs(uint64_t run_seed, int generation, int k, const sim::Config& cfg);

// The fixed validation layouts (seeds validation_seed, validation_seed + 1, ...).
std::vector<sim::EnvSpec> validation_envs(const Params& p, const sim::Config& cfg);

// ---------------------------------------------------------------- initial population from evolved robots
// If p.init_genomes holds k genomes (e.g. the best robot of each of k runs), rebuilds `pop` from them:
//   individuals 0 .. k-1  : exact copies of the k genomes (family i = genome i);
//   then, in turn         : a mutated copy of genome i, and a child of genome i and another genome j != i
//                           (crossover of the configuration, then mutation), family i.
// Uses the team's crossover() and mutate(). Does nothing if p.init_genomes is empty.
void seed_population(std::vector<Individual>& pop, const Params& p, const std::vector<Block>& blocks, sim::Rng& rng);

// ---------------------------------------------------------------- evolved plate (morphology)
constexpr int N_MORPH = 2;            // plate length, plate bend
int n_morph_genes(const Params& p);   // N_MORPH if p.evolve_plate, else 0
// The genes of the network (all of them, or all but the last N_MORPH with an evolved plate).
std::vector<double> network_genes(const std::vector<double>& genome, const Params& p);
// Plate length (m) and bend (deg) coded by the last two genes.
void plate_of(const std::vector<double>& genome, const Params& p, double* length, double* bend_deg);
// The simulator configuration of THIS robot: cfg, with the plate of its genome (cfg itself without evolve_plate).
sim::Config body_config(const sim::Config& cfg, const std::vector<double>& genome, const Params& p);
// With evolve_plate: appends to every genome that does not have them 2 plate genes drawn uniformly in
// [-gene_bound, gene_bound] (the whole range of shapes, from no plate to a long half circle), and adds their
// block (kind Morph, inherited as a whole by the crossover). Does nothing otherwise.
void add_morphology(std::vector<Individual>& pop, std::vector<Block>& blocks, const Params& p, sim::Rng& rng);

// ---------------------------------------------------------------- evaluation
// Evaluates every individual of pop on envs (calls the team's ea::evaluate), in parallel on
// p.threads threads (0 = all cores). Each thread has its own simulator, and the result does not
// depend on the number of threads (each episode has its own noise seed).
void evaluate_population(std::vector<Individual>& pop, const std::vector<sim::EnvSpec>& envs, int stage,
                         const Params& p, const sim::Config& cfg);

// ---------------------------------------------------------------- measures
// Percentage of buckets pushed out by one genotype on a set of layouts (100 * sum out / sum N).
double percent_out(const std::vector<double>& genome, const Params& p, const sim::Config& cfg,
                   const std::vector<sim::EnvSpec>& envs);

// Diversity of the population (M3): mean over the genes of the standard deviation of the gene.
double diversity(const std::vector<Individual>& pop);

// Number of different families still present (lineage figure).
int n_families(const std::vector<Individual>& pop);

// ---------------------------------------------------------------- island model
// Several populations ("islands") evolve side by side with the team's operators (next_generation, update_stage,
// ...) and exchange their best individuals every p.migration_interval generations. The log sees ONE population
// (all the islands together, sorted best first), so every figure works unchanged. Families: founder i of
// island k has family k * pop_size + i. Used by evolve when p.islands > 1.
RunResult run_islands(const Params& p, const sim::Config& cfg, RunLog* log);

// ---------------------------------------------------------------- logs
// Writes, in directory `dir` (created if needed):
//   params.json      the parameters of the run
//   generations.csv  one line per generation: stage, best / mean fitness, terms of the best,
//                    diversity, number of families, validation % out (every validation_every gens)
//   population.csv   one line per individual and per generation: rank, family, parent, fitness
//   best_genome.txt  the best genotype of the last generation (one gene per line)
//   genomes.csv      (only if genome_every > 0) every genome every genome_every generations and at the last one:
//                    generation, rank, family, then the genes (genetic families, tools/plot_species.py)
class RunLog {
public:
    RunLog(const std::string& dir, const Params& p, const sim::Config& cfg, bool verbose = true, int genome_every = 0);

    // Call once per generation, AFTER the population was evaluated and sorted best first.
    void generation(int g, int stage, const std::vector<Individual>& sorted_pop);

    // Call at the end of the run.
    void finish(const RunResult& r);

    const std::string& dir() const { return dir_; }   // the output folder of the run

private:
    std::string dir_;
    Params p_;
    sim::Config cfg_;
    bool verbose_;
    std::vector<sim::EnvSpec> validation_;
    std::ofstream gen_csv_, pop_csv_, genome_csv_;
    int genome_every_ = 0;
    double t0_ = 0;
};

}  // namespace ea
