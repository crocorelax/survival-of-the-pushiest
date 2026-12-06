// Checks for ea.cpp, step by step. Build and run `ea_tests`.
//
// While a step is not written yet, its tests print "TODO" instead of failing.
// The random operators (selection, crossover, mutation) are checked statistically: they are run
// thousands of times and the frequencies are compared with the probabilities of the report
// (e.g. Figure 4.1), with a tolerance.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "ea.hpp"
#include "ea_tools.hpp"

using namespace ea;

static int g_fail = 0;
#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) { std::printf("    failed: %s (line %d)\n", #cond, __LINE__); ++g_fail; } \
    } while (0)

static bool near(double a, double b, double tol = 1e-9) { return std::abs(a - b) < tol; }
template <class F> static bool throws_invalid(F f) {
    try { f(); } catch (const std::invalid_argument&) { return true; } catch (const ctrl::Todo&) { throw; } catch (...) { return false; }
    return false;
}

// A population whose fitness values are given (genome: one gene = the index, to recognise them).
static std::vector<Individual> population(const std::vector<double>& fitness) {
    std::vector<Individual> pop(fitness.size());
    for (size_t i = 0; i < fitness.size(); ++i) {
        pop[i].fitness = fitness[i];
        pop[i].genome = {double(i)};
        pop[i].family = int(i);
    }
    return pop;
}

// Parents whose genes say where they come from: p1[i] = i >= 0, p2[i] = -1 - i < 0.
static std::vector<double> parent1(int G) { std::vector<double> g(G); for (int i = 0; i < G; ++i) g[i] = i; return g; }
static std::vector<double> parent2(int G) { std::vector<double> g(G); for (int i = 0; i < G; ++i) g[i] = -1.0 - i; return g; }
static bool from_p2(const std::vector<double>& child, int i) { return child[i] < 0; }
static bool block_from_p2(const std::vector<double>& child, const Block& b, bool* uniform) {
    bool first = from_p2(child, b.start);
    *uniform = true;
    for (int i = b.start; i < b.start + b.length; ++i) *uniform = *uniform && from_p2(child, i) == first;
    return first;
}
static const Block& find_block(const std::vector<Block>& bl, BlockKind kind, int neuron) {
    for (const auto& b : bl) if (b.kind == kind && b.neuron == neuron) return b;
    throw std::runtime_error("block not found");
}

// ---------------------------------------------------------------- step 1
static void step1_gene_blocks() {
    for (auto arch : {ctrl::Arch::A, ctrl::Arch::B, ctrl::Arch::C}) {
        for (int H : {9, 4}) {
            auto bl = gene_blocks(arch, H);
            int pos = 0, hid = 0, rec = 0, wheel = 0;
            bool contiguous = true;
            for (const auto& b : bl) {
                contiguous = contiguous && b.start == pos && b.length > 0;
                pos += b.length;
                hid += b.kind == BlockKind::Hidden;
                rec += b.kind == BlockKind::Recurrent;
                wheel += b.kind == BlockKind::Wheel;
            }
            CHECK(contiguous);                                   // no hole, no overlap
            CHECK(pos == ctrl::genome_length(arch, H));          // covers the whole genotype
            CHECK(wheel == 2);
            CHECK(hid == (arch == ctrl::Arch::A ? 0 : H));
            CHECK(rec == (arch == ctrl::Arch::C ? H : 0));
        }
    }
    auto a = gene_blocks(ctrl::Arch::A, 9);
    CHECK(a.size() == 2 && a[0].start == 0 && a[0].length == 12 && a[0].neuron == 0 && a[1].start == 12 && a[1].neuron == 1);
    auto b = gene_blocks(ctrl::Arch::B, 9);
    CHECK(b.size() == 11);
    CHECK(b[0].start == 0 && b[0].length == 12 && b[0].kind == BlockKind::Hidden && b[0].neuron == 0);
    CHECK(b[8].start == 96 && b[8].neuron == 8);
    CHECK(b[9].start == 108 && b[9].length == 10 && b[9].kind == BlockKind::Wheel && b[9].neuron == 0);
    CHECK(b[10].start == 118 && b[10].neuron == 1);
    auto c = gene_blocks(ctrl::Arch::C, 9);
    CHECK(c.size() == 20);
    CHECK(c[9].start == 108 && c[9].length == 9 && c[9].kind == BlockKind::Recurrent && c[9].neuron == 0);
    CHECK(c[17].start == 180 && c[17].neuron == 8);
    CHECK(c[18].start == 189 && c[18].kind == BlockKind::Wheel && c[19].start == 199);
    // architecture D: 9 hidden blocks of 11 + 4 + 1 genes, 2 wheel blocks, 2 memory blocks
    auto d = gene_blocks(ctrl::Arch::D, 9);
    CHECK(d.size() == 13 && d[0].length == 16 && d[9].start == 144 && d[9].kind == BlockKind::Wheel);
    CHECK(d[11].kind == BlockKind::Memory && d[11].start == 164 && d[12].neuron == 1);
    CHECK(d.back().start + d.back().length == ctrl::genome_length(ctrl::Arch::D, 9));
    // 15 inputs (12 IR): hidden blocks of 16 genes, still covering the whole genotype
    for (auto arch : {ctrl::Arch::A, ctrl::Arch::B, ctrl::Arch::C}) {
        auto bl = gene_blocks(arch, 9, 15);
        CHECK(bl.back().start + bl.back().length == ctrl::genome_length(arch, 9, 15));
        if (arch != ctrl::Arch::A) CHECK(bl[0].length == 16 && bl[1].start == 16);
        else CHECK(bl[0].length == 16);
    }
}

