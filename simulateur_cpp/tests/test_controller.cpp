// Checks for controller.cpp, step by step. Build and run `controller_tests`.
//
// While a step is not written yet, its tests print "TODO" instead of failing:
// that is normal. Work step by step until everything says "ok".
//
// The decode tests use a trick: a genome equal to {0, 1, 2, ..., G-1}, so each
// weight contains the NUMBER of its gene, which must match the report
// (section 2.6 and Figures 2.2 to 2.10).
#include <cmath>
#include <cstdio>
#include <functional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "controller.hpp"

using namespace ctrl;

static int g_fail = 0;
#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) { std::printf("    failed: %s (line %d)\n", #cond, __LINE__); ++g_fail; } \
    } while (0)

static const int H = 9;
static bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

static std::vector<double> numbered(int n) {             // {0, 1, 2, ..., n-1}
    std::vector<double> g(n);
    for (int i = 0; i < n; ++i) g[i] = i;
    return g;
}
static bool row_is(const std::vector<double>& M, int n_cols, int row, int first_gene) {
    for (int c = 0; c < n_cols; ++c)
        if (!near(M.at(row * n_cols + c), first_gene + c)) return false;
    return true;
}
template <class F> static bool throws_invalid(F f) {
    try { f(); } catch (const std::invalid_argument&) { return true; } catch (const Todo&) { throw; } catch (...) { return false; }
    return false;
}

// ---------------------------------------------------------------- step 1
static void step1_genome_length() {
    CHECK(genome_length(Arch::A, H) == 24);
    CHECK(genome_length(Arch::B, H) == 128);
    CHECK(genome_length(Arch::C, H) == 209);
    CHECK(genome_length(Arch::B, 4) == 4 * 12 + 2 * 5);
    CHECK(throws_invalid([] { parse_arch("Z"); }));
}

static void step1_random_genome() {
    sim::Rng r0(0), r1(1);
    auto g = random_genome(Arch::C, H, r0, 1.0);
    CHECK(g.size() == 209);
    bool in_range = true;
    for (double v : g) in_range = in_range && v >= -1.0 && v <= 1.0;
    CHECK(in_range);
    std::set<double> distinct(g.begin(), g.end());
    CHECK(distinct.size() == g.size());                      // every gene drawn separately, not one value copied
    CHECK(g != random_genome(Arch::C, H, r1, 1.0));
}

// ---------------------------------------------------------------- step 2
static void step2_decode_A() {
    Weights w = decode(numbered(24), Arch::A, H);
    CHECK(w.W_out.size() == 2 * 11 && w.b_out.size() == 2 && w.W_in.empty());
    CHECK(row_is(w.W_out, 11, 0, 0));                    // block yL: genes 0-10
    CHECK(near(w.b_out[0], 11) && near(w.b_out[1], 23)); // last gene of each block = bias
    CHECK(row_is(w.W_out, 11, 1, 12));                   // block yR starts at gene 12
}

static void step2_decode_B() {
    Weights w = decode(numbered(128), Arch::B, H);
    CHECK(w.W_in.size() == 9 * 11 && w.b_h.size() == 9 && w.W_out.size() == 2 * 9 && w.W_rec.empty());
    CHECK(row_is(w.W_in, 11, 0, 0) && near(w.b_h[0], 11));   // block h1
    CHECK(row_is(w.W_in, 11, 1, 12));                         // block h2 starts at gene 12
    CHECK(near(w.b_h[8], 107));                               // last hidden block ends at gene 107
    CHECK(row_is(w.W_out, 9, 0, 108));                        // block yL
    CHECK(near(w.b_out[0], 117) && near(w.b_out[1], 127));
}

static void step2_decode_C() {
    Weights w = decode(numbered(209), Arch::C, H);
    CHECK(w.W_rec.size() == 9 * 9);
    CHECK(row_is(w.W_in, 11, 0, 0) && near(w.b_h[8], 107));
    CHECK(row_is(w.W_rec, 9, 0, 108));                        // block r1: weights INTO h1
    CHECK(row_is(w.W_rec, 9, 8, 180));                        // block r9
    CHECK(row_is(w.W_out, 9, 0, 189));
    CHECK(near(w.b_out[0], 198) && near(w.b_out[1], 208));
}

static void step2_wrong_length() {
    CHECK(throws_invalid([] { decode(std::vector<double>(100, 0.0), Arch::B, H); }));
}

// ---------------------------------------------------------------- step 3
static void step3_outputs_in_range() {
    for (Arch a : {Arch::A, Arch::B, Arch::C}) {
        sim::Rng r(3);
        Controller c(random_genome(a, H, r, 5.0), a, H);
        c.reset();
        for (int t = 0; t < 50; ++t) {
            std::vector<double> obs(11);
            for (double& v : obs) v = r.uniform(0, 1);
            auto y = c(obs);
            CHECK(y[0] >= -1 && y[0] <= 1 && y[1] >= -1 && y[1] <= 1);
        }
    }
}

