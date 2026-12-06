// Neural controller (Task 1): genotype -> network -> wheel commands.
//
// Written by the team. Everything here follows the report, section 2:
//   * architectures A, B, C and their equations ........ section 2.2
//   * gene initialisation and bounds .................... section 2.4
//   * decoding steps ..................................... section 2.5
//   * gene order (Figures 2.2 to 2.10) ................... section 2.6
//
// How the simulator uses a controller:
//     std::vector<double> obs = sim.reset(env);        // 11 values in [0, 1]
//     auto wheels = controller(obs);                   // {left, right} in [-1, 1]
//     obs = sim.step(wheels[0], wheels[1]);
//
// Check your work at every step by building and running `controller_tests`.
#pragma once

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

#include "sim.hpp"

namespace ctrl {

constexpr int N_INPUTS = 11;   // default: 8 IR + 2 light + 1 camera. Another sensor set (sim::Config::n_inputs())
                               // gives another n_in: pass it to the functions below.
constexpr int N_OUTPUTS = 2;   // left wheel, right wheel

// Thrown by the parts of the skeleton that are not written yet (the tests show them as "TODO").
struct Todo : std::logic_error {
    using std::logic_error::logic_error;
};

// A: no hidden layer, B: one hidden layer, C: one recurrent hidden layer (Elman),
// D: one hidden layer that also reads, from the previous step, the two wheel commands and two free memory nodes
//    (Jordan network + 2 memory outputs that drive nothing: evolution decides what they remember).
// NEAT: the structure itself evolves (src/neat.cpp). The genome is then a list of connection genes, flattened
//    into numbers so that it travels like the other genomes (best_genome.txt, evaluate, the app):
//      [n_in, H, C,  in_1, out_1, w_1, enabled_1, innovation_1,  ...,  in_C, out_C, w_C, enabled_C, innovation_C]
//    node ids: 0 .. n_in-1 inputs, n_in bias (always 1), n_in+1 and n_in+2 the wheels yL and yR, then the H hidden
//    nodes. Every node except the inputs: y = tanh(sum of w * source). A connection that would close a loop is
//    "recurrent": it reads the value of its source at the previous step (memory), like architecture C.
enum class Arch { A, B, C, D, NEAT };
constexpr int N_MEMORY = 2;    // architecture D: number of memory nodes

// "A", "B", "C", "D" or "NEAT" -> Arch. Anything else: throw std::invalid_argument.
Arch parse_arch(const std::string& name);

// Number of genes G of an architecture (formulas of section 2.2).
// n_hidden = H, ignored for A. With the defaults and H = 9: A -> 24, B -> 128, C -> 209, D -> 9 * (11 + 2 + 2 + 1) +
// (2 + 2) * (9 + 1) = 184.
int genome_length(Arch arch, int n_hidden, int n_in = N_INPUTS, int n_out = N_OUTPUTS);

// Initial genotype: G genes drawn uniformly in [-init_range, init_range] (section 2.4).
// Use rng.uniform(a, b) from sim.hpp.
std::vector<double> random_genome(Arch arch, int n_hidden, sim::Rng& rng, double init_range = 1.0,
                                  int n_in = N_INPUTS);

// The weights of one network. Matrices are stored row by row in a flat vector:
// element (row r, column c) of a matrix with n_cols columns is  M[r * n_cols + c].
struct Weights {
    int n_in = 0, n_hidden = 0, n_out = 0;
    int n_mem = 0;               // D only: memory nodes (extra outputs, read back at the next step)
    std::vector<double> W_in;    // H x n_in : W_in[j * n_in + i] = weight from input x_i into h_j      (empty for A)
                                 // D: H x (n_in + n_out + n_mem), columns = inputs, previous yL yR, previous m1 m2
    std::vector<double> b_h;     // H        : bias of h_j                                                (empty for A)
    std::vector<double> W_rec;   // H x H    : W_rec[j * H + k] = weight from h_k(t-1) into h_j           (C only)
    std::vector<double> W_out;   // n_out x H (B, C) or n_out x n_in (A): weight into wheel k from ...
                                 // D: (n_out + n_mem) x H, rows yL, yR, m1, m2
    std::vector<double> b_out;   // n_out    : bias of each wheel (D: n_out + n_mem, the memory nodes too)
};

// Cut the genotype into weights, in the gene order of section 2.6.
// A genotype of the wrong length: throw std::invalid_argument.
// Tip: keep a position `pos` in the genome and move it forward as you read each block
// (block h_j = 11 weights then 1 bias, etc.).
Weights decode(const std::vector<double>& genome, Arch arch, int n_hidden, int n_in = N_INPUTS,
               int n_out = N_OUTPUTS);

// A working controller built from one genotype. Call reset() at the start of every episode.
class Controller {
public:
    // n_in: number of inputs = sim::Config::n_inputs() (11 with the default sensors).
    Controller(const std::vector<double>& genome, Arch arch, int n_hidden, int n_in = N_INPUTS);

    // Start of an episode: the memory h is set back to 0.
    void reset();

	// Compute the wheel commands from the current observation.
    std::array<double, 2> operator()(const std::vector<double>& obs);

private:
    Arch arch_;
    Weights w_;                  // decoded once in the constructor, not at every step
    std::vector<double> h_;      // hidden layer: memory h(t-1) for C, one-step workspace for B, empty for A
    std::vector<double> fb_;     // D only: yL, yR, m1, m2 of the previous step (0 after reset())

    // NEAT only: the decoded network
    struct NeatInput { int src; double w; };
    int neat_in_ = 0;                                  // number of inputs (the bias is node neat_in_)
    std::vector<int> neat_order_;                      // non-input nodes, each one after all its feed-forward sources
    std::vector<std::vector<NeatInput>> neat_ff_;      // per node: feed-forward inputs (values of this step)
    std::vector<std::vector<NeatInput>> neat_rec_;     // per node: recurrent inputs (values of the previous step)
    std::vector<double> neat_act_, neat_prev_;         // node values at this step and at the previous step
    void decode_neat(const std::vector<double>& genome, int n_in);
};

// A controller whose genome is drawn at random (used by the window app to watch an untrained network).
// The same seed must always give the same genome, so that a run can be replayed:
// create a sim::Rng from `seed`, draw the genome with random_genome(), build the Controller.
Controller make_random_controller(Arch arch, int n_hidden, uint64_t seed, double init_range = 1.0,
                                  int n_in = N_INPUTS);

}  // namespace ctrl