// ---------------------------------------------------------------- step 2
static void step2a_tournament() {
    // 10 individuals, NEGATIVE fitness, best not at index 0: rank r (1 = best) has fitness -r.
    const int N = 10;
    const int rank_of[N] = {4, 9, 1, 7, 10, 2, 6, 3, 8, 5};
    std::vector<double> f(N);
    for (int i = 0; i < N; ++i) f[i] = -rank_of[i];
    auto pop = population(f);
    sim::Rng rng(7);
    for (int k : {1, 3}) {
        const int draws = 40000;
        std::vector<int> count(N, 0);
        for (int d = 0; d < draws; ++d) {
            int i = select_tournament(pop, k, rng);
            CHECK(i >= 0 && i < N);
            if (i >= 0 && i < N) ++count[i];
        }
        for (int i = 0; i < N; ++i) {
            int r = rank_of[i];
            double expected = (std::pow(N - r + 1, k) - std::pow(N - r, k)) / std::pow(N, k);   // Figure 4.1
            CHECK(near(double(count[i]) / draws, expected, 0.012));
        }
    }
    CHECK(throws_invalid([&] { select_tournament(pop, 0, rng); }));
}

static void step2b_truncation() {
    auto pop = population({5, 4, 3, 2, 1, 0, -1, -2, -3, -4});   // sorted best first
    sim::Rng rng(8);
    std::vector<int> count(10, 0);
    for (int d = 0; d < 20000; ++d) ++count.at(select_truncation(pop, 0.2, rng));
    CHECK(count[0] > 9000 && count[1] > 9000);                     // 0 and 1, about half each
    CHECK(count[0] + count[1] == 20000);                           // never the others
    std::set<int> seen;
    for (int d = 0; d < 2000; ++d) seen.insert(select_truncation(pop, 1.0, rng));
    CHECK(seen.size() == 10);                                      // fraction 1: everybody
    bool only_best = true;
    for (int d = 0; d < 200; ++d) only_best = only_best && select_truncation(pop, 0.01, rng) == 0;
    CHECK(only_best);                                              // at least one parent
    CHECK(throws_invalid([&] { select_truncation(pop, 0.0, rng); }));
    CHECK(throws_invalid([&] { select_truncation(pop, 1.5, rng); }));
}

// ---------------------------------------------------------------- step 3
static void step3_crossover_basics() {
    auto bl = gene_blocks(ctrl::Arch::B, 9);
    const int G = 128;
    auto p1 = parent1(G), p2 = parent2(G);
    sim::Rng rng(3);
    CHECK(crossover(p1, p2, Crossover::None, bl, true, rng) == p1);
    for (auto t : {Crossover::UniformGene, Crossover::UniformBlock, Crossover::BlockWheelsTogether}) {
        bool r3 = true;
        for (int n = 0; n < 50; ++n) {
            auto c = crossover(p1, p2, t, bl, true, rng);
            r3 = r3 && c.size() == size_t(G);
            for (int i = 0; i < G && r3; ++i) r3 = c[i] == p1[i] || c[i] == p2[i];   // rule R3
        }
        CHECK(r3);
    }
    std::vector<double> short_one(G - 1, 0.0);
    CHECK(throws_invalid([&] { crossover(p1, short_one, Crossover::UniformGene, bl, true, rng); }));
}