static void step3_zero_genome_gives_zero() {
    for (Arch a : {Arch::A, Arch::B, Arch::C}) {
        Controller c(std::vector<double>(genome_length(a, H), 0.0), a, H);
        c.reset();
        auto y = c(std::vector<double>(11, 1.0));
        CHECK(near(y[0], 0) && near(y[1], 0));
    }
}

static void step3_bias_only_A() {
    std::vector<double> g(24, 0.0);
    g[11] = 0.5;                                              // bias of yL
    g[23] = -1.0;                                             // bias of yR
    Controller c(g, Arch::A, H);
    c.reset();
    auto y = c(std::vector<double>(11, 0.0));
    CHECK(near(y[0], std::tanh(0.5)) && near(y[1], std::tanh(-1.0)));
}

static void step3_memory_only_in_C() {
    sim::Rng r(4);
    std::vector<double> obs(11);
    for (double& v : obs) v = r.uniform(0, 1);
    Controller b(random_genome(Arch::B, H, r), Arch::B, H);
    b.reset();
    auto b1 = b(obs), b2 = b(obs);
    CHECK(near(b1[0], b2[0]) && near(b1[1], b2[1]));          // B: same input -> same output
    Controller c(random_genome(Arch::C, H, r), Arch::C, H);
    c.reset();
    auto c1 = c(obs), c2 = c(obs);
    CHECK(!(near(c1[0], c2[0]) && near(c1[1], c2[1])));       // C: the memory changes the second answer
    c.reset();
    auto c3 = c(obs);
    CHECK(near(c3[0], c1[0]) && near(c3[1], c1[1]));          // reset() really clears the memory
}

// Checks the equation of C at the second step: the new h must be computed from the WHOLE previous h
// (h(t-1)), not from a mix of already-updated and old values.
static void step3_C_uses_whole_previous_state() {
    sim::Rng r(5);
    auto g = random_genome(Arch::C, H, r, 1.0);
    std::vector<double> x(11);
    for (double& v : x) v = r.uniform(0, 1);
    Weights w = decode(g, Arch::C, H);
    auto hidden = [&](const std::vector<double>& prev) {     // h_t = tanh(W_in x + W_rec h(t-1) + b_h)
        std::vector<double> h(H);
        for (int j = 0; j < H; ++j) {
            double s = w.b_h[j];
            for (int i = 0; i < 11; ++i) s += w.W_in[j * 11 + i] * x[i];
            for (int k = 0; k < H; ++k) s += w.W_rec[j * H + k] * prev[k];
            h[j] = std::tanh(s);
        }
        return h;
    };
    std::vector<double> h1 = hidden(std::vector<double>(H, 0.0)), h2 = hidden(h1);
    double expected[2];
    for (int k = 0; k < 2; ++k) {
        double s = w.b_out[k];
        for (int j = 0; j < H; ++j) s += w.W_out[k * H + j] * h2[j];
        expected[k] = std::tanh(s);
    }
    Controller c(g, Arch::C, H);
    c.reset();
    c(x);
    auto y = c(x);
    CHECK(std::abs(y[0] - expected[0]) < 1e-12 && std::abs(y[1] - expected[1]) < 1e-12);
}

// ---------------------------------------------------------------- other sensor sets
// 12 IR + 2 light + 1 camera = 15 inputs (experiment J): every function takes n_in.
static void other_number_of_inputs() {
    const int n_in = 15;
    CHECK(genome_length(Arch::B, H, n_in) == 9 * 16 + 2 * 10);
    sim::Rng r(3);
    auto g = random_genome(Arch::B, H, r, 1.0, n_in);
    CHECK(int(g.size()) == 164);
    Controller c(g, Arch::B, H, n_in);
    auto y = c(std::vector<double>(n_in, 0.5));
    CHECK(y[0] >= -1 && y[0] <= 1 && y[1] >= -1 && y[1] <= 1);
    CHECK(throws_invalid([&] { Controller(g, Arch::B, H); }));            // 164 genes read as an 11-input network
    CHECK(throws_invalid([&] { c(std::vector<double>(11, 0.5)); }));      // observation of the wrong size
    Controller m = make_random_controller(Arch::C, H, 7, 1.0, n_in);
    m.reset();
    auto z = m(std::vector<double>(n_in, 0.5));
    CHECK(z[0] >= -1 && z[0] <= 1);
}

