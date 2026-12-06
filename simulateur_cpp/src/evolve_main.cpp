// evolve: runs the evolutionary algorithm headless and writes the logs (ea_tools.hpp, RunLog).
//
//   evolve --config experiments/E1_tournament.json --out results/E1_tournament --seeds 1-5
//
// Options:
//   --config FILE    simulator ("simulator" section) and EA ("ea" section) parameters
//   --out DIR        output directory; with several seeds, one sub-directory seed_<s> per seed
//   --seeds LIST     e.g. 3, or 1-5, or 1,2,7 (default: the "seed" of the configuration file)
//   --threads N      number of threads (default: the configuration file, 0 = all cores)
//   --quiet          no progress line per generation
//   --log-genomes N  also write every genome every N generations (genomes.csv, for tools/plot_species.py)
//   --init-from F1 F2 ...  start from evolved robots (best_genome.txt files) instead of a random population:
//                    exact copies, mutated copies and children of pairs of them (ea_tools.hpp, seed_population)
//   --init-from-top K DIR  same, with the best_genome.txt of the K best seeds of DIR (DIR\seed_*), ranked by
//                    their last VALIDATION score (generations.csv), never by the analysis or test layouts
//   --start-stage N  stage of the first generation (default: the configuration, 1)
//
// Written with an AI assistant (declare it in the report).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "ea.hpp"
#include "ea_tools.hpp"
#include "neat.hpp"

static std::vector<uint64_t> parse_seeds(const std::string& s) {
    std::vector<uint64_t> out;
    size_t i = 0;
    while (i < s.size()) {
        size_t j = s.find(',', i);
        std::string part = s.substr(i, j == std::string::npos ? std::string::npos : j - i);
        size_t dash = part.find('-');
        if (dash != std::string::npos) {
            uint64_t a = std::stoull(part.substr(0, dash)), b = std::stoull(part.substr(dash + 1));
            for (uint64_t k = a; k <= b; ++k) out.push_back(k);
        } else if (!part.empty()) {
            out.push_back(std::stoull(part));
        }
        if (j == std::string::npos) break;
        i = j + 1;
    }
    return out;
}

// A best_genome.txt: header "# arch B hidden 9 inputs 11 genes 128 ...", then one gene per line.
static std::vector<double> read_genome(const std::string& path, const ea::Params& p) {
    std::ifstream f(path);
    std::string header, word, arch = "B";
    int hidden = -1, inputs = -1;
    if (!f || !std::getline(f, header)) throw std::runtime_error("cannot read " + path);
    std::istringstream h(header);
    while (h >> word) {
        if (word == "arch") h >> arch;
        else if (word == "hidden") h >> hidden;
        else if (word == "inputs") h >> inputs;
    }
    if (ctrl::parse_arch(arch) != p.arch || (hidden >= 0 && hidden != p.n_hidden) || (inputs >= 0 && inputs != p.n_inputs))
        throw std::runtime_error(path + ": not the architecture / sensors of this configuration");
    std::vector<double> g;
    double x;
    while (f >> x) g.push_back(x);
    return g;
}

