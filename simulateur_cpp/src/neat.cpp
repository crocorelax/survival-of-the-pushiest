// NEAT, see neat.hpp. Written with an AI assistant (declare it in the report).
#include "neat.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <numeric>
#include <set>
#include <stdexcept>

namespace neat {

// ---------------------------------------------------------------- genome helpers
int Genome::hidden_nodes(int n_in) const {
    std::set<int> h;
    for (const auto& c : conns) {
        if (c.in >= n_in + 3) h.insert(c.in);
        if (c.out >= n_in + 3) h.insert(c.out);
    }
    return int(h.size());
}

int Genome::enabled_connections() const {
    int n = 0;
    for (const auto& c : conns) n += c.enabled;
    return n;
}

int Innovations::innovation_of(int in, int out) {
    const auto key = std::make_pair(in, out);
    auto it = connection.find(key);
    if (it != connection.end()) return it->second;
    connection[key] = next_innov;
    return next_innov++;
}

// keeps the genes sorted by innovation number (the crossover and the distance walk both lists in that order)
static void insert_sorted(Genome& g, const Conn& c) {
    auto it = std::lower_bound(g.conns.begin(), g.conns.end(), c.innov,
                               [](const Conn& a, int v) { return a.innov < v; });
    g.conns.insert(it, c);
}

// every node of the genome, sorted: inputs, bias, wheels, then the hidden nodes its connections use
static std::vector<int> nodes_of(const Genome& g, int n_in) {
    std::set<int> s;
    for (int i = 0; i <= n_in + 2; ++i) s.insert(i);
    for (const auto& c : g.conns) {
        s.insert(c.in);
        s.insert(c.out);
    }
    return {s.begin(), s.end()};
}

static bool has_connection(const Genome& g, int in, int out) {
    for (const auto& c : g.conns)
        if (c.in == in && c.out == out) return true;
    return false;
}

// is `to` reachable from `from` through enabled connections? (a new connection to -> from would close a loop)
static bool reaches(const Genome& g, int from, int to) {
    std::vector<int> stack{from};
    std::set<int> seen;
    while (!stack.empty()) {
        const int v = stack.back();
        stack.pop_back();
        if (v == to) return true;
        if (!seen.insert(v).second) continue;
        for (const auto& c : g.conns)
            if (c.enabled && c.in == v) stack.push_back(c.out);
    }
    return false;
}

// ---------------------------------------------------------------- initial genome
Genome minimal_genome(int n_in, const ea::Params& p, sim::Rng& rng, Innovations& inn) {
    Genome g;
    for (int o = 0; o < 2; ++o)
        for (int i = 0; i <= n_in; ++i) {
            const int out = n_in + 1 + o;
            insert_sorted(g, {i, out, rng.uniform(-p.init_range, p.init_range), true, inn.innovation_of(i, out)});
        }
    return g;
}

// ---------------------------------------------------------------- mutations
bool add_connection(Genome& g, int n_in, const ea::Params& p, Innovations& inn, sim::Rng& rng) {
    const std::vector<int> nodes = nodes_of(g, n_in);
    std::vector<int> targets;                       // anything but an input or the bias
    for (int v : nodes)
        if (v > n_in) targets.push_back(v);
    for (int attempt = 0; attempt < 20; ++attempt) {   // a few tries: most pairs may already be connected
        const int in = nodes[rng.integer(0, int(nodes.size()) - 1)];
        const int out = targets[rng.integer(0, int(targets.size()) - 1)];
        if (has_connection(g, in, out)) continue;
        const bool loop = in == out || reaches(g, out, in);
        if (loop && !p.neat_recurrent) continue;
        insert_sorted(g, {in, out, rng.uniform(-p.init_range, p.init_range), true, inn.innovation_of(in, out)});
        return true;
    }
    return false;
}

bool add_node(Genome& g, int n_in, Innovations& inn, sim::Rng& rng) {
    std::vector<int> enabled;
    for (size_t k = 0; k < g.conns.size(); ++k)
        if (g.conns[k].enabled) enabled.push_back(int(k));
    if (enabled.empty()) return false;
    const Conn old = g.conns[enabled[rng.integer(0, int(enabled.size()) - 1)]];
    // the same split as in another genome gives the same node (same innovation numbers after it), unless this
    // genome already has that node (it split the same connection before): then a new node
    const std::vector<int> nodes = nodes_of(g, n_in);
    int node;
    auto it = inn.split.find(old.innov);
    if (it != inn.split.end() && !std::binary_search(nodes.begin(), nodes.end(), it->second)) {
        node = it->second;
    } else {
        node = inn.next_node++;
        if (it == inn.split.end()) inn.split[old.innov] = node;
    }
    for (auto& c : g.conns)
        if (c.innov == old.innov) c.enabled = false;
    // in -> new (weight 1) and new -> out (old weight): the signal goes on almost as before
    insert_sorted(g, {old.in, node, 1.0, true, inn.innovation_of(old.in, node)});
    insert_sorted(g, {node, old.out, old.w, true, inn.innovation_of(node, old.out)});
    return true;
}

void mutate(Genome& g, int n_in, const ea::Params& p, Innovations& inn, sim::Rng& rng) {
    if (rng.uniform01() < p.neat_p_weight)
        for (auto& c : g.conns) {
            if (rng.uniform01() < p.neat_p_weight_replace) c.w = rng.uniform(-p.init_range, p.init_range);
            else c.w = std::clamp(c.w + rng.normal(0, p.neat_weight_sigma), -p.gene_bound, p.gene_bound);
        }
    if (rng.uniform01() < p.neat_p_add_connection) add_connection(g, n_in, p, inn, rng);
    if (rng.uniform01() < p.neat_p_add_node) add_node(g, n_in, inn, rng);
    if (!g.conns.empty() && rng.uniform01() < p.neat_p_toggle) {
        Conn& c = g.conns[rng.integer(0, int(g.conns.size()) - 1)];
        c.enabled = !c.enabled;
    }
}

// ---------------------------------------------------------------- crossover and distance
Genome crossover(const Genome& fitter, const Genome& other, sim::Rng& rng) {
    std::map<int, const Conn*> by_innov;
    for (const auto& c : other.conns) by_innov[c.innov] = &c;
    Genome child;
    for (const auto& a : fitter.conns) {             // the child has exactly the genes of the fitter parent
        Conn c = a;
        auto it = by_innov.find(a.innov);
        if (it != by_innov.end()) {                  // matching gene: its weight from either parent
            const Conn& b = *it->second;
            if (rng.uniform01() < 0.5) c = b;
            c.enabled = (a.enabled && b.enabled) ? true : rng.uniform01() >= 0.75;
        }
        child.conns.push_back(c);                    // disjoint / excess genes: from the fitter parent only
    }
    return child;
}

double distance(const Genome& a, const Genome& b, const ea::Params& p) {
    const size_t na = a.conns.size(), nb = b.conns.size();
    if (na == 0 && nb == 0) return 0;
    const int max_a = na ? a.conns.back().innov : -1, max_b = nb ? b.conns.back().innov : -1;
    size_t i = 0, j = 0;
    int excess = 0, disjoint = 0, matching = 0;
    double w_diff = 0;
    while (i < na || j < nb) {
        if (j >= nb || (i < na && a.conns[i].innov < b.conns[j].innov)) {
            (a.conns[i].innov > max_b ? excess : disjoint)++;
            ++i;
        } else if (i >= na || b.conns[j].innov < a.conns[i].innov) {
            (b.conns[j].innov > max_a ? excess : disjoint)++;
            ++j;
        } else {
            w_diff += std::abs(a.conns[i].w - b.conns[j].w);
            ++matching;
            ++i;
            ++j;
        }
    }
    double N = double(std::max(na, nb));
    if (N < 20) N = 1;                               // small genomes: no normalisation (Stanley and Miikkulainen 2002)
    return p.neat_c1 * excess / N + p.neat_c2 * disjoint / N + p.neat_c3 * (matching ? w_diff / matching : 0.0);
}

// ---------------------------------------------------------------- genome -> controller
std::vector<double> to_flat(const Genome& g, int n_in) {
    std::map<int, int> id;                           // hidden node id -> n_in+3, n_in+4, ... (sorted, deterministic)
    for (const auto& c : g.conns)
        for (int v : {c.in, c.out})
            if (v >= n_in + 3) id[v] = 0;
    int k = n_in + 3;
    for (auto& kv : id) kv.second = k++;
    auto renumber = [&](int v) { return v >= n_in + 3 ? id[v] : v; };
    std::vector<double> f{double(n_in), double(id.size()), double(g.conns.size())};
    for (const auto& c : g.conns) {
        f.push_back(renumber(c.in));
        f.push_back(renumber(c.out));
        f.push_back(c.w);
        f.push_back(c.enabled ? 1.0 : 0.0);
        f.push_back(c.innov);
    }
    return f;
}

// ---------------------------------------------------------------- the run
namespace {
struct Species {
    int id = 0;
    Genome rep;                                      // representative: a member of the previous generation
    std::vector<int> members;                        // indices in the population of this generation
    double best = -std::numeric_limits<double>::infinity();
    int last_improved = 0;
};
}  // namespace

ea::RunResult run_neat(const ea::Params& p, const sim::Config& cfg, ea::RunLog* log) {
    if (p.arch != ctrl::Arch::NEAT) throw std::invalid_argument("a NEAT run needs \"arch\": \"NEAT\"");
    if (p.n_inputs != cfg.n_inputs()) throw std::invalid_argument("Params::n_inputs must be cfg.n_inputs()");
    if (p.evolve_plate || !p.init_genomes.empty() || p.islands > 1)
        throw std::invalid_argument("not available with NEAT: evolve_plate, --init-from, islands");
    const int n_in = p.n_inputs, P = p.pop_size;
    sim::Rng rng(p.seed);
    Innovations inn;
    inn.next_node = n_in + 3;
    std::vector<Genome> pop;
    for (int i = 0; i < P; ++i) pop.push_back(minimal_genome(n_in, p, rng, inn));

    std::vector<Species> species;
    int next_species = 0;
    double delta = p.neat_delta;
    ea::StageState st;
    ea::RunResult result;
    std::ofstream neat_csv;
    if (log) {
        neat_csv.open(log->dir() + "/neat.csv");
        neat_csv << "generation,n_species,delta,best_hidden_nodes,best_connections,mean_hidden_nodes,mean_connections\n";
    }

    for (int g = 0; g < p.generations; ++g) {
        // 1. evaluation: exactly as the other runs (same layouts, fitness, stage, parallel threads)
        const auto envs = ea::generation_envs(p.seed, g, p.episodes, cfg);
        const int stage = st.stage;
        std::vector<ea::Individual> inds(P);
        for (int i = 0; i < P; ++i) inds[i].genome = to_flat(pop[i], n_in);
        ea::evaluate_population(inds, envs, stage, p, cfg);
        for (int i = 0; i < P; ++i) {
            pop[i].fitness = inds[i].fitness;
            pop[i].terms = inds[i].terms;
        }

        // 2. speciation: first species whose representative is closer than delta, else a new species
        for (auto& s : species) s.members.clear();
        for (int i = 0; i < P; ++i) {
            int found = -1;
            for (size_t k = 0; k < species.size() && found < 0; ++k)
                if (distance(pop[i], species[k].rep, p) < delta) found = int(k);
            if (found < 0) {
                Species s;
                s.id = next_species++;
                s.rep = pop[i];
                s.last_improved = g;
                species.push_back(s);
                found = int(species.size()) - 1;
            }
            species[found].members.push_back(i);
            pop[i].species = species[found].id;
        }
        species.erase(std::remove_if(species.begin(), species.end(), [](const Species& s) { return s.members.empty(); }),
                      species.end());
        // the threshold follows the number of species (too few: lower it, too many: raise it)
        if (int(species.size()) < p.neat_target_species) delta = std::max(p.neat_delta_step, delta - p.neat_delta_step);
        else if (int(species.size()) > p.neat_target_species) delta += p.neat_delta_step;

        // 3. logs (population sorted best first; "family" = species) and stage
        std::vector<int> order(P);
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return pop[a].fitness > pop[b].fitness; });
        std::vector<ea::Individual> sorted(P);
        for (int r = 0; r < P; ++r) {
            sorted[r] = inds[order[r]];
            sorted[r].family = pop[order[r]].species;
            sorted[r].parent = -1;
        }
        if (log) {
            log->generation(g, stage, sorted);
            double mean_h = 0, mean_c = 0;
            for (const auto& ge : pop) {
                mean_h += ge.hidden_nodes(n_in);
                mean_c += ge.enabled_connections();
            }
            const Genome& best = pop[order[0]];
            neat_csv << g << ',' << species.size() << ',' << delta << ',' << best.hidden_nodes(n_in) << ','
                     << best.enabled_connections() << ',' << mean_h / P << ',' << mean_c / P << '\n';
            neat_csv.flush();
        }
        ea::update_stage(st, sorted[0], p);
        result.best_genome = sorted[0].genome;
        result.best_fitness = sorted[0].fitness;
        result.final_stage = stage;
        result.generations = g + 1;
        if (g == p.generations - 1) break;