static void step3_uniform_gene() {
    auto bl = gene_blocks(ctrl::Arch::B, 9);
    const int G = 128;
    auto p1 = parent1(G), p2 = parent2(G);
    sim::Rng rng(4);
    int from2 = 0, total = 0;
    bool some_block_mixed = false;
    for (int n = 0; n < 300; ++n) {
        auto c = crossover(p1, p2, Crossover::UniformGene, bl, true, rng);
        for (int i = 0; i < G; ++i) { from2 += from_p2(c, i); ++total; }
        for (const auto& b : bl) { bool u; block_from_p2(c, b, &u); some_block_mixed = some_block_mixed || !u; }
    }
    CHECK(near(double(from2) / total, 0.5, 0.02));
    CHECK(some_block_mixed);                                       // genes of one neuron from both parents
}

static void step3_block_crossovers() {
    auto bl = gene_blocks(ctrl::Arch::B, 9);
    const int G = 128;
    auto p1 = parent1(G), p2 = parent2(G);
    const Block& yL = find_block(bl, BlockKind::Wheel, 0);
    const Block& yR = find_block(bl, BlockKind::Wheel, 1);
    sim::Rng rng(5);
    for (auto t : {Crossover::UniformBlock, Crossover::BlockWheelsTogether}) {
        bool whole = true, wheels_split = false, wheels_together_always = true;
        std::vector<int> block_from2(bl.size(), 0);
        const int n = 400;
        for (int k = 0; k < n; ++k) {
            auto c = crossover(p1, p2, t, bl, true, rng);
            for (size_t j = 0; j < bl.size(); ++j) {
                bool u;
                block_from2[j] += block_from_p2(c, bl[j], &u);
                whole = whole && u;
            }
            bool l = from_p2(c, yL.start), r = from_p2(c, yR.start);
            wheels_split = wheels_split || l != r;
            wheels_together_always = wheels_together_always && l == r;
        }
        CHECK(whole);                                              // a neuron is never cut in two
        for (size_t j = 0; j < bl.size(); ++j) CHECK(near(double(block_from2[j]) / n, 0.5, 0.1));
        if (t == Crossover::UniformBlock) CHECK(wheels_split);     // X2: yL and yR independent
        else CHECK(wheels_together_always);                        // X3: rule R1
    }
}

static void step3_rule_R2() {
    auto bl = gene_blocks(ctrl::Arch::C, 9);
    const int G = 209;
    auto p1 = parent1(G), p2 = parent2(G);
    sim::Rng rng(6);
    for (bool r2 : {true, false}) {
        bool always_same = true;
        for (int k = 0; k < 200; ++k) {
            auto c = crossover(p1, p2, Crossover::UniformBlock, bl, r2, rng);
            for (int j = 0; j < 9; ++j)
                always_same = always_same && from_p2(c, find_block(bl, BlockKind::Hidden, j).start) ==
                                                 from_p2(c, find_block(bl, BlockKind::Recurrent, j).start);
        }
        if (r2) CHECK(always_same);       // r_j always from the parent of h_j
        else CHECK(!always_same);         // without R2, the memory of a neuron may come from the other parent
    }
}

