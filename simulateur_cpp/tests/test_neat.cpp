// Checks for neat.cpp (NEAT) and for the NEAT networks of the controller. Build and run `neat_tests`.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "controller.hpp"
#include "neat.hpp"

using namespace neat;

static int g_fail = 0;
#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) { std::printf("    failed: %s (line %d)\n", #cond, __LINE__); ++g_fail; } \
    } while (0)

static bool near(double a, double b, double tol = 1e-9) { return std::abs(a - b) < tol; }
static const int N_IN = 11;

static ea::Params neat_params() {
    ea::Params p;
    p.arch = ctrl::Arch::NEAT;
    p.neat = true;
    return p;
}

// a hand-made genome: c = {in, out, w, enabled, innov}
static Genome genome(std::vector<Conn> conns) {
    Genome g;
    g.conns = conns;
    return g;
}

// The minimal genome: inputs and bias connected to both wheels; the network is y = tanh(W x + b)
static void minimal_network() {
    auto p = neat_params();
    sim::Rng r(1);
    Innovations inn;
    inn.next_node = N_IN + 3;
    Genome g = minimal_genome(N_IN, p, r, inn);
    CHECK(int(g.conns.size()) == 2 * (N_IN + 1));
    CHECK(g.hidden_nodes(N_IN) == 0);
    Genome g2 = minimal_genome(N_IN, p, r, inn);
    bool same_innov = true;
    for (size_t k = 0; k < g.conns.size(); ++k) same_innov = same_innov && g.conns[k].innov == g2.conns[k].innov;
    CHECK(same_innov);                                           // the same connections: the same numbers
    ctrl::Controller c(to_flat(g, N_IN), ctrl::Arch::NEAT, 0, N_IN);
    std::vector<double> x(N_IN);
    for (int i = 0; i < N_IN; ++i) x[i] = 0.1 * i;
    c.reset();
    auto y = c(x);
    for (int o = 0; o < 2; ++o) {
        double sum = 0;
        for (const auto& k : g.conns)
            if (k.out == N_IN + 1 + o) sum += k.w * (k.in == N_IN ? 1.0 : x[k.in]);
        CHECK(near(y[o], std::tanh(sum)));
    }
}

// Splitting a connection: old one disabled, in -> new (1) and new -> out (old weight); same split = same node
static void add_node_and_innovations() {
    auto p = neat_params();
    sim::Rng r(2);
    Innovations inn;
    inn.next_node = N_IN + 3;
    Genome a = minimal_genome(N_IN, p, r, inn), b = a;
    // only one enabled connection, so both genomes split the same one
    for (size_t k = 1; k < a.conns.size(); ++k) a.conns[k].enabled = b.conns[k].enabled = false;
    CHECK(add_node(a, N_IN, inn, r) && add_node(b, N_IN, inn, r));
    CHECK(int(a.conns.size()) == 2 * (N_IN + 1) + 2 && !a.conns[0].enabled);
    CHECK(a.hidden_nodes(N_IN) == 1);
    bool same = a.conns.size() == b.conns.size();
    for (size_t k = 0; same && k < a.conns.size(); ++k)
        same = a.conns[k].innov == b.conns[k].innov && a.conns[k].in == b.conns[k].in && a.conns[k].out == b.conns[k].out;
    CHECK(same);                                                 // same structural mutation, same genes
    const Conn& in_new = a.conns[a.conns.size() - 2];
    const Conn& new_out = a.conns.back();
    CHECK(near(in_new.w, 1.0) && near(new_out.w, a.conns[0].w) && in_new.out == new_out.in);
}

// Recurrent connection: the output reads its own previous value; reset() empties the memory
static void recurrent_memory() {
    const int yL = N_IN + 1;
    Genome g = genome({{N_IN, yL, 0.5, true, 0}, {yL, yL, 1.0, true, 1}});   // yL = tanh(0.5 + yL(t-1))
    ctrl::Controller c(to_flat(g, N_IN), ctrl::Arch::NEAT, 0, N_IN);
    std::vector<double> x(N_IN, 0.0);
    c.reset();
    double y1 = c(x)[0], y2 = c(x)[0];
    CHECK(near(y1, std::tanh(0.5)) && near(y2, std::tanh(0.5 + y1)));
    c.reset();
    CHECK(near(c(x)[0], y1));
}

