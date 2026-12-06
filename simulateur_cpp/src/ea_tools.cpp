// Helpers of the evolutionary algorithm (see ea_tools.hpp). Written with an AI assistant.
#include "ea_tools.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <atomic>

namespace ea {

// ---------------------------------------------------------------- configuration
Selection parse_selection(const std::string& s) {
    if (s == "tournament") return Selection::Tournament;
    if (s == "truncation") return Selection::Truncation;
    throw std::invalid_argument("unknown selection: " + s);
}

Crossover parse_crossover(const std::string& s) {
    if (s == "none") return Crossover::None;
    if (s == "uniform_gene") return Crossover::UniformGene;
    if (s == "uniform_block") return Crossover::UniformBlock;
    if (s == "block_wheels_together") return Crossover::BlockWheelsTogether;
    throw std::invalid_argument("unknown crossover: " + s);
}

std::string to_string(Selection s) { return s == Selection::Tournament ? "tournament" : "truncation"; }

std::string to_string(Crossover c) {
    switch (c) {
    case Crossover::None: return "none";
    case Crossover::UniformGene: return "uniform_gene";
    case Crossover::UniformBlock: return "uniform_block";
    case Crossover::BlockWheelsTogether: return "block_wheels_together";
    }
    return "?";
}

static const char* arch_name(ctrl::Arch a) {
    return a == ctrl::Arch::A ? "A" : a == ctrl::Arch::B ? "B" : a == ctrl::Arch::C ? "C" : a == ctrl::Arch::D ? "D" : "NEAT";
}

// Minimal reader for the "ea" object of the configuration file: "key": number | true | false | "text".
bool load_params(const std::string& path, Params& p, std::vector<std::string>* unknown) {
    std::ifstream f(path);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string s = ss.str();
    size_t start = s.find("\"ea\"");
    if (start == std::string::npos) return true;              // no "ea" section: defaults
    start = s.find('{', start);
    if (start == std::string::npos) return true;
    int depth = 0;
    size_t end = start;
    for (; end < s.size(); ++end) {
        if (s[end] == '{') ++depth;
        if (s[end] == '}' && --depth == 0) break;
    }
    const std::string body = s.substr(start + 1, end - start - 1);
    size_t i = 0;
    auto skip = [&] { while (i < body.size() && std::isspace((unsigned char)body[i])) ++i; };
    while ((i = body.find('"', i)) != std::string::npos) {
        size_t e = body.find('"', i + 1);
        if (e == std::string::npos) break;
        std::string key = body.substr(i + 1, e - i - 1);
        i = e + 1;
        skip();
        if (i >= body.size() || body[i] != ':') continue;
        ++i;
        skip();
        std::string text;
        double num = 0;
        if (body[i] == '"') {
            size_t q = body.find('"', i + 1);
            text = body.substr(i + 1, q - i - 1);
            i = q + 1;
        } else if (body.compare(i, 4, "true") == 0) { num = 1; i += 4; }
        else if (body.compare(i, 5, "false") == 0) { num = 0; i += 5; }
        else {
            size_t j = i;
            while (j < body.size() && (std::isdigit((unsigned char)body[j]) || std::string("+-.eE").find(body[j]) != std::string::npos)) ++j;
            if (j == i) continue;
            num = std::stod(body.substr(i, j - i));
            i = j;
        }
        if (key.rfind("_", 0) == 0) continue;                     // "_comment" and the like
        if (key == "arch") p.arch = ctrl::parse_arch(text);
        else if (key == "n_hidden") p.n_hidden = int(num);
        else if (key == "init_range") p.init_range = num;
        else if (key == "gene_bound") p.gene_bound = num;
        else if (key == "pop_size") p.pop_size = int(num);
        else if (key == "generations") p.generations = int(num);
        else if (key == "episodes") p.episodes = int(num);
        else if (key == "selection") p.selection = parse_selection(text);
        else if (key == "tournament_k") p.tournament_k = int(num);
        else if (key == "truncation_fraction") p.truncation_fraction = num;
        else if (key == "elites") p.elites = int(num);
        else if (key == "crossover") p.crossover = parse_crossover(text);
        else if (key == "p_crossover") p.p_crossover = num;
        else if (key == "recurrent_follows_hidden") p.recurrent_follows_hidden = num != 0;
        else if (key == "mutation_rate") p.mutation_rate = num;
        else if (key == "mutation_sigma") p.mutation_sigma = num;
        else if (key == "w_wall") p.w_wall = num;
        else if (key == "w_reverse") p.w_reverse = num;
        else if (key == "stage_threshold") p.stage_threshold = num;
        else if (key == "stage_patience") p.stage_patience = int(num);
        else if (key == "stage_max_generations") p.stage_max_generations = int(num);
        else if (key == "validation_size") p.validation_size = int(num);
        else if (key == "validation_seed") p.validation_seed = uint64_t(num);
        else if (key == "validation_every") p.validation_every = int(num);
        else if (key == "islands") p.islands = int(num);
        else if (key == "migration_interval") p.migration_interval = int(num);
        else if (key == "seed") p.seed = uint64_t(num);
        else if (key == "threads") p.threads = int(num);
        else if (key == "start_stage") p.start_stage = int(num);
        else if (key == "evolve_plate") p.evolve_plate = num != 0;
        else if (key == "algorithm") {
            if (text != "neat" && text != "ga") throw std::invalid_argument("algorithm: \"ga\" or \"neat\"");
            p.neat = text == "neat";
        }
        else if (key == "neat_c1") p.neat_c1 = num;
        else if (key == "neat_c2") p.neat_c2 = num;
        else if (key == "neat_c3") p.neat_c3 = num;
        else if (key == "neat_delta") p.neat_delta = num;
        else if (key == "neat_delta_step") p.neat_delta_step = num;
        else if (key == "neat_target_species") p.neat_target_species = int(num);
        else if (key == "neat_p_crossover") p.neat_p_crossover = num;
        else if (key == "neat_p_interspecies") p.neat_p_interspecies = num;
        else if (key == "neat_p_weight") p.neat_p_weight = num;
        else if (key == "neat_weight_sigma") p.neat_weight_sigma = num;
        else if (key == "neat_p_weight_replace") p.neat_p_weight_replace = num;
        else if (key == "neat_p_add_connection") p.neat_p_add_connection = num;
        else if (key == "neat_p_add_node") p.neat_p_add_node = num;
        else if (key == "neat_p_toggle") p.neat_p_toggle = num;
        else if (key == "neat_recurrent") p.neat_recurrent = num != 0;
        else if (key == "neat_survival") p.neat_survival = num;
        else if (key == "neat_elite_min") p.neat_elite_min = int(num);
        else if (key == "neat_stagnation") p.neat_stagnation = int(num);
        else if (key == "plate_length_max") p.plate_length_max = num;
        else if (key == "plate_bend_max_deg") p.plate_bend_max_deg = num;
        else if (unknown) unknown->push_back(key);
    }
    return true;
}

bool is_param_key(const std::string& key) {
    static const char* keys[] = {"arch", "n_hidden", "init_range", "gene_bound", "pop_size", "generations", "episodes",
                                 "selection", "tournament_k", "truncation_fraction", "elites", "crossover", "p_crossover",
                                 "recurrent_follows_hidden", "mutation_rate", "mutation_sigma", "w_wall", "w_reverse",
                                 "stage_threshold", "stage_patience", "stage_max_generations", "validation_size",
                                 "validation_seed", "validation_every", "seed", "threads", "islands", "start_stage",
                                 "evolve_plate", "plate_length_max", "plate_bend_max_deg", "algorithm", "neat_c1",
                                 "neat_c2", "neat_c3", "neat_delta", "neat_delta_step", "neat_target_species", "neat_p_crossover",
                                 "neat_p_interspecies", "neat_p_weight", "neat_weight_sigma", "neat_p_weight_replace",
                                 "neat_p_add_connection", "neat_p_add_node", "neat_p_toggle", "neat_recurrent",
                                 "neat_survival", "neat_elite_min", "neat_stagnation",
                                 "migration_interval"};
    for (const char* k : keys)
        if (key == k) return true;
    return false;
}

std::string params_json(const Params& p) {
    std::ostringstream o;
    o << "{\n"
      << "  \"arch\": \"" << arch_name(p.arch) << "\",\n"
      << "  \"n_hidden\": " << p.n_hidden << ",\n"
      << "  \"n_inputs\": " << p.n_inputs << ",\n"
      << "  \"init_range\": " << p.init_range << ",\n"
      << "  \"gene_bound\": " << p.gene_bound << ",\n"
      << "  \"pop_size\": " << p.pop_size << ",\n"
      << "  \"generations\": " << p.generations << ",\n"
      << "  \"episodes\": " << p.episodes << ",\n"
      << "  \"selection\": \"" << to_string(p.selection) << "\",\n"
      << "  \"tournament_k\": " << p.tournament_k << ",\n"
      << "  \"truncation_fraction\": " << p.truncation_fraction << ",\n"
      << "  \"elites\": " << p.elites << ",\n"
      << "  \"crossover\": \"" << to_string(p.crossover) << "\",\n"
      << "  \"p_crossover\": " << p.p_crossover << ",\n"
      << "  \"recurrent_follows_hidden\": " << (p.recurrent_follows_hidden ? "true" : "false") << ",\n"
      << "  \"mutation_rate\": " << p.mutation_rate << ",\n"
      << "  \"mutation_sigma\": " << p.mutation_sigma << ",\n"
      << "  \"w_wall\": " << p.w_wall << ",\n"
      << "  \"w_reverse\": " << p.w_reverse << ",\n"
      << "  \"stage_threshold\": " << p.stage_threshold << ",\n"
      << "  \"stage_patience\": " << p.stage_patience << ",\n"
      << "  \"stage_max_generations\": " << p.stage_max_generations << ",\n"
      << "  \"validation_size\": " << p.validation_size << ",\n"
      << "  \"validation_seed\": " << p.validation_seed << ",\n"
      << "  \"validation_every\": " << p.validation_every << ",\n"
      << "  \"islands\": " << p.islands << ",\n"
      << "  \"migration_interval\": " << p.migration_interval << ",\n"
      << "  \"seed\": " << p.seed << ",\n"
      << "  \"start_stage\": " << p.start_stage << ",\n"
      << "  \"evolve_plate\": " << (p.evolve_plate ? "true" : "false") << ",\n"
      << "  \"algorithm\": \"" << (p.neat ? "neat" : "ga") << "\",\n"
      << "  \"neat\": {\"c1\": " << p.neat_c1 << ", \"c2\": " << p.neat_c2 << ", \"c3\": " << p.neat_c3
      << ", \"delta\": " << p.neat_delta << ", \"delta_step\": " << p.neat_delta_step
      << ", \"target_species\": " << p.neat_target_species
      << ", \"p_crossover\": " << p.neat_p_crossover << ", \"p_interspecies\": " << p.neat_p_interspecies
      << ", \"p_weight\": " << p.neat_p_weight << ", \"weight_sigma\": " << p.neat_weight_sigma
      << ", \"p_weight_replace\": " << p.neat_p_weight_replace << ", \"p_add_connection\": " << p.neat_p_add_connection
      << ", \"p_add_node\": " << p.neat_p_add_node << ", \"p_toggle\": " << p.neat_p_toggle
      << ", \"recurrent\": " << (p.neat_recurrent ? "true" : "false") << ", \"survival\": " << p.neat_survival
      << ", \"elite_min\": " << p.neat_elite_min << ", \"stagnation\": " << p.neat_stagnation << "},\n"
      << "  \"plate_length_max\": " << p.plate_length_max << ",\n"
      << "  \"plate_bend_max_deg\": " << p.plate_bend_max_deg << ",\n"
      << "  \"init_genomes\": " << p.init_genomes.size() << ",\n"
      << "  \"threads\": " << p.threads << "\n"
      << "}\n";
    return o.str();
}

// ---------------------------------------------------------------- layouts
// SplitMix64: turns (run seed, generation, k) into well-mixed, independent seeds.
static uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

std::vector<sim::EnvSpec> generation_envs(uint64_t run_seed, int generation, int k, const sim::Config& cfg) {
    std::vector<sim::EnvSpec> envs;
    for (int i = 0; i < k; ++i) {
        // kept below 2^53 so that the seed can be written and read back as a JSON number
        uint64_t s = mix(mix(mix(run_seed) + uint64_t(generation)) + uint64_t(i)) >> 11;
        envs.push_back(sim::generate_env(s, cfg));
    }
    return envs;
}

std::vector<sim::EnvSpec> validation_envs(const Params& p, const sim::Config& cfg) {
    std::vector<sim::EnvSpec> envs;
    for (int i = 0; i < p.validation_size; ++i) envs.push_back(sim::generate_env(p.validation_seed + uint64_t(i), cfg));
    return envs;
}

// ---------------------------------------------------------------- evaluation
static int n_threads(const Params& p) {
    int t = p.threads > 0 ? p.threads : int(std::thread::hardware_concurrency());
    return std::max(1, t);
}

void evaluate_population(std::vector<Individual>& pop, const std::vector<sim::EnvSpec>& envs, int stage,
                         const Params& p, const sim::Config& cfg) {
    const int n = int(pop.size());
    const int t = std::min(n_threads(p), std::max(1, n));
    // Each thread takes the next individual not evaluated yet (some cost much more than others: a robot that
    // stays near the walls needs the contact sub-steps). The result does not depend on which thread evaluates
    // which individual: an episode depends only on the genome and the layout.
    std::atomic<int> next{0};
    auto work = [&](int) {
        sim::Simulator sim(cfg);
        for (int i = next++; i < n; i = next++) {
            if (p.evolve_plate) {                       // each robot has its own plate: its own simulator
                sim::Simulator own(body_config(cfg, pop[i].genome, p));
                evaluate(pop[i], own, envs, stage, p);
            } else {
                evaluate(pop[i], sim, envs, stage, p);
            }
        }
    };
    if (t == 1) { work(0); return; }
    std::vector<std::thread> threads;
    std::mutex m;
    std::exception_ptr error;
    for (int w = 0; w < t; ++w)
        threads.emplace_back([&, w] {
            try { work(w); } catch (...) {
                std::lock_guard<std::mutex> lock(m);
                if (!error) error = std::current_exception();
            }
        });
    for (auto& th : threads) th.join();
    if (error) std::rethrow_exception(error);   // e.g. ctrl::Todo from an unfinished step
}

// ---------------------------------------------------------------- measures
double percent_out(const std::vector<double>& genome, const Params& p, const sim::Config& cfg,
                   const std::vector<sim::EnvSpec>& envs) {
    // the layouts are shared between the threads (each one with its own simulator and controller);
    // the counts are integers, so the result does not depend on the order
    const int n = int(envs.size()), t = std::min(n_threads(p), std::max(1, n));
    std::atomic<int> next{0}, out{0}, total{0};
    auto work = [&] {
        sim::Simulator sim(body_config(cfg, genome, p));
        ctrl::Controller c(network_genes(genome, p), p.arch, p.n_hidden, cfg.n_inputs());
        for (int i = next++; i < n; i = next++) {
            sim::Info info = fit::run_episode(sim, c, envs[i]);
            out += info.buckets_out;
            total += info.n_buckets;
        }
    };
    std::vector<std::thread> threads;
    for (int w = 1; w < t; ++w) threads.emplace_back(work);
    work();
    for (auto& th : threads) th.join();
    return total > 0 ? 100.0 * out / total : 0.0;
}

double diversity(const std::vector<Individual>& pop) {
    if (pop.size() < 2) return 0;
    const size_t G = pop[0].genome.size(), n = pop.size();
    for (const auto& ind : pop)   // NEAT: genomes of different structures, no gene-by-gene measure (see neat.csv)
        if (ind.genome.size() != G) return std::nan("");
    double sum = 0;
    for (size_t i = 0; i < G; ++i) {
        double m = 0, m2 = 0;
        for (const auto& ind : pop) m += ind.genome[i];
        m /= double(n);
        for (const auto& ind : pop) m2 += (ind.genome[i] - m) * (ind.genome[i] - m);
        sum += std::sqrt(m2 / double(n));
    }
    return G ? sum / double(G) : 0;
}

int n_families(const std::vector<Individual>& pop) {
    std::set<int> f;
    for (const auto& ind : pop) f.insert(ind.family);
    return int(f.size());
}

// ---------------------------------------------------------------- evolved plate (morphology)
int n_morph_genes(const Params& p) { return p.evolve_plate ? N_MORPH : 0; }

std::vector<double> network_genes(const std::vector<double>& genome, const Params& p) {
    if (!p.evolve_plate) return genome;
    if (genome.size() < size_t(N_MORPH)) throw std::invalid_argument("genome too short for an evolved plate");
    return std::vector<double>(genome.begin(), genome.end() - N_MORPH);
}

void plate_of(const std::vector<double>& genome, const Params& p, double* length, double* bend_deg) {
    const size_t n = genome.size();
    auto unit = [&](double g) { return std::clamp((g + p.gene_bound) / (2 * p.gene_bound), 0.0, 1.0); };
    *length = p.plate_length_max * unit(genome[n - 2]);
    *bend_deg = p.plate_bend_max_deg * unit(genome[n - 1]);
}

sim::Config body_config(const sim::Config& cfg, const std::vector<double>& genome, const Params& p) {
    if (!p.evolve_plate) return cfg;
    sim::Config c = cfg;
    plate_of(genome, p, &c.plate_length, &c.plate_bend_deg);
    c.plate_enabled = true;                          // a length of 0 means no plate (sim.cpp, plate_present)
    return c;
}

void add_morphology(std::vector<Individual>& pop, std::vector<Block>& blocks, const Params& p, sim::Rng& rng) {
    if (!p.evolve_plate) return;
    const size_t G = size_t(ctrl::genome_length(p.arch, p.n_hidden, p.n_inputs));
    for (auto& ind : pop)
        if (ind.genome.size() == G)
            for (int k = 0; k < N_MORPH; ++k) ind.genome.push_back(rng.uniform(-p.gene_bound, p.gene_bound));
    blocks.push_back({int(G), N_MORPH, BlockKind::Morph, 0});
}

// ---------------------------------------------------------------- initial population from evolved robots
void seed_population(std::vector<Individual>& pop, const Params& p, const std::vector<Block>& blocks, sim::Rng& rng) {
    const int k = int(p.init_genomes.size()), n = int(pop.size());
    if (k == 0) return;
    if (k > n) throw std::invalid_argument("more initial genomes than individuals");
    const size_t G = size_t(ctrl::genome_length(p.arch, p.n_hidden, p.n_inputs));
    for (const auto& g : p.init_genomes)   // with an evolved plate, a robot of a run without it gets plate genes later
        if (g.size() != G && g.size() != G + size_t(n_morph_genes(p)))
            throw std::invalid_argument("an initial genome does not have the length of this architecture");
    for (int i = 0; i < n; ++i) {
        Individual& ind = pop[i];
        ind = Individual();
        const int a = i % k;
        ind.family = a;
        ind.genome = p.init_genomes[a];
        if (i < k) continue;                                    // exact copy
        if (((i - k) / k) % 2 == 1 && k > 1) {                  // child of a and another genome b
            int b = int(rng.integer(0, k - 2));
            if (b >= a) ++b;
            const Crossover type = p.crossover == Crossover::None ? Crossover::BlockWheelsTogether : p.crossover;
            ind.genome = crossover(p.init_genomes[a], p.init_genomes[b], type, blocks, p.recurrent_follows_hidden, rng);
        }
        mutate(ind.genome, p.mutation_rate, p.mutation_sigma, p.gene_bound, rng);
    }
}

// ---------------------------------------------------------------- island model
static bool better(const Individual& a, const Individual& b) { return a.fitness > b.fitness; }

RunResult run_islands(const Params& p, const sim::Config& cfg, RunLog* log) {
    const int n = std::max(1, p.islands), P = p.pop_size;
    if (p.n_inputs != cfg.n_inputs()) throw std::invalid_argument("Params::n_inputs must be cfg.n_inputs()");
    if (!p.init_genomes.empty()) throw std::invalid_argument("--init-from is not available with islands");
    if (p.evolve_plate) throw std::invalid_argument("evolve_plate is not available with islands");
    sim::Rng rng(p.seed);
    const std::vector<Block> blocks = gene_blocks(p.arch, p.n_hidden, p.n_inputs);

    // initial islands: founder i of island k founds family k * P + i
    std::vector<std::vector<Individual>> isl(n, std::vector<Individual>(P));
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < P; ++i) {
            Individual& ind = isl[k][i];
            ind.genome = ctrl::random_genome(p.arch, p.n_hidden, rng, p.init_range, p.n_inputs);
            ind.family = k * P + i;
            ind.island = k;
        }

