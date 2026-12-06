// evaluate: plays a saved controller (best_genome.txt written by evolve) on a set of layouts and logs one line
// of metrics per episode (deliverable 4, "evaluation framework"; Task 6, test set).
//
//   evaluate --config experiments\I_B.json --genome-file results\I_B\seed_1\best_genome.txt
//            --layouts 700000-700099 [--time 120] [--out results\eval_I_B_seed1.csv]
//
// Options:
//   --config FILE       the configuration used for evolution (the simulator section: same sensors!)
//   --genome-file FILE  a best_genome.txt (its first line gives the architecture and H)
//   --layouts A-B       layout seeds A to B included (default 700000-700099); also a single seed or a list a,b,c
//   --time T            episode length in simulated seconds (default: the configuration, 60 s)
//   --out FILE          per-episode CSV (default: print only the summary)
//   --buckets N         force N buckets in every layout (e.g. 8, the "many buckets" scenario of Task 7)
//   --trace FILE        also write every step of every episode (robot pose, wheel commands, buckets): trajectories
//   --lesion LIST       switch parts of the network off before playing it (comma list), to see what they are for:
//                         camera   the weights of the camera input (B, C, D)
//                         memory   D: the weights reading m1(t-1), m2(t-1); C: the whole recurrence W_rec
//                         wheels   D: the weights reading yL(t-1), yR(t-1)
//
// Per episode: layout seed, number of buckets, buckets out, all out (0/1), time when the last bucket left
// (empty if not all out), wall hits, time against a wall, robot left the arena, area covered, distance,
// time reversing, wheel odometry forwards / backwards, and the bucket closest to a corner of the arena at the start
// (its distance to the corner, and 1 if it was pushed out).
// Written with an AI assistant (declare it in the report).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "controller.hpp"
#include "fitness.hpp"
#include "sim.hpp"

static std::vector<uint64_t> parse_list(const std::string& s) {
    std::vector<uint64_t> out;
    std::stringstream ss(s);
    std::string part;
    while (std::getline(ss, part, ',')) {
        size_t dash = part.find('-');
        if (dash != std::string::npos) {
            uint64_t a = std::stoull(part.substr(0, dash)), b = std::stoull(part.substr(dash + 1));
            for (uint64_t k = a; k <= b; ++k) out.push_back(k);
        } else if (!part.empty()) {
            out.push_back(std::stoull(part));
        }
    }
    return out;
}

// plate_length >= 0 on return: the robot has an evolved plate ("plate L B" in the header; its last 2 genes are
// removed, they are not network weights).
static bool load_genome(const std::string& path, ctrl::Arch& arch, int& hidden, std::vector<double>& genes,
                        double& plate_length, double& plate_bend) {
    std::ifstream f(path);
    std::string header, word, arch_txt = "B";
    if (!f || !std::getline(f, header)) return false;
    std::istringstream h(header);
    while (h >> word) {
        if (word == "arch") h >> arch_txt;
        else if (word == "hidden") h >> hidden;
        else if (word == "plate") h >> plate_length >> plate_bend;
    }
    arch = ctrl::parse_arch(arch_txt);
    double x;
    while (f >> x) genes.push_back(x);
    if (plate_length >= 0 && genes.size() >= 2) genes.resize(genes.size() - 2);
    return true;
}

// Lesions: the weights of the network that read a given input are set to 0 (genome order of controller.cpp).
static void apply_lesions(std::vector<double>& g, ctrl::Arch arch, int H, int n_in, bool has_camera,
                          const std::string& list) {
    std::stringstream ss(list);
    std::string what;
    while (std::getline(ss, what, ',')) {
        if (what.empty()) continue;
        const int block = arch == ctrl::Arch::D ? n_in + 5 : n_in + 1;   // one hidden neuron: its inputs, then its bias
        if (arch == ctrl::Arch::A || arch == ctrl::Arch::NEAT) throw std::invalid_argument("--lesion: architectures B, C, D only");
        if (what == "camera") {
            if (!has_camera) throw std::invalid_argument("--lesion camera: this configuration has no camera input");
            for (int j = 0; j < H; ++j) g[j * block + n_in - 1] = 0;
        } else if (what == "memory" && arch == ctrl::Arch::D) {
            for (int j = 0; j < H; ++j) g[j * block + n_in + 2] = g[j * block + n_in + 3] = 0;
        } else if (what == "memory" && arch == ctrl::Arch::C) {
            for (int k = 0; k < H * H; ++k) g[H * block + k] = 0;
        } else if (what == "wheels" && arch == ctrl::Arch::D) {
            for (int j = 0; j < H; ++j) g[j * block + n_in] = g[j * block + n_in + 1] = 0;
        } else {
            throw std::invalid_argument("--lesion " + what + ": not available for this architecture");
        }
    }
}