// Any loop of connections gives a valid network (one connection becomes recurrent), whatever the genome
static void random_structures_are_valid() {
    auto p = neat_params();
    p.neat_p_add_connection = 0.5;
    p.neat_p_add_node = 0.3;
    sim::Rng r(3);
    Innovations inn;
    inn.next_node = N_IN + 3;
    std::vector<Genome> pop;
    for (int i = 0; i < 6; ++i) pop.push_back(minimal_genome(N_IN, p, r, inn));
    bool ok = true;
    for (int round = 0; round < 60; ++round)
        for (size_t i = 0; i < pop.size(); ++i) {
            mutate(pop[i], N_IN, p, inn, r);
            if (round % 5 == 0) pop[i] = crossover(pop[i], pop[(i + 1) % pop.size()], r);   // may mix loops
            ctrl::Controller c(to_flat(pop[i], N_IN), ctrl::Arch::NEAT, 0, N_IN);
            c.reset();
            std::vector<double> x(N_IN, 0.3);
            for (int t = 0; t < 5; ++t) {
                auto y = c(x);
                ok = ok && std::isfinite(y[0]) && std::abs(y[0]) <= 1 && std::isfinite(y[1]);
            }
        }
    CHECK(ok);
    CHECK(pop[0].hidden_nodes(N_IN) > 0);                        // the structure did grow
    p.neat_recurrent = false;                                    // without recurrence: never a loop
    Genome g = minimal_genome(N_IN, p, r, inn);
    for (int k = 0; k < 200; ++k) {
        add_node(g, N_IN, inn, r);
        add_connection(g, N_IN, p, inn, r);
    }
    bool no_self = true;
    for (const auto& c : g.conns) no_self = no_self && c.in != c.out;
    CHECK(no_self);
}

// Crossover aligned on innovation numbers: matching genes from either parent, the others from the fitter one
static void crossover_alignment() {
    Genome fit = genome({{0, 12, 1.0, true, 0}, {1, 12, 1.0, true, 1}, {2, 12, 1.0, true, 3}});
    Genome other = genome({{0, 12, -1.0, true, 0}, {3, 12, -1.0, true, 2}, {1, 13, -1.0, true, 4}});
    sim::Rng r(5);
    int from_other = 0;
    for (int t = 0; t < 2000; ++t) {
        Genome c = crossover(fit, other, r);
        CHECK(c.conns.size() == 3 && c.conns[0].innov == 0 && c.conns[1].innov == 1 && c.conns[2].innov == 3);
        from_other += c.conns[0].w < 0;                          // only gene 0 is matching
        if (c.conns[1].w < 0 || c.conns[2].w < 0) { CHECK(false); break; }
    }
    CHECK(from_other > 900 && from_other < 1100);                // about half
}

// Compatibility distance
static void compatibility_distance() {
    auto p = neat_params();
    Genome a = genome({{0, 12, 1.0, true, 0}, {1, 12, 1.0, true, 1}, {2, 12, 1.0, true, 2}});
    CHECK(near(distance(a, a, p), 0));
    Genome b = a;
    b.conns[0].w = 2.0;                                          // one weight differs by 1: W = 1/3
    CHECK(near(distance(a, b, p), p.neat_c3 / 3));
    Genome c = genome({{0, 12, 1.0, true, 0}, {2, 12, 1.0, true, 2}, {3, 13, 1.0, true, 5}});
    // genes 1 (a only: disjoint), 5 (c only: excess, beyond a's last innovation 2); N = 1 (small genomes)
    CHECK(near(distance(a, c, p), p.neat_c1 * 1 + p.neat_c2 * 1));
}

// A whole (tiny) run: logs written, and the best genome is read back by the controller as for the other runs
static void tiny_run() {
    auto p = neat_params();
    p.pop_size = 12;
    p.generations = 3;
    p.episodes = 1;
    p.validation_size = 2;
    p.validation_every = 1;
    p.neat_target_species = 3;
    p.threads = 2;
    sim::Config cfg;
    cfg.episode_time = 5;
    const std::string dir = (std::filesystem::temp_directory_path() / "neat_tests_run").string();
    std::filesystem::remove_all(dir);
    ea::RunResult res;
    {
        ea::RunLog log(dir, p, cfg, false);
        res = run_neat(p, cfg, &log);
    }
    CHECK(res.generations == 3);
    CHECK(std::filesystem::exists(dir + "/best_genome.txt") && std::filesystem::exists(dir + "/neat.csv"));
    ctrl::Controller c(res.best_genome, ctrl::Arch::NEAT, 0, N_IN);
    c.reset();
    auto y = c(std::vector<double>(N_IN, 0.2));
    CHECK(std::isfinite(y[0]) && std::isfinite(y[1]));
    ea::RunResult again = run_neat(p, cfg, nullptr);
    CHECK(again.best_genome == res.best_genome);                 // reproducible
    p.arch = ctrl::Arch::B;
    bool refused = false;
    try { run_neat(p, cfg, nullptr); } catch (const std::invalid_argument&) { refused = true; }
    CHECK(refused);
}

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"minimal_network", minimal_network},
        {"add_node_and_innovations", add_node_and_innovations},
        {"recurrent_memory", recurrent_memory},
        {"random_structures_are_valid", random_structures_are_valid},
        {"crossover_alignment", crossover_alignment},
        {"compatibility_distance", compatibility_distance},
        {"tiny_run", tiny_run},
    };
    int ok = 0, failed = 0;
    for (const auto& [name, fn] : tests) {
        int before = g_fail;
        try {
            fn();
            bool good = g_fail == before;
            std::printf("%s %s\n", good ? "ok  " : "FAIL", name);
            (good ? ok : failed)++;
        } catch (const std::exception& e) {
            std::printf("FAIL %s  (exception: %s)\n", name, e.what());
            ++failed;
        }
    }
    std::printf("\n%d ok, %d failed\n", ok, failed);
    return failed ? 1 : 0;
}