// ---------------------------------------------------------------- step 4
static void step4_mutate() {
    sim::Rng rng(11);
    std::vector<double> g(1000, 0.3), copy = g;
    mutate(g, 0.0, 0.5, 5.0, rng);
    CHECK(g == copy);                                              // rate 0: nothing changes

    std::vector<double> z(20000, 0.0);
    mutate(z, 1.0, 0.1, 5.0, rng);
    double m = 0, s = 0;
    int changed = 0;
    for (double x : z) { m += x; changed += x != 0.0; }
    m /= z.size();
    for (double x : z) s += (x - m) * (x - m);
    s = std::sqrt(s / z.size());
    CHECK(changed == int(z.size()));                               // rate 1: every gene
    CHECK(near(m, 0.0, 0.005));                                    // steps of mean 0
    CHECK(near(s, 0.1, 0.005));                                    // and standard deviation sigma

    std::vector<double> q(20000, 1.0);
    mutate(q, 0.25, 0.1, 5.0, rng);
    int cq = 0;
    for (double x : q) cq += x != 1.0;
    CHECK(near(double(cq) / q.size(), 0.25, 0.02));                // rate 0.25: a quarter of the genes

    std::vector<double> edge(5000, 4.95);
    mutate(edge, 1.0, 1.0, 5.0, rng);
    bool inside = true, some_at_bound = false;
    for (double x : edge) { inside = inside && x >= -5.0 && x <= 5.0; some_at_bound = some_at_bound || x == 5.0; }
    CHECK(inside);                                                 // genes stay in [-bound, bound]
    CHECK(some_at_bound);                                          // clipped, not drawn again
}

// ---------------------------------------------------------------- step 5
static void step5_make_child() {
    auto bl = gene_blocks(ctrl::Arch::B, 9);
    Individual a, b;
    a.genome = parent1(128); a.family = 3; a.fitness = 2.0;
    b.genome = parent2(128); b.family = 8; b.fitness = 1.0;
    Params p;
    p.mutation_rate = 0.0;

    p.crossover = Crossover::None;
    sim::Rng r1(21), r2(21);
    Individual c = make_child(a, b, p, bl, r1);
    CHECK(c.genome == a.genome && c.family == 3);                  // copy of parent 1
    CHECK(c.fitness == 0.0 && c.terms.out == 0.0);                 // not evaluated yet
    std::vector<double> scratch = a.genome;
    mutate(scratch, p.mutation_rate, p.mutation_sigma, p.gene_bound, r2);
    CHECK(r1.uniform01() == r2.uniform01());                       // no crossover: no extra random draw

    p.crossover = Crossover::UniformBlock;
    p.p_crossover = 0.0;
    sim::Rng r3(22);
    CHECK(make_child(a, b, p, bl, r3).genome == a.genome);         // p_crossover 0: always a copy

    p.p_crossover = 1.0;
    sim::Rng r4(23);
    bool family_rule = true, saw3 = false, saw8 = false;
    for (int k = 0; k < 200; ++k) {
        Individual ch = make_child(a, b, p, bl, r4);
        int n1 = 0;
        for (int i = 0; i < 128; ++i) n1 += ch.genome[i] == a.genome[i];
        int expected = 2 * n1 >= 128 ? 3 : 8;                      // the parent that gave the most genes
        family_rule = family_rule && ch.family == expected;
        saw3 = saw3 || ch.family == 3;
        saw8 = saw8 || ch.family == 8;
    }
    CHECK(family_rule);
    CHECK(saw3 && saw8);

    p.mutation_rate = 1.0;
    p.crossover = Crossover::None;
    sim::Rng r5(24);
    Individual m = make_child(a, b, p, bl, r5);
    int diff = 0;
    for (int i = 0; i < 128; ++i) diff += m.genome[i] != a.genome[i];
    CHECK(diff > 100);                                             // the child is mutated
}

// ---------------------------------------------------------------- step 6
static std::vector<Individual> shuffled_population(int n, int G) {
    std::vector<Individual> pop(n);
    for (int i = 0; i < n; ++i) {
        pop[i].fitness = double((i * 7) % n) - 3.0;                // a permutation of the ranks, some negative
        pop[i].genome.assign(G, double(i));
        pop[i].family = 100 + i;
    }
    return pop;
}

