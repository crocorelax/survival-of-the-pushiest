#include "controller.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ctrl {

    Arch parse_arch(const std::string& name) {
        if (name == "A") return Arch::A;
        if (name == "B") return Arch::B;
        if (name == "C") return Arch::C;
        if (name == "D") return Arch::D;
        if (name == "NEAT") return Arch::NEAT;
        throw std::invalid_argument("unknown architecture: " + name);
    }


    int genome_length(Arch arch, int n_hidden, int n_in, int n_out) {

        switch (arch) {
        case Arch::A: return n_out * (n_in + 1);
        case Arch::B: return n_hidden * (n_in + 1) + n_out * (n_hidden + 1);
        case Arch::C: return n_hidden * (n_in + n_hidden + 1) + n_out * (n_hidden + 1);
        case Arch::D: return n_hidden * (n_in + n_out + N_MEMORY + 1) + (n_out + N_MEMORY) * (n_hidden + 1);
        case Arch::NEAT: throw std::invalid_argument("a NEAT genome has no fixed length (src/neat.cpp)");
        }

        throw std::invalid_argument("unknown architecture");
    }

    std::vector<double> random_genome(Arch arch, int n_hidden, sim::Rng& rng, double init_range, int n_in) {

        std::vector<double> w = std::vector<double>(genome_length(arch, n_hidden, n_in), 0);

        for (double& weight : w) {
            weight = rng.uniform(-init_range, init_range);
        }

        return w;
    }

    Weights decode(const std::vector<double>& genome, Arch arch, int n_hidden, int n_in, int n_out) {

        if (genome_length(arch, n_hidden, n_in, n_out) != int(genome.size())) {
            throw std::invalid_argument("the genome has " + std::to_string(genome.size()) + " genes, but this architecture with " +
                                        std::to_string(n_in) + " inputs needs " +
                                        std::to_string(genome_length(arch, n_hidden, n_in, n_out)) +
                                        " (wrong --config for this genome?)");
        }

        switch (arch) {
            case Arch::NEAT:
                throw std::invalid_argument("a NEAT genome is read by the Controller itself (decode_neat)");
            case Arch::A: {
                Weights w;
                w.n_in = n_in;
                w.n_out = n_out;
                w.W_out.resize(n_out * n_in);
                w.b_out.resize(n_out);
                for (int output_n = 0; output_n < n_out; ++output_n) {
                    for (int input = 0; input < n_in; ++input) {
                        w.W_out[output_n * n_in + input] = genome[output_n * (n_in + 1) + input];
                    }
                    w.b_out[output_n] = genome[output_n * (n_in + 1) + n_in];
                }
                return w;
            }
            case Arch::B: {
                Weights w;
                w.n_in = n_in;
                w.n_hidden = n_hidden;
                w.n_out = n_out;
                w.W_in.resize(n_hidden * n_in);
                w.b_h.resize(n_hidden);
                w.W_out.resize(n_out * n_hidden);
                w.b_out.resize(n_out);
                int pos = 0;
                for (int hidden_n = 0; hidden_n < n_hidden; ++hidden_n) {
                    for (int input = 0; input < n_in; ++input) {
                        w.W_in[hidden_n * n_in + input] = genome[pos++];
                    }
                    w.b_h[hidden_n] = genome[pos++];
                }
                for (int output_n = 0; output_n < n_out; ++output_n) {
                    for (int hidden_n = 0; hidden_n < n_hidden; ++hidden_n) {
                        w.W_out[output_n * n_hidden + hidden_n] = genome[pos++];
                    }
                    w.b_out[output_n] = genome[pos++];
                }
                return w;
            }
            case Arch::C: {
                Weights w;
                w.n_in = n_in;
                w.n_hidden = n_hidden;
                w.n_out = n_out;
                w.W_in.resize(n_hidden * n_in);
                w.b_h.resize(n_hidden);
                w.W_rec.resize(n_hidden * n_hidden);
                w.W_out.resize(n_out * n_hidden);
                w.b_out.resize(n_out);
                int pos = 0;
                for (int hidden_n = 0; hidden_n < n_hidden; ++hidden_n) {
                    for (int input = 0; input < n_in; ++input) {
                        w.W_in[hidden_n * n_in + input] = genome[pos++];
                    }
                    w.b_h[hidden_n] = genome[pos++];
                }

                for (int hidden_n = 0; hidden_n < n_hidden; ++hidden_n) {
                    for (int prev_n = 0; prev_n < n_hidden; ++prev_n) {
                        w.W_rec[hidden_n * n_hidden + prev_n] = genome[pos++];
                    }
                }
                for (int output_n = 0; output_n < n_out; ++output_n) {
                    for (int hidden_n = 0; hidden_n < n_hidden; ++hidden_n) {
                        w.W_out[output_n * n_hidden + hidden_n] = genome[pos++];
                    }
                    w.b_out[output_n] = genome[pos++];
                }
            return w;
            }
            case Arch::D: {
                // gene order: block h_j = [n_in input weights, yL(t-1), yR(t-1), m1(t-1), m2(t-1), bias], j = 0 .. H-1,
                // then blocks yL, yR, m1, m2 = [H weights from the hidden layer, bias]
                Weights w;
                w.n_in = n_in;
                w.n_hidden = n_hidden;
                w.n_out = n_out;
                w.n_mem = N_MEMORY;
                const int nz = n_in + n_out + N_MEMORY, n_y = n_out + N_MEMORY;
                w.W_in.resize(n_hidden * nz);
                w.b_h.resize(n_hidden);
                w.W_out.resize(n_y * n_hidden);
                w.b_out.resize(n_y);
                int pos = 0;
                for (int j = 0; j < n_hidden; ++j) {
                    for (int i = 0; i < nz; ++i) w.W_in[j * nz + i] = genome[pos++];
                    w.b_h[j] = genome[pos++];
                }
                for (int o = 0; o < n_y; ++o) {
                    for (int j = 0; j < n_hidden; ++j) w.W_out[o * n_hidden + j] = genome[pos++];
                    w.b_out[o] = genome[pos++];
                }
                return w;
            }
        }

        throw std::invalid_argument("unknown architecture");
    }


    // NEAT (see controller.hpp): reads the connection genes, decides which connections are recurrent, and orders the
    // nodes so that each one is computed after its feed-forward sources. Connections are taken in the order of their
    // innovation numbers; one that would close a loop of feed-forward connections becomes recurrent (it then reads
    // its source at the previous step). So every genome, even a child of two parents, gives a valid network.
    void Controller::decode_neat(const std::vector<double>& g, int n_in) {
        if (g.size() < 3 || int(g[0]) != n_in)
            throw std::invalid_argument("NEAT genome made for another number of inputs (wrong --config?)");
        const int n_hidden = int(g[1]), n_conn = int(g[2]);
        if (n_hidden < 0 || n_conn < 0 || g.size() != size_t(3 + 5 * n_conn))
            throw std::invalid_argument("NEAT genome of the wrong length");
        const int N = n_in + 3 + n_hidden;
        struct Gene { int in, out; double w; bool enabled; double innov; };
        std::vector<Gene> genes;
        for (int k = 0; k < n_conn; ++k) {
            const double* c = &g[3 + 5 * k];
            Gene ge{int(c[0]), int(c[1]), c[2], c[3] != 0, c[4]};
            if (ge.in < 0 || ge.in >= N || ge.out <= n_in || ge.out >= N)
                throw std::invalid_argument("NEAT connection to an unknown node");
            genes.push_back(ge);
        }
        std::stable_sort(genes.begin(), genes.end(), [](const Gene& a, const Gene& b) { return a.innov < b.innov; });

        neat_in_ = n_in;
        neat_ff_.assign(N, {});
        neat_rec_.assign(N, {});
        std::vector<std::vector<int>> next(N);          // feed-forward edges source -> target, for the loop test
        auto reaches = [&](int from, int to) {          // is `to` reachable from `from` through feed-forward edges?
            std::vector<int> stack{from};
            std::vector<char> seen(N, 0);
            while (!stack.empty()) {
                int v = stack.back();
                stack.pop_back();
                if (v == to) return true;
                if (seen[v]) continue;
                seen[v] = 1;
                for (int u : next[v]) stack.push_back(u);
            }
            return false;
        };
        for (const Gene& ge : genes) {
            if (!ge.enabled) continue;
            if (ge.in == ge.out || reaches(ge.out, ge.in)) {
                neat_rec_[ge.out].push_back({ge.in, ge.w});   // would close a loop: recurrent
            } else {
                neat_ff_[ge.out].push_back({ge.in, ge.w});
                next[ge.in].push_back(ge.out);
            }
        }
        // order of computation (Kahn): a node is computed once all its feed-forward sources that are not inputs are
        std::vector<int> waiting(N, 0);
        for (int v = n_in + 1; v < N; ++v)
            for (const auto& e : neat_ff_[v]) waiting[v] += e.src > n_in;
        neat_order_.clear();
        std::vector<int> ready;
        for (int v = n_in + 1; v < N; ++v)
            if (waiting[v] == 0) ready.push_back(v);
        while (!ready.empty()) {
            int v = ready.back();
            ready.pop_back();
            neat_order_.push_back(v);
            for (int u : next[v])
                if (--waiting[u] == 0) ready.push_back(u);
        }
        neat_act_.assign(N, 0.0);
        neat_prev_.assign(N, 0.0);
    }

    Controller::Controller(const std::vector<double>& genome, Arch arch, int n_hidden, int n_in) : arch_(arch) {
        if (arch == Arch::NEAT) {                     // evolved structure (src/neat.cpp)
            decode_neat(genome, n_in);
            w_.n_in = n_in;
            w_.n_out = N_OUTPUTS;
            return;
        }

        // decode the genome into weights
        w_ = decode(genome, arch, n_hidden, n_in);

        // h_ holds the hidden layer.
        // For A, it is empty.
        // For B, it is a workspace (not remembered between steps).
        // For C, it is the memory of the recurrent hidden layer.
        if (arch == Arch::B || arch == Arch::C || arch == Arch::D) {
            h_.assign(w_.n_hidden, 0.0);
        }
        fb_.assign(w_.n_out + w_.n_mem, 0.0);   // D: previous wheel commands and memory (unused by A, B, C)

    }

    void Controller::reset() {

        h_.assign(w_.n_hidden, 0.0); // clear the hidden layer memory for C, and workspace for B
        fb_.assign(w_.n_out + w_.n_mem, 0.0); // D: no previous command, empty memory
        std::fill(neat_act_.begin(), neat_act_.end(), 0.0);   // NEAT: no previous values
        std::fill(neat_prev_.begin(), neat_prev_.end(), 0.0);
    }

    std::array<double, 2> Controller::operator()(const std::vector<double>& obs) {
        //   A: y = tanh(W_out x + b_out)
        //   B: h = tanh(W_in x + b_h), then y = tanh(W_out h + b_out)
        //   C: h = tanh(W_in x + W_rec h(t-1) + b_h), then y = ..., then remember h for the next step

        if (int(obs.size()) != w_.n_in) // a genome evolved with another sensor set: the inputs would be read wrong
            throw std::invalid_argument("the observation has " + std::to_string(obs.size()) + " values but the network has " +
                                        std::to_string(w_.n_in) + " inputs (wrong --config for this genome?)");

        switch (arch_) {

        case Arch::A: {

            std::array<double, 2> y;

            for (int output_n = 0; output_n < w_.n_out; ++output_n) {

                double sum = w_.b_out[output_n];
                for (int input = 0; input < w_.n_in; ++input) {
                    sum += w_.W_out[output_n * w_.n_in + input] * obs[input];
                }

                y[output_n] = std::tanh(sum);
            }

            return y;
        }

        case Arch::B: {

            // compute hidden layer
            for (int hidden_n = 0; hidden_n < w_.n_hidden; ++hidden_n) {

                double sum = w_.b_h[hidden_n];
                for (int input = 0; input < w_.n_in; ++input) {
                    sum += w_.W_in[hidden_n * w_.n_in + input] * obs[input];
                }

                h_[hidden_n] = std::tanh(sum);
            }
            // compute output layer
            std::array<double, 2> y;

            for (int output_n = 0; output_n < w_.n_out; ++output_n) {

                double sum = w_.b_out[output_n];
                for (int hidden_n = 0; hidden_n < w_.n_hidden; ++hidden_n) {
                    sum += w_.W_out[output_n * w_.n_hidden + hidden_n] * h_[hidden_n];
                }
                y[output_n] = std::tanh(sum);
            }

            return y;
        }

        case Arch::C: {

            std::vector<double> temporary_h = h_; // remember the previous hidden layer for the recurrent connection

            // compute hidden layer
            for (int hidden_n = 0; hidden_n < w_.n_hidden; ++hidden_n) {

                double sum = w_.b_h[hidden_n];
                for (int input = 0; input < w_.n_in; ++input) {
                    sum += w_.W_in[hidden_n * w_.n_in + input] * obs[input];
                }

                for (int prev_n = 0; prev_n < w_.n_hidden; ++prev_n) {
                    sum += w_.W_rec[hidden_n * w_.n_hidden + prev_n] * temporary_h[prev_n];
                }

                h_[hidden_n] = std::tanh(sum);
            }
            // compute output layer
            std::array<double, 2> y{};

            for (int output_n = 0; output_n < w_.n_out; ++output_n) {

                double sum = w_.b_out[output_n];
                for (int hidden_n = 0; hidden_n < w_.n_hidden; ++hidden_n) {
                    sum += w_.W_out[output_n * w_.n_hidden + hidden_n] * h_[hidden_n];
                }

                y[output_n] = std::tanh(sum);
            }

            return y;
        }

        case Arch::NEAT: {
            for (int i = 0; i < neat_in_; ++i) neat_act_[i] = obs[i];
            neat_act_[neat_in_] = 1.0;                                     // bias
            for (int v : neat_order_) {
                double sum = 0;
                for (const auto& e : neat_ff_[v]) sum += e.w * neat_act_[e.src];    // this step
                for (const auto& e : neat_rec_[v]) sum += e.w * neat_prev_[e.src];  // previous step
                neat_act_[v] = std::tanh(sum);
            }
            neat_prev_ = neat_act_;
            return {neat_act_[neat_in_ + 1], neat_act_[neat_in_ + 2]};
        }

        case Arch::D: {
            // h = tanh(W_in [x, yL(t-1), yR(t-1), m1(t-1), m2(t-1)] + b_h), then [yL, yR, m1, m2] = tanh(W_out h + b_out);
            // the four outputs are remembered for the next step, only yL and yR drive the wheels
            const int nz = w_.n_in + w_.n_out + w_.n_mem, n_y = w_.n_out + w_.n_mem;
            for (int j = 0; j < w_.n_hidden; ++j) {
                const double* row = &w_.W_in[j * nz];
                double sum = w_.b_h[j];
                for (int i = 0; i < w_.n_in; ++i) sum += row[i] * obs[i];
                for (int k = 0; k < n_y; ++k) sum += row[w_.n_in + k] * fb_[k];
                h_[j] = std::tanh(sum);
            }
            for (int o = 0; o < n_y; ++o) {
                double sum = w_.b_out[o];
                for (int j = 0; j < w_.n_hidden; ++j) sum += w_.W_out[o * w_.n_hidden + j] * h_[j];
                fb_[o] = std::tanh(sum);
            }
            return {fb_[0], fb_[1]};
        }

        }

        throw std::invalid_argument("unknown architecture");
    }

    Controller make_random_controller(Arch arch, int n_hidden, uint64_t seed, double init_range, int n_in) {
        sim::Rng rng(seed);
        return Controller(random_genome(arch, n_hidden, rng, init_range, n_in), arch, n_hidden, n_in);
    }

}