    // prev_rank[k][j]: rank in the previous logged generation (all islands together) of individual j of the
    // array that was given to next_generation for island k. It turns `parent` (an index in that array) into a
    // rank of the logged population, so that the lineage figure can follow the families.
    std::vector<std::vector<int>> prev_rank(n);
    StageState st;
    RunResult result;
    for (int g = 0; g < p.generations; ++g) {
        const auto envs = generation_envs(p.seed, g, p.episodes, cfg);   // the same layouts on every island
        const int stage = st.stage;

        std::vector<Individual> all;                                      // evaluate all islands at once
        for (auto& v : isl) all.insert(all.end(), v.begin(), v.end());
        evaluate_population(all, envs, stage, p, cfg);
        for (int k = 0, at = 0; k < n; ++k)
            for (int i = 0; i < P; ++i) isl[k][i] = all[at++];
        for (auto& v : isl) std::stable_sort(v.begin(), v.end(), better);

        // one population for the log: all islands, best first; parents turned into ranks of the previous log
        std::vector<std::pair<int, int>> order;                           // (island, index), best first
        for (int k = 0; k < n; ++k)
            for (int i = 0; i < P; ++i) order.push_back({k, i});
        std::stable_sort(order.begin(), order.end(), [&](const std::pair<int, int>& a, const std::pair<int, int>& b) {
            return better(isl[a.first][a.second], isl[b.first][b.second]);
        });
        std::vector<std::vector<int>> rank(n, std::vector<int>(P));
        std::vector<Individual> logged;
        for (size_t r = 0; r < order.size(); ++r) {
            auto [k, i] = order[r];
            rank[k][i] = int(r);
            Individual ind = isl[k][i];
            ind.island = k;
            ind.parent = (g == 0 || ind.parent < 0) ? -1 : prev_rank[k][ind.parent];
            logged.push_back(ind);
        }
        if (log) log->generation(g, stage, logged);
        update_stage(st, logged[0], p);                                   // one curriculum for all the islands
        result.best_genome = logged[0].genome;
        result.best_fitness = logged[0].fitness;
        result.final_stage = stage;
        result.generations = g + 1;
        if (g == p.generations - 1) break;

        // migration: every island receives a copy of the best individual of every other island,
        // which replaces one of its worst individuals
        const bool migrate = n > 1 && p.migration_interval > 0 && (g + 1) % p.migration_interval == 0;
        std::vector<std::vector<Individual>> next_isl(n);   // built aside: the migrants must come from THIS generation
        for (int k = 0; k < n; ++k) {
            std::vector<Individual> arr;
            std::vector<int> ranks;
            const int keep = migrate ? P - (n - 1) : P;
            for (int i = 0; i < keep; ++i) { arr.push_back(isl[k][i]); ranks.push_back(rank[k][i]); }
            if (migrate)
                for (int j = 0; j < n; ++j)
                    if (j != k) { arr.push_back(isl[j][0]); ranks.push_back(rank[j][0]); }
            // next_generation sorts its input (stable): sort here the same way so that indices match
            std::vector<int> idx(arr.size());
            for (size_t i = 0; i < idx.size(); ++i) idx[i] = int(i);
            std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return better(arr[a], arr[b]); });
            std::vector<Individual> sorted;
            prev_rank[k].clear();
            for (int i : idx) { sorted.push_back(arr[i]); prev_rank[k].push_back(ranks[i]); }
            Params pk = p;
            pk.pop_size = P;
            next_isl[k] = next_generation(sorted, pk, blocks, rng);
            for (auto& ind : next_isl[k]) ind.island = k;
        }
        isl = std::move(next_isl);
    }
    if (log) log->finish(result);
    return result;
}