static void step6_next_generation() {
    auto bl = gene_blocks(ctrl::Arch::B, 9);
    auto pop = shuffled_population(12, 128);
    auto sorted = pop;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Individual& x, const Individual& y) { return x.fitness > y.fitness; });
    Params p;
    p.pop_size = 12;
    p.elites = 3;
    p.mutation_rate = 0.0;
    p.crossover = Crossover::None;
    p.selection = Selection::Tournament;
    sim::Rng rng(31);
    auto next = next_generation(pop, p, bl, rng);
    CHECK(next.size() == 12);
    for (int i = 0; i < 3 && i < int(next.size()); ++i)            // elites: the 3 best, unchanged
        CHECK(next[i].genome == sorted[i].genome && next[i].family == sorted[i].family && next[i].parent == i);
    bool lineage_ok = true;
    for (size_t i = 3; i < next.size(); ++i) {
        int r = next[i].parent;
        lineage_ok = lineage_ok && r >= 0 && r < 12 && next[i].genome == sorted[r].genome && next[i].family == sorted[r].family;
    }
    CHECK(lineage_ok);                                             // no crossover, no mutation: copy of the parent

    p.selection = Selection::Truncation;
    p.truncation_fraction = 0.25;                                  // best 3
    p.elites = 0;
    sim::Rng rng2(32);
    auto t = next_generation(pop, p, bl, rng2);
    bool only_top = t.size() == 12;
    for (const auto& ind : t) only_top = only_top && ind.parent >= 0 && ind.parent < 3;
    CHECK(only_top);

    p.pop_size = 8;
    sim::Rng rng3(33);
    CHECK(next_generation(pop, p, bl, rng3).size() == 8);          // size of the NEW population = pop_size

    p.pop_size = 12;
    p.elites = 2;
    p.selection = Selection::Tournament;
    p.crossover = Crossover::UniformBlock;
    p.p_crossover = 1.0;
    p.mutation_rate = 0.1;
    sim::Rng rng4(34), rng5(34);
    auto x = next_generation(pop, p, bl, rng4), y = next_generation(pop, p, bl, rng5);
    bool same = x.size() == y.size(), parent_family = true;
    for (size_t i = 0; i < x.size() && same; ++i) same = x[i].genome == y[i].genome && x[i].family == y[i].family;
    for (const auto& ind : x) parent_family = parent_family && ind.parent >= 0 && ind.family == sorted[ind.parent].family;
    CHECK(same);                                                   // same seed -> same generation
    CHECK(parent_family);                                          // `parent` = the parent that gave the family
}

// ---------------------------------------------------------------- step 7
static void step7_evaluate() {
    sim::Config cfg;
    sim::Simulator s(cfg);
    sim::Rng r(41);
    Params p;
    p.arch = ctrl::Arch::B;
    Individual ind;
    ind.genome = ctrl::random_genome(p.arch, p.n_hidden, r, 2.0);
    std::vector<sim::EnvSpec> envs = {sim::generate_env(50, cfg), sim::generate_env(51, cfg), sim::generate_env(52, cfg)};
    for (int stage = 1; stage <= fit::N_STAGES; ++stage) {
        evaluate(ind, s, envs, stage, p);
        ctrl::Controller c(ind.genome, p.arch, p.n_hidden);
        CHECK(near(ind.fitness, fit::evaluate(s, c, envs, stage, p.w_wall)));   // the mean episode fitness
        fit::Terms m;
        for (const auto& e : envs) {
            fit::Terms t = fit::measure(fit::run_episode(s, c, e));
            m.explore += t.explore / 3; m.find += t.find / 3; m.touch += t.touch / 3;
            m.prog += t.prog / 3; m.out += t.out / 3; m.wall += t.wall / 3;
        }
        CHECK(near(ind.terms.explore, m.explore) && near(ind.terms.find, m.find) && near(ind.terms.touch, m.touch));
        CHECK(near(ind.terms.prog, m.prog) && near(ind.terms.out, m.out) && near(ind.terms.wall, m.wall));
    }
    CHECK(throws_invalid([&] { evaluate(ind, s, {}, 1, p); }));
}

// ---------------------------------------------------------------- step 8
static void step8a_stage_term() {
    // Fitness v2 (report, section 3.10): S1 -> find, S2 -> out, S3 (last stage) -> 0.
    fit::Terms t;
    t.explore = 0.9; t.find = 0.1; t.touch = 0.2; t.prog = 0.3; t.out = 0.4;
    CHECK(near(stage_term(t, 1), 0.1) && near(stage_term(t, 2), 0.4) && near(stage_term(t, 3), 0.0));
    CHECK(throws_invalid([&] { stage_term(t, 0); }));
    CHECK(throws_invalid([&] { stage_term(t, 4); }));
}