        // 4. stagnation: a species that has not improved for neat_stagnation generations dies (not the best one)
        const int best_species = pop[order[0]].species;
        for (auto& s : species) {
            double b = -std::numeric_limits<double>::infinity();
            for (int i : s.members) b = std::max(b, pop[i].fitness);
            if (b > s.best) {
                s.best = b;
                s.last_improved = g;
            }
        }
        species.erase(std::remove_if(species.begin(), species.end(),
                                     [&](const Species& s) {
                                         return g - s.last_improved >= p.neat_stagnation && s.id != best_species;
                                     }),
                      species.end());

        // 5. fitness sharing: a species gets children in proportion to the MEAN (shifted) fitness of its members,
        //    so a big species does not take everything (the fitness can be negative: shifted to stay > 0)
        double fmin = pop[order[P - 1]].fitness;
        std::vector<double> share(species.size());
        double total = 0;
        for (size_t k = 0; k < species.size(); ++k) {
            double sum = 0;
            for (int i : species[k].members) sum += pop[i].fitness - fmin + 1e-3;
            share[k] = sum / double(species[k].members.size());
            total += share[k];
        }
        std::vector<int> n_child(species.size(), 0);
        std::vector<std::pair<double, int>> remainder;
        int given = 0;
        for (size_t k = 0; k < species.size(); ++k) {
            const double exact = P * share[k] / total;
            n_child[k] = int(exact);
            given += n_child[k];
            remainder.push_back({exact - n_child[k], int(k)});
        }
        std::stable_sort(remainder.begin(), remainder.end(), [](auto a, auto b) { return a.first > b.first; });
        for (size_t r = 0; given < P; ++r, ++given) n_child[remainder[r % remainder.size()].second]++;
        for (size_t k = 0; k < species.size(); ++k)           // the best genome always survives
            if (species[k].id == best_species && n_child[k] == 0) {
                auto most = std::max_element(n_child.begin(), n_child.end()) - n_child.begin();
                n_child[most]--;
                n_child[k]++;
            }

