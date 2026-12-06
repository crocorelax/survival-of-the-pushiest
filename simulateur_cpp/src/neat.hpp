// NEAT: NeuroEvolution of Augmenting Topologies (Stanley and Miikkulainen 2002), optional extension of the task
// sheet ("evolve network topology as well as weights and compare with a fixed architecture").
//
// The weights AND the structure evolve. Every network starts minimal (each input and the bias connected to the two
// wheels, no hidden node) and grows by structural mutations: a new connection, or a connection split by a new
// hidden node. The three ideas of NEAT:
//   1. historical markings: every new connection gets an INNOVATION number; the same new connection (same nodes)
//      always gets the same number, so two genomes can be aligned gene by gene for the crossover;
//   2. speciation: genomes are grouped by a compatibility distance (excess, disjoint genes, weight difference), and
//      share the fitness inside their species, so a new structure is not eliminated before its weights are tuned;
//   3. complexification: start minimal, add structure only when it pays.
//
// Everything else is shared with the other runs: the same simulator, fitness, stages (ea::update_stage), layouts,
// parallel evaluation (ea::evaluate_population), validation and logs (ea::RunLog). A genome is turned into the
// flat list of numbers that ctrl::Controller reads for Arch::NEAT (controller.hpp), so best_genome.txt, evaluate and
// the app work unchanged.
//
// Report, Appendix C.1. Written with an AI assistant (report, Appendix E).
#pragma once

#include <map>
#include <utility>
#include <vector>

#include "ea.hpp"
#include "ea_tools.hpp"
#include "fitness.hpp"

namespace neat {

// One connection gene.
struct Conn {
    int in = 0, out = 0;     // node ids (controller.hpp): inputs 0..n_in-1, bias n_in, wheels n_in+1 and n_in+2, hidden >= n_in+3
    double w = 0;
    bool enabled = true;
    int innov = 0;           // innovation number (historical marking)
};

// One genome: its connection genes, sorted by innovation number. Its hidden nodes are the ids used by them.
struct Genome {
    std::vector<Conn> conns;
    double fitness = 0;
    fit::Terms terms;
    int species = -1;
    int hidden_nodes(int n_in) const;        // number of distinct hidden nodes
    int enabled_connections() const;
};

// Innovation numbers and node ids, for the whole run: the same new connection (in, out) always gets the same
// innovation number, and the same split connection gives the same new node id (unless that node is already in
// the genome that splits it again).
struct Innovations {
    int next_innov = 0;
    int next_node = 0;
    std::map<std::pair<int, int>, int> connection;   // (in, out) -> innovation number
    std::map<int, int> split;                        // innovation of the split connection -> id of the new node
    int innovation_of(int in, int out);
};

// The minimal genome: every input and the bias connected to both wheels, weights in [-init_range, init_range].
// Innovation numbers 0 .. 2 (n_in + 1) - 1, the same in every genome.
Genome minimal_genome(int n_in, const ea::Params& p, sim::Rng& rng, Innovations& inn);

// Mutations of a child (probabilities in ea::Params, neat_*): weights (perturbation or new value), new connection,
// new node, switch a connection on/off.
void mutate(Genome& g, int n_in, const ea::Params& p, Innovations& inn, sim::Rng& rng);
bool add_connection(Genome& g, int n_in, const ea::Params& p, Innovations& inn, sim::Rng& rng);
bool add_node(Genome& g, int n_in, Innovations& inn, sim::Rng& rng);

// Crossover aligned on the innovation numbers: matching genes from either parent at random, disjoint and excess
// genes from the FITTER parent only; a gene disabled in either parent stays disabled with probability 0.75.
Genome crossover(const Genome& fitter, const Genome& other, sim::Rng& rng);

// Compatibility distance: c1 E / N + c2 D / N + c3 W (E excess, D disjoint genes, W mean weight difference of the
// matching genes, N = size of the larger genome, 1 below 20 genes).
double distance(const Genome& a, const Genome& b, const ea::Params& p);

// The genome as the flat list read by ctrl::Controller (Arch::NEAT): hidden node ids renumbered n_in+3, n_in+4, ...
std::vector<double> to_flat(const Genome& g, int n_in);

// The whole run: same contract as ea::run (logs through `log` if not null). Requires p.arch == Arch::NEAT.
ea::RunResult run_neat(const ea::Params& p, const sim::Config& cfg, ea::RunLog* log);

}  // namespace neat