static void step8b_update_stage() {
    Params p;
    p.stage_threshold = 0.8;
    p.stage_patience = 3;
    p.stage_max_generations = 60;
    Individual good, bad;
    good.terms.find = 0.9;
    bad.terms.find = 0.5;

    StageState s;
    CHECK(!update_stage(s, good, p) && !update_stage(s, good, p));
    CHECK(update_stage(s, good, p));                               // 3 generations in a row
    CHECK(s.stage == 2 && s.streak == 0 && s.generations_in_stage == 0);

    StageState s2;
    bool changed = false;
    for (const Individual* b : {&good, &good, &bad, &good, &good}) changed = changed || update_stage(s2, *b, p);
    CHECK(!changed && s2.stage == 1);                              // interrupted: the count restarts
    CHECK(update_stage(s2, good, p) && s2.stage == 2);

    StageState s3;
    s3.stage = 2;                                                  // stage 2 watches out, not find
    for (int k = 0; k < 5; ++k) update_stage(s3, good, p);
    CHECK(s3.stage == 2);

    p.stage_max_generations = 5;
    StageState s4;
    int k = 0;
    while (!update_stage(s4, bad, p) && k < 20) ++k;
    CHECK(k == 4 && s4.stage == 2);                                // forced after 5 generations

    StageState s5;
    s5.stage = fit::N_STAGES;
    good.terms.out = 1.0;
    bool moved = false;
    for (int j = 0; j < 10; ++j) moved = moved || update_stage(s5, good, p);
    CHECK(!moved && s5.stage == fit::N_STAGES && s5.generations_in_stage == 10);   // the last stage is never left
}

// ---------------------------------------------------------------- step 9
static std::vector<std::vector<std::string>> read_csv(const std::string& path) {
    std::vector<std::vector<std::string>> rows;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        std::vector<std::string> cells;
        std::stringstream ss(line);
        std::string c;
        while (std::getline(ss, c, ',')) cells.push_back(c);
        rows.push_back(cells);
    }
    return rows;
}

static void step9_run() {
    sim::Config cfg;
    Params p;
    p.arch = ctrl::Arch::A;
    p.pop_size = 6;
    p.generations = 4;
    p.episodes = 1;
    p.elites = 1;
    p.validation_size = 2;
    p.stage_max_generations = 2;                                   // forces a stage change after 2 generations
    p.threads = 2;
    p.seed = 5;
    RunResult a = run(p, cfg, nullptr);
    CHECK(a.generations == 4 && a.best_genome.size() == 24);
    CHECK(a.final_stage == 2);
    p.threads = 1;
    RunResult b = run(p, cfg, nullptr);
    CHECK(a.best_genome == b.best_genome && near(a.best_fitness, b.best_fitness));   // reproducible
    p.seed = 6;
    RunResult c = run(p, cfg, nullptr);
    CHECK(c.best_genome != a.best_genome);                         // another seed, another run

    const std::string dir = (std::filesystem::temp_directory_path() / "ea_tests_run").string();
    std::filesystem::remove_all(dir);
    p.seed = 5;
    {
        RunLog log(dir, p, cfg, false);
        run(p, cfg, &log);
    }
    auto gens = read_csv(dir + "/generations.csv");
    auto pop = read_csv(dir + "/population.csv");
    CHECK(gens.size() == 5 && pop.size() == 25);                   // header + one line per generation / individual
    CHECK(std::filesystem::exists(dir + "/best_genome.txt"));
    if (gens.size() == 5) CHECK(gens[1][1] == "1" && gens[2][1] == "1" && gens[3][1] == "2" && gens[4][1] == "2");
    bool sorted = pop.size() == 25;
    for (size_t i = 2; i < pop.size() && sorted; ++i)
        if (pop[i][0] == pop[i - 1][0]) sorted = std::stod(pop[i][4]) <= std::stod(pop[i - 1][4]);
    CHECK(sorted);                                                 // logged best first
    bool founders = pop.size() == 25;
    for (size_t i = 1; i <= 6 && founders; ++i) founders = pop[i][2] == std::to_string(std::stoi(pop[i][2])) && pop[i][3] == "-1";
    std::set<std::string> fam0;
    for (size_t i = 1; i <= 6 && i < pop.size(); ++i) fam0.insert(pop[i][2]);
    CHECK(founders && fam0.size() == 6);                           // generation 0: 6 families, no parent
}