// ---------------------------------------------------------------- architecture D (Jordan + 2 memory nodes)
static void archD_genome_and_order() {
    CHECK(genome_length(Arch::D, H) == 9 * (11 + 2 + 2 + 1) + 4 * 10);     // 184
    CHECK(genome_length(Arch::D, H, 10) == 9 * 15 + 40);                     // without the camera input
    CHECK(parse_arch("D") == Arch::D);
    Weights w = decode(numbered(184), Arch::D, H);
    CHECK(w.n_mem == 2 && w.W_in.size() == 9 * 15 && w.b_h.size() == 9 && w.W_out.size() == 4 * 9 && w.b_out.size() == 4);
    CHECK(w.W_in[0] == 0 && w.W_in[14] == 14 && w.b_h[0] == 15);            // block h_0: 11 inputs + 4 feedbacks, then bias
    CHECK(w.W_in[15] == 16 && w.b_h[8] == 9 * 16 - 1);                       // block h_1 starts at gene 16
    CHECK(w.W_out[0] == 144 && w.b_out[0] == 153);                           // block yL
    CHECK(w.W_out[3 * 9] == 174 && w.b_out[3] == 183);                       // block m2 (last)
}

static void archD_remembers_and_resets() {
    // only the memory node m1 drives the hidden layer: h_0 reads m1(t-1) with weight 2, yL copies h_0, m1 is a constant
    std::vector<double> g(184, 0.0);
    const int nz = 15;
    g[0 * (nz + 1) + 11 + 2] = 2.0;           // h_0 <- m1(t-1)
    g[144 + 0] = 1.0;                         // yL <- h_0
    g[144 + 2 * 10 + 9] = 1.5;                // bias of m1: m1 = tanh(1.5) whatever h
    Controller c(g, Arch::D, H);
    std::vector<double> obs(11, 0.3);
    c.reset();
    auto y1 = c(obs);                         // step 1: memory still 0 -> h_0 = 0 -> yL = 0
    auto y2 = c(obs);                         // step 2: m1(t-1) = tanh(1.5) -> yL = tanh(tanh(2 tanh(1.5)))
    CHECK(near(y1[0], 0.0));
    CHECK(near(y2[0], std::tanh(std::tanh(2 * std::tanh(1.5)))));
    c.reset();
    auto y3 = c(obs);
    CHECK(near(y3[0], 0.0));                  // reset() empties the memory
    CHECK(throws_invalid([] { decode(std::vector<double>(128, 0.0), Arch::D, H); }));
}

// ---------------------------------------------------------------- step 4
static void step4_random_controller_is_replayable() {
    std::vector<double> obs(11, 0.5);
    for (Arch a : {Arch::A, Arch::B, Arch::C}) {
        Controller c1 = make_random_controller(a, H, 7, 1.0), c2 = make_random_controller(a, H, 7, 1.0);
        Controller c3 = make_random_controller(a, H, 8, 1.0);
        c1.reset(); c2.reset(); c3.reset();
        auto y1 = c1(obs), y2 = c2(obs), y3 = c3(obs);
        CHECK(near(y1[0], y2[0]) && near(y1[1], y2[1]));          // same seed -> same network
        CHECK(!(near(y1[0], y3[0]) && near(y1[1], y3[1])));       // other seed -> other network
    }
}

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"step1_genome_length", step1_genome_length},
        {"step1_random_genome", step1_random_genome},
        {"step2_decode_A", step2_decode_A},
        {"step2_decode_B", step2_decode_B},
        {"step2_decode_C", step2_decode_C},
        {"step2_wrong_length", step2_wrong_length},
        {"step3_outputs_in_range", step3_outputs_in_range},
        {"step3_zero_genome_gives_zero", step3_zero_genome_gives_zero},
        {"step3_bias_only_A", step3_bias_only_A},
        {"step3_memory_only_in_C", step3_memory_only_in_C},
        {"step3_C_uses_whole_previous_state", step3_C_uses_whole_previous_state},
        {"step4_random_controller_is_replayable", step4_random_controller_is_replayable},
        {"other_number_of_inputs", other_number_of_inputs},
        {"archD_genome_and_order", archD_genome_and_order},
        {"archD_remembers_and_resets", archD_remembers_and_resets},
    };
    int ok = 0, todo = 0, failed = 0;
    for (const auto& [name, fn] : tests) {
        int before = g_fail;
        try {
            fn();
            bool good = g_fail == before;
            std::printf("%s %s\n", good ? "ok  " : "FAIL", name);
            (good ? ok : failed)++;
        } catch (const Todo& e) {
            std::printf("TODO %s  (%s)\n", name, e.what());
            ++todo;
        } catch (const std::exception& e) {
            std::printf("FAIL %s  (exception: %s)\n", name, e.what());
            ++failed;
        }
    }
    std::printf("\n%d ok, %d TODO, %d failed\n", ok, todo, failed);
    return failed ? 1 : 0;
}