// The best_genome.txt of the k best seeds of a run folder, by last validation score (generations.csv).
static std::vector<std::string> top_seeds(const std::string& dir, int k) {
    std::vector<std::pair<double, std::string>> seeds;
    for (const auto& e : std::filesystem::directory_iterator(dir)) {
        const std::string name = e.path().filename().string();
        if (!e.is_directory() || name.rfind("seed_", 0) != 0) continue;
        std::ifstream f(e.path() / "generations.csv");
        std::string line, header, last_val;
        if (!std::getline(f, header)) continue;
        // column of validation_percent_out
        int col = 0, c = 0;
        {
            std::istringstream h(header);
            std::string cell;
            while (std::getline(h, cell, ',')) {
                if (cell == "validation_percent_out") col = c;
                ++c;
            }
        }
        while (std::getline(f, line)) {
            std::istringstream l(line);
            std::string cell;
            for (int i = 0; i <= col && std::getline(l, cell, ','); ++i) {}
            if (!cell.empty()) last_val = cell;
        }
        const auto genome = (e.path() / "best_genome.txt").string();
        if (!last_val.empty() && std::filesystem::exists(genome)) seeds.push_back({std::stod(last_val), genome});
    }
    std::sort(seeds.begin(), seeds.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    if (int(seeds.size()) < k) throw std::runtime_error("fewer than " + std::to_string(k) + " finished seeds in " + dir);
    std::vector<std::string> out;
    for (int i = 0; i < k; ++i) {
        std::printf("  start from %s (validation %.1f %%)\n", seeds[i].second.c_str(), seeds[i].first);
        out.push_back(seeds[i].second);
    }
    return out;
}

int main(int argc, char** argv) {
    std::string config, out = "results/run";
    std::vector<std::string> init_from;
    int start_stage = -1, top_k = 0;
    std::string top_dir;
    std::string seeds_arg;
    int threads = -1;
    bool quiet = false;
    int log_genomes = 0;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value after %s\n", a.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (a == "--config") config = next();
        else if (a == "--out") out = next();
        else if (a == "--seeds" || a == "--seed") seeds_arg = next();
        else if (a == "--threads") threads = std::stoi(next());
        else if (a == "--quiet") quiet = true;
        else if (a == "--log-genomes") log_genomes = std::stoi(next());
        else if (a == "--init-from") {
            while (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) init_from.push_back(argv[++i]);
        } else if (a == "--init-from-top") {
            const int k = std::stoi(next());
            top_k = k;
            top_dir = next();
        } else if (a == "--start-stage") start_stage = std::stoi(next());
        else { std::fprintf(stderr, "unknown option %s (see the top of evolve_main.cpp)\n", a.c_str()); return 2; }
    }

    sim::Config cfg;
    ea::Params p;
    if (!config.empty()) {
        std::vector<std::string> sim_unknown;
        if (!cfg.load_json(config, &sim_unknown)) { std::fprintf(stderr, "cannot read %s\n", config.c_str()); return 1; }
        // A key that neither the simulator nor the EA knows is a typo, or a configuration written for a newer
        // version of the code: stop, rather than silently running with the default value.
        std::vector<std::string> bad;
        for (const auto& k : sim_unknown)
            if (k.rfind("_", 0) != 0 && k != "simulator" && k != "ea" && !ea::is_param_key(k)) bad.push_back(k);
        std::vector<std::string> unknown;
        ea::load_params(config, p, &unknown);
        for (const auto& k : unknown) bad.push_back("ea." + k);
        if (!bad.empty()) {
            for (const auto& k : bad) std::fprintf(stderr, "error: unknown key in %s: %s\n", config.c_str(), k.c_str());
            std::fprintf(stderr, "Typo, or evolve.exe older than the configuration: rebuild (x64-Release) and run again.\n");
            return 1;
        }
    }
    p.n_inputs = cfg.n_inputs();   // the network has one input per sensor value of this configuration
    if (threads >= 0) p.threads = threads;
    if (start_stage > 0) p.start_stage = start_stage;
    try {
        if (top_k > 0)
            for (const auto& f : top_seeds(top_dir, top_k)) init_from.push_back(f);
        for (const auto& f : init_from) p.init_genomes.push_back(read_genome(f, p));
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    std::vector<uint64_t> seeds = seeds_arg.empty() ? std::vector<uint64_t>{p.seed} : parse_seeds(seeds_arg);

    try {
        for (uint64_t s : seeds) {
            p.seed = s;
            std::string dir = seeds.size() > 1 ? out + "/seed_" + std::to_string(s) : out;
            std::printf("=== run seed %llu -> %s  (arch %s, pop %d%s, K %d, %d generations, %s, crossover %s)\n",
                        (unsigned long long)s, dir.c_str(), p.arch == ctrl::Arch::A ? "A" : p.arch == ctrl::Arch::B ? "B" : p.arch == ctrl::Arch::C ? "C" : p.arch == ctrl::Arch::D ? "D" : "NEAT",
                        p.pop_size, p.islands > 1 ? (" x " + std::to_string(p.islands) + " islands").c_str() : "",
                        p.episodes, p.generations, ea::to_string(p.selection).c_str(), ea::to_string(p.crossover).c_str());
            ea::RunLog log(dir, p, cfg, !quiet, log_genomes);
            if (!init_from.empty()) {                       // which robots the run started from
                std::ofstream list(dir + "/init_from.txt");
                for (const auto& f : init_from) list << f << '\n';
            }
            ea::RunResult r = p.neat          ? neat::run_neat(p, cfg, &log)
                               : p.islands > 1 ? ea::run_islands(p, cfg, &log)
                                               : ea::run(p, cfg, &log);
            std::printf("=== done: best fitness %.3f, stage %d, %d generations\n", r.best_fitness, r.final_stage, r.generations);
        }
    } catch (const ctrl::Todo& e) {
        std::fprintf(stderr, "Not written yet: %s\n", e.what());
        return 3;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