        // 6. reproduction inside each species: champion kept, parents among its best members
        std::vector<Genome> next;
        for (size_t k = 0; k < species.size(); ++k) {
            std::vector<int> members = species[k].members;
            std::stable_sort(members.begin(), members.end(), [&](int a, int b) { return pop[a].fitness > pop[b].fitness; });
            int n = n_child[k];
            if (n == 0) continue;
            if (int(members.size()) >= p.neat_elite_min || species[k].id == best_species) {
                next.push_back(pop[members[0]]);
                --n;
            }
            const int pool = std::max(1, int(std::ceil(p.neat_survival * double(members.size()))));
            for (; n > 0; --n) {
                const Genome& a = pop[members[rng.integer(0, pool - 1)]];
                Genome child;
                if (rng.uniform01() < p.neat_p_crossover) {
                    const Genome* b = &pop[members[rng.integer(0, pool - 1)]];
                    if (species.size() > 1 && rng.uniform01() < p.neat_p_interspecies) {
                        int kk = rng.integer(0, int(species.size()) - 2);
                        if (kk >= int(k)) ++kk;
                        const auto& om = species[kk].members;
                        b = &pop[om[rng.integer(0, int(om.size()) - 1)]];
                    }
                    child = a.fitness >= b->fitness ? crossover(a, *b, rng) : crossover(*b, a, rng);
                } else {
                    child = a;
                }
                mutate(child, n_in, p, inn, rng);
                next.push_back(child);
            }
        }
        // representatives of the next generation: a random member of this generation
        for (auto& s : species) s.rep = pop[s.members[rng.integer(0, int(s.members.size()) - 1)]];
        pop = std::move(next);
    }
    if (log) log->finish(result);
    return result;
}

}  // namespace neat