// evolve --init-from (ea_tools.cpp): the first individuals are the given robots, the others come from them
static void tools_seed_population() {
    Params p;
    p.arch = ctrl::Arch::B;
    p.crossover = Crossover::BlockWheelsTogether;
    sim::Rng r(9);
    for (int i = 0; i < 3; ++i) p.init_genomes.push_back(ctrl::random_genome(p.arch, p.n_hidden, r, 1.0));
    std::vector<Individual> pop(20);
    auto bl = gene_blocks(p.arch, p.n_hidden);
    seed_population(pop, p, bl, r);
    CHECK(pop[0].genome == p.init_genomes[0] && pop[1].genome == p.init_genomes[1] && pop[2].genome == p.init_genomes[2]);
    bool families = true, changed = true;
    for (int i = 0; i < 20; ++i) families = families && pop[i].family == i % 3;
    for (int i = 3; i < 20; ++i) changed = changed && pop[i].genome != p.init_genomes[i % 3];
    CHECK(families);
    CHECK(changed);                                              // mutated copies and children, not clones
    std::vector<Individual> pop2(20);
    p.init_genomes.clear();
    seed_population(pop2, p, bl, r);
    CHECK(pop2[0].genome.empty());                               // no initial genomes: nothing done
}

// evolve_plate (ea_tools.cpp): 2 plate genes at the end of the genome, mapped to a length and a bend
static void tools_morphology() {
    Params p;
    p.arch = ctrl::Arch::B;
    p.evolve_plate = true;
    const int G = ctrl::genome_length(p.arch, p.n_hidden, p.n_inputs);
    sim::Rng r(4);
    std::vector<Individual> pop(6);
    for (auto& ind : pop) ind.genome = ctrl::random_genome(p.arch, p.n_hidden, r, 1.0);
    auto bl = gene_blocks(p.arch, p.n_hidden);
    add_morphology(pop, bl, p, r);
    CHECK(int(pop[0].genome.size()) == G + 2 && int(network_genes(pop[0].genome, p).size()) == G);
    CHECK(bl.back().kind == BlockKind::Morph && bl.back().start == G && bl.back().length == 2);
    std::vector<double> g(G, 0.0);
    g.push_back(-p.gene_bound); g.push_back(p.gene_bound);       // shortest plate, most bent
    double len = 1, bend = 0;
    plate_of(g, p, &len, &bend);
    CHECK(near(len, 0.0) && near(bend, p.plate_bend_max_deg));
    g[G] = 0; g[G + 1] = 0;                                      // middle of the ranges
    plate_of(g, p, &len, &bend);
    CHECK(near(len, p.plate_length_max / 2) && near(bend, p.plate_bend_max_deg / 2));
    sim::Config c = body_config(sim::Config(), g, p);
    CHECK(near(c.plate_length, 0.2) && near(c.plate_bend_deg, 90));
    Individual ind;
    ind.genome = g;
    sim::Simulator s(c);
    std::vector<sim::EnvSpec> envs{sim::generate_env(3, sim::Config())};
    evaluate(ind, s, envs, 1, p);                                // the controller only gets the network genes
    CHECK(std::isfinite(ind.fitness));
    p.evolve_plate = false;
    CHECK(network_genes(g, p).size() == g.size());               // without evolve_plate: nothing removed
}

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"step1_gene_blocks", step1_gene_blocks},
        {"step2a_tournament", step2a_tournament},
        {"step2b_truncation", step2b_truncation},
        {"step3_crossover_basics", step3_crossover_basics},
        {"step3_uniform_gene", step3_uniform_gene},
        {"step3_block_crossovers", step3_block_crossovers},
        {"step3_rule_R2", step3_rule_R2},
        {"step4_mutate", step4_mutate},
        {"step5_make_child", step5_make_child},
        {"step6_next_generation", step6_next_generation},
        {"step7_evaluate", step7_evaluate},
        {"step8a_stage_term", step8a_stage_term},
        {"step8b_update_stage", step8b_update_stage},
        {"step9_run", step9_run},
        {"tools_seed_population", tools_seed_population},
        {"tools_morphology", tools_morphology},
    };
    int ok = 0, todo = 0, failed = 0;
    for (const auto& [name, fn] : tests) {
        int before = g_fail;
        try {
            fn();
            bool good = g_fail == before;
            std::printf("%s %s\n", good ? "ok  " : "FAIL", name);
            (good ? ok : failed)++;
        } catch (const ctrl::Todo& e) {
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