int main(int argc, char** argv) {
    std::string config, genome_file, out, layouts = "700000-700099", trace_file, lesion;
    double time = -1;
    int forced_buckets = -1;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value after %s\n", a.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (a == "--config") config = next();
        else if (a == "--genome-file") genome_file = next();
        else if (a == "--layouts") layouts = next();
        else if (a == "--time") time = std::stod(next());
        else if (a == "--out") out = next();
        else if (a == "--buckets") forced_buckets = std::stoi(next());
        else if (a == "--trace") trace_file = next();
        else if (a == "--lesion") lesion = next();
        else { std::fprintf(stderr, "unknown option %s (see the top of evaluate_main.cpp)\n", a.c_str()); return 2; }
    }
    sim::Config cfg;
    if (!config.empty() && !cfg.load_json(config)) { std::fprintf(stderr, "cannot read %s\n", config.c_str()); return 1; }
    if (time > 0) cfg.episode_time = time;
    ctrl::Arch arch = ctrl::Arch::B;
    int hidden = 9;
    std::vector<double> genes;
    double plate_length = -1, plate_bend = 0;
    if (genome_file.empty() || !load_genome(genome_file, arch, hidden, genes, plate_length, plate_bend)) {
        std::fprintf(stderr, "cannot read the genome file '%s'\n", genome_file.c_str());
        return 1;
    }
    const sim::Config layout_cfg = cfg;              // layouts: generated for the reference robot, as during evolution
    if (plate_length >= 0) {                         // evolved plate: this robot's own body
        cfg.plate_enabled = true;
        cfg.plate_length = plate_length;
        cfg.plate_bend_deg = plate_bend;
        std::printf("evolved plate: length %.3f m, bend %.1f deg\n", plate_length, plate_bend);
    }
    try {
        if (!lesion.empty()) {
            apply_lesions(genes, arch, hidden, cfg.n_inputs(), cfg.camera_input && cfg.cam_sectors == 1, lesion);
            std::printf("lesion: %s\n", lesion.c_str());
        }
        ctrl::Controller c(genes, arch, hidden, cfg.n_inputs());
        sim::Simulator s(cfg);
        std::ofstream trace;
        if (!trace_file.empty()) {
            trace.open(trace_file);
            trace << "layout_seed,t,x,y,theta,left,right";
            for (int k = 0; k < 8; ++k) trace << ",b" << k << "x,b" << k << "y,b" << k << "in";
            trace << '\n';
        }
        std::ofstream csv;
        if (!out.empty()) {
            csv.open(out);
            csv << "layout_seed,n_buckets,buckets_out,all_out,time_all_out,wall_hits,seconds_against_wall,robot_left,"
                   "area_covered,distance,seconds_reversing,distance_forward,distance_backward,corner_bucket_dist,"
                   "corner_bucket_out\n";
        }
        int total = 0, total_out = 0, cleared = 0, left = 0;
        std::vector<double> clear_times;
        for (uint64_t seed : parse_list(layouts)) {
            const sim::EnvSpec env = sim::generate_env(seed, layout_cfg, forced_buckets);
            // the episode, as fit::run_episode, step by step so that it can be traced
            std::vector<double> obs = s.reset(env);
            c.reset();
            std::array<double, 2> wheels{0, 0};
            auto write_step = [&] {
                if (!trace) return;
                trace << seed << ',' << s.t << ',' << s.pos.x << ',' << s.pos.y << ',' << s.theta << ',' << wheels[0]
                      << ',' << wheels[1];
                for (int k = 0; k < 8; ++k) {
                    if (k < int(s.buckets.size())) trace << ',' << s.buckets[k].x << ',' << s.buckets[k].y << ',' << s.active[k];
                    else trace << ",,,";
                }
                trace << '\n';
            };
            write_step();
            while (!s.done) {
                wheels = c(obs);
                obs = s.step(wheels[0], wheels[1]);
                write_step();
            }
            sim::Info info = s.info();
            // bucket closest to a corner of the arena at the start, and did it get out?
            double corner_d = 1e9;
            int corner_k = -1;
            const double L = cfg.arena_size;
            for (size_t k = 0; k < env.buckets.size(); ++k)
                for (sim::Vec2 corner : {sim::Vec2{0, 0}, sim::Vec2{L, 0}, sim::Vec2{0, L}, sim::Vec2{L, L}}) {
                    const double d = (env.buckets[k] - corner).norm();
                    if (d < corner_d) { corner_d = d; corner_k = int(k); }
                }
            const bool corner_out = corner_k >= 0 && !std::isnan(info.bucket_out_times[corner_k]);
            bool all = info.n_buckets > 0 && info.buckets_out == info.n_buckets;
            double t_all = 0;
            for (double t : info.bucket_out_times) t_all = std::max(t_all, std::isnan(t) ? 0.0 : t);
            total += info.n_buckets;
            total_out += info.buckets_out;
            cleared += all;
            left += info.terminated_by == "robot_left";
            if (all) clear_times.push_back(t_all);
            if (csv) {
                csv << seed << ',' << info.n_buckets << ',' << info.buckets_out << ',' << all << ',';
                if (all) csv << t_all;
                csv << ',' << info.wall_hits << ',' << info.steps_touching_wall * cfg.dt << ','
                    << (info.terminated_by == "robot_left") << ',' << info.area_covered << ','
                    << info.distance_travelled << ',' << info.steps_reversing * cfg.dt << ','
                    << info.distance_forward << ',' << info.distance_backward << ',' << corner_d << ',' << corner_out
                    << '\n';
            }
        }
        int n = int(parse_list(layouts).size());
        std::sort(clear_times.begin(), clear_times.end());
        std::printf("%d layouts, %.0f s: %.1f %% of the buckets out, %d / %d layouts fully cleared",
                    n, cfg.episode_time, total ? 100.0 * total_out / total : 0.0, cleared, n);
        if (!clear_times.empty()) std::printf(" (median time %.1f s)", clear_times[clear_times.size() / 2]);
        std::printf(", robot left the arena %d times\n", left);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