// ---------------------------------------------------------------- logs
static double now_s() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

RunLog::RunLog(const std::string& dir, const Params& p, const sim::Config& cfg, bool verbose, int genome_every)
    : dir_(dir), p_(p), cfg_(cfg), verbose_(verbose), validation_(validation_envs(p, cfg)), genome_every_(genome_every),
      t0_(now_s()) {
    std::filesystem::create_directories(dir_);
    std::ofstream(dir_ + "/params.json") << params_json(p_);
    gen_csv_.open(dir_ + "/generations.csv");
    gen_csv_ << "generation,stage,best_fitness,mean_fitness,best_explore,best_find,best_touch,best_prog,best_out,"
                "best_wall,diversity,n_families,validation_percent_out,seconds";
    if (p_.evolve_plate) gen_csv_ << ",best_plate_length,best_plate_bend,median_plate_length,median_plate_bend";
    gen_csv_ << '\n';
    pop_csv_.open(dir_ + "/population.csv");
    pop_csv_ << "generation,rank,family,parent,fitness,island\n";
    if (!gen_csv_ || !pop_csv_) throw std::runtime_error("cannot write in " + dir_);
    if (genome_every_ > 0) {
        genome_csv_.open(dir_ + "/genomes.csv");
        genome_csv_ << "generation,rank,family,genes...\n";
        genome_csv_ << std::setprecision(6);
    }
}

void RunLog::generation(int g, int stage, const std::vector<Individual>& pop) {
    double mean = 0;
    for (const auto& ind : pop) mean += ind.fitness;
    mean /= double(pop.size());
    const Individual& b = pop.front();
    const bool validate = p_.validation_size > 0 && (g % std::max(1, p_.validation_every) == 0 || g == p_.generations - 1);
    double val = validate ? percent_out(b.genome, p_, cfg_, validation_) : NAN;
    const double t = now_s() - t0_;
    gen_csv_ << g << ',' << stage << ',' << b.fitness << ',' << mean << ',' << b.terms.explore << ',' << b.terms.find
             << ',' << b.terms.touch << ',' << b.terms.prog << ',' << b.terms.out << ',' << b.terms.wall << ','
             << diversity(pop) << ',' << n_families(pop) << ',';
    if (validate) gen_csv_ << val;
    gen_csv_ << ',' << t;
    if (p_.evolve_plate) {                           // shape of the best plate and of the "typical" plate
        std::vector<double> lens, bends;
        for (const auto& ind : pop) {
            double l = 0, bd = 0;
            plate_of(ind.genome, p_, &l, &bd);
            lens.push_back(l);
            bends.push_back(bd);
        }
        std::nth_element(lens.begin(), lens.begin() + lens.size() / 2, lens.end());
        std::nth_element(bends.begin(), bends.begin() + bends.size() / 2, bends.end());
        double bl = 0, bb = 0;
        plate_of(b.genome, p_, &bl, &bb);
        gen_csv_ << ',' << bl << ',' << bb << ',' << lens[lens.size() / 2] << ',' << bends[bends.size() / 2];
    }
    gen_csv_ << '\n';
    gen_csv_.flush();
    for (size_t r = 0; r < pop.size(); ++r)
        pop_csv_ << g << ',' << r << ',' << pop[r].family << ',' << pop[r].parent << ',' << pop[r].fitness << ','
                 << pop[r].island << '\n';
    if (genome_every_ > 0 && (g % genome_every_ == 0 || g == p_.generations - 1))
        for (size_t r = 0; r < pop.size(); ++r) {
            genome_csv_ << g << ',' << r << ',' << pop[r].family;
            for (double x : pop[r].genome) genome_csv_ << ',' << x;
            genome_csv_ << '\n';
        }
    if (verbose_) {
        std::printf("gen %4d  stage %d  best %7.3f  mean %7.3f  families %3d", g, stage, b.fitness, mean, n_families(pop));
        if (validate) std::printf("  validation %5.1f %% out", val);
        std::printf("  (%.0f s)\n", t);
        std::fflush(stdout);
    }
}

void RunLog::finish(const RunResult& r) {
    std::ofstream f(dir_ + "/best_genome.txt");
    f << "# arch " << arch_name(p_.arch) << " hidden " << p_.n_hidden << " inputs " << p_.n_inputs << " genes " << r.best_genome.size();
    if (p_.evolve_plate) {                           // the last 2 genes are the plate: written in clear for the tools
        double len = 0, bend = 0;
        plate_of(r.best_genome, p_, &len, &bend);
        f << " plate " << len << ' ' << bend;
    }
    f
      << " fitness " << r.best_fitness << " stage " << r.final_stage << "\n";
    f << std::setprecision(17);
    for (double x : r.best_genome) f << x << '\n';
    gen_csv_.close();
    pop_csv_.close();
}

}  // namespace ea
