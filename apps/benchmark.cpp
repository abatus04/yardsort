#include <cmath>
#include <map>
// Usage: benchmark [main|frontier|verify|experiments|all]  (run from the project folder)
#include <filesystem>
#include <fstream>
#include <iostream>

#include "level.hpp"
#include "solvers.hpp"

using namespace ys;

namespace {
int violations = 0;

struct Row { std::string group, algorithm; int size, seed; Result r; };

void run_instance(std::vector<Row>& rows, const std::string& group, int size, int seed, const Level& lv,
                  Budget b, bool extra) {
    const State& s = lv.initial;
    const Rules& r = lv.rules;
    std::vector<std::pair<std::string, Result>> runs = {{"BFS", solve_bfs(s, r, b)},
                                                        {"A*+h0", solve_astar(s, r, h0, b)},
                                                        {"A*+h1", solve_astar(s, r, h1, b)},
                                                        {"IDA*+h1", solve_ida(s, r, h1, b)}};
    if (extra) runs.push_back({"A*+h1+sym", solve_astar(s, r, h1, b, true)});
    int reference = -1;
    for (auto& [name, res] : runs) {
        if (res.solvable) {
            if (reference < 0) reference = res.minimum_moves;
            else if (res.minimum_moves != reference) ++violations;
        }
        rows.push_back({group, name, size, seed, res});
    }
}

double median(std::vector<double> v) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    const auto n = v.size();
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2;
}

void write_csv(const std::string& path, const std::vector<Row>& rows) {
    std::ofstream f(path);
    f << "group,containers,seed,algorithm,solved,moves,runtime_ms,expanded,generated,duplicates,peak,budget_reason\n";
    for (const auto& x : rows)
        f << x.group << ',' << x.size << ',' << x.seed << ',' << x.algorithm << ',' << x.r.solvable << ','
          << x.r.minimum_moves << ',' << x.r.runtime_ms << ',' << x.r.expanded << ',' << x.r.generated << ','
          << x.r.duplicates << ',' << x.r.peak_frontier << ',' << x.r.budget_reason << '\n';
}

// One line per algorithm over the sizes; log scale if requested.
void write_chart(const std::string& path, const std::string& title, const std::vector<int>& xs,
                 const std::map<std::string, std::vector<double>>& series, bool log_scale) {
    const char* colours[] = {"#e07a5f", "#3d8bd6", "#8d99ae", "#5fa777"};
    double top = 1;
    for (const auto& s : series)
        for (double v : s.second) top = std::max(top, v);
    auto scale = [&](double v) { return log_scale ? std::log10(v + 1) / std::log10(top + 1) : v / top; };
    std::ofstream f(path);
    f << "<svg xmlns='http://www.w3.org/2000/svg' width='760' height='420' font-family='sans-serif' font-size='13'>"
      << "<rect width='760' height='420' fill='white'/><text x='60' y='28' font-size='17'>" << title << "</text>";
    auto px = [&](std::size_t i) { return 60 + i * 560.0 / (xs.size() - 1); };
    for (int i = 0; i <= 4; ++i) {
        const double frac = i / 4.0, y = 370 - frac * 320;
        const double value = log_scale ? std::pow(top + 1, frac) - 1 : top * frac;
        f << "<line x1='60' y1='" << y << "' x2='620' y2='" << y << "' stroke='#ddd'/><text x='54' y='" << y + 4
          << "' text-anchor='end'>" << static_cast<long long>(value + 0.5) << "</text>";
    }
    for (std::size_t i = 0; i < xs.size(); ++i)
        f << "<text x='" << px(i) << "' y='392' text-anchor='middle'>" << xs[i] << "</text>";
    f << "<text x='340' y='412' text-anchor='middle'>containers</text>";
    int c = 0;
    for (const auto& [name, values] : series) {
        f << "<polyline fill='none' stroke-width='2.5' stroke='" << colours[c % 4] << "' points='";
        for (std::size_t i = 0; i < values.size(); ++i) f << px(i) << ',' << 370 - scale(values[i]) * 320 << ' ';
        f << "'/><text x='635' y='" << 70 + c * 22 << "' fill='" << colours[c % 4] << "'>" << name << "</text>";
        ++c;
    }
    f << "</svg>\n";
}

void main_suite() {
    struct Group { const char* name; int stacks, cap, lo, hi, seeds; Budget budget; };
    const Group groups[] = {{"tiny", 3, 3, 4, 6, 20, {5000, 500000}},
                            {"small", 4, 4, 7, 10, 15, {8000, 1000000}},
                            {"medium", 5, 5, 10, 16, 10, {10000, 1500000}},
                            {"large", 7, 5, 16, 26, 6, {12000, 1500000}}};
    std::vector<Row> rows;
    for (const auto& g : groups)
        for (int seed = 0; seed < g.seeds; ++seed) {
            const int n = g.lo + seed % (g.hi - g.lo + 1);
            const Level lv = generate(seed, g.stacks, g.cap, n, std::max(1, (n * 6 + 5) / 10));
            run_instance(rows, g.name, n, seed, lv, g.budget, true);
            std::cerr << g.name << ' ' << seed << " done\n";
        }
    write_csv("benchmarks/results.csv", rows);

    std::ofstream md("benchmarks/summary.md");
    md << "# Main suite\n\n| Group | Algorithm | Solved | Median states expanded | Median ms |\n|---|---|---|---|---|\n";
    for (const auto& g : groups)
        for (const char* a : {"BFS", "A*+h0", "A*+h1", "A*+h1+sym", "IDA*+h1"}) {
            std::vector<double> e, t;
            int solved = 0, total = 0;
            for (const auto& x : rows)
                if (x.group == g.name && x.algorithm == a) {
                    ++total;
                    solved += x.r.solvable;
                    e.push_back(static_cast<double>(x.r.expanded));
                    t.push_back(x.r.runtime_ms);
                }
            md << "| " << g.name << " | " << a << " | " << solved << '/' << total << " | " << median(e) << " | "
               << median(t) << " |\n";
        }
    md << "\nUnsolved runs hit a budget; their states and times are included in the medians.\n";
}

void frontier() {
    const std::vector<int> sizes = {4, 6, 8, 10, 12, 14, 16, 18, 20};
    std::vector<Row> rows;
    for (int n : sizes) {
        for (int seed = 0; seed < 10; ++seed)
            run_instance(rows, "frontier", n, seed,
                         generate(seed + 1000, 5, 4, n, std::max(1, (n * 6 + 5) / 10)), {6000, 400000}, false);
        std::cerr << "frontier " << n << " done\n";
    }
    write_csv("benchmarks/frontier.csv", rows);
    std::map<std::string, std::vector<double>> expanded, rate;
    std::ofstream md("benchmarks/frontier.md");
    md << "# Difficulty frontier (5 stacks x 4, 10 seeds per size)\n\n"
       << "| Containers | Algorithm | Solved | Median states expanded | Median ms |\n|---|---|---|---|---|\n";
    for (int n : sizes)
        for (const char* a : {"BFS", "A*+h0", "A*+h1", "IDA*+h1"}) {
            std::vector<double> e, t;
            int solved = 0;
            for (const auto& x : rows)
                if (x.size == n && x.algorithm == a) {
                    solved += x.r.solvable;
                    e.push_back(static_cast<double>(x.r.expanded));
                    t.push_back(x.r.runtime_ms);
                }
            expanded[a].push_back(median(e));
            rate[a].push_back(solved * 10.0);
            md << "| " << n << " | " << a << " | " << solved << "/10 | " << median(e) << " | " << median(t) << " |\n";
        }
    write_chart("benchmarks/states_expanded.svg", "Median states expanded (log scale)", sizes, expanded, true);
    write_chart("benchmarks/solve_rate.svg", "Solved within budget (%)", sizes, rate, false);
}

// Exhaustive check of h1 and h2 against exact BFS distances.
void verify() {
    long long states = 0, edges = 0, admissible1 = 0, consistent1 = 0, dominance = 0, admissible2 = 0;
    for (unsigned seed = 0; seed < 40 && states < 25000; ++seed) {
        const Level l = generate(seed, 3, 3, 6, 4);
        std::unordered_set<std::string> seen{key_of(l.initial)};
        std::deque<State> q{l.initial};
        while (!q.empty() && states < 25000) {
            const State s = q.front();
            q.pop_front();
            ++states;
            const Result b = solve_bfs(s, l.rules);
            if (b.solvable) {
                admissible1 += h1(s, l.rules) > b.minimum_moves;
                admissible2 += h2(s, l.rules) > b.minimum_moves;
            }
            dominance += h1(s, l.rules) < h0(s, l.rules);
            for (const Move& m : legal_moves(s, l.rules)) {
                const State n = apply_move(s, m);
                ++edges;
                consistent1 += h1(s, l.rules) > 1 + h1(n, l.rules);
                if (seen.insert(key_of(n)).second) q.push_back(n);
            }
        }
    }
    std::ofstream f("benchmarks/heuristic_verification.json");
    f << "{\"states\": " << states << ", \"edges\": " << edges << ", \"h1_admissibility_violations\": " << admissible1
      << ", \"h1_consistency_violations\": " << consistent1 << ", \"h1_dominance_violations\": " << dominance
      << ", \"h2_admissibility_violations\": " << admissible2 << "}\n";
    violations += static_cast<int>(admissible1 + consistent1 + dominance);
}

void experiments() {
    long long fifo = 0, deeper = 0, bfs = 0, bfs_sym = 0, e1 = 0, e2 = 0, tt0 = 0, plain0 = 0, tt1 = 0, plain1 = 0;
    const Budget b{0, 2000000};
    for (unsigned seed = 0; seed < 60; ++seed) {
        const Level l = generate(seed, 4, 4, 8, 5);
        const State& s = l.initial;
        const Rules& r = l.rules;
        deeper += solve_astar(s, r, h1, b).expanded;
        fifo += solve_astar(s, r, h1, b, false, true).expanded;
        if (seed < 30) {
            bfs += solve_bfs(s, r, b).expanded;
            bfs_sym += solve_bfs(s, r, b, true).expanded;
        }
    }
    for (unsigned seed = 0; seed < 140; ++seed) {
        const Level l = generate(seed, 4, 3, 8, 5);
        e1 += solve_astar(l.initial, l.rules, h1, b).expanded;
        e2 += solve_astar(l.initial, l.rules, h2, b).expanded;
    }
    for (unsigned seed = 0; seed < 30; ++seed) {
        const Level l = generate(seed, 3, 3, 6, 4);
        plain0 += solve_ida(l.initial, l.rules, h0, b).expanded;
        tt0 += solve_ida(l.initial, l.rules, h0, b, true).expanded;
        plain1 += solve_ida(l.initial, l.rules, h1, b).expanded;
        tt1 += solve_ida(l.initial, l.rules, h1, b, true).expanded;
    }
    std::ofstream f("benchmarks/experiments.md");
    f << "# Total states expanded\n\n| Experiment | Baseline | Variant |\n|---|---|---|\n"
      << "| Tie-break: FIFO vs larger g (60 puzzles) | " << fifo << " | " << deeper << " |\n"
      << "| BFS: plain vs symmetry (30 puzzles) | " << bfs << " | " << bfs_sym << " |\n"
      << "| A*: h1 vs h2 (140 puzzles) | " << e1 << " | " << e2 << " |\n"
      << "| IDA*+h0: plain vs transposition (30 puzzles) | " << plain0 << " | " << tt0 << " |\n"
      << "| IDA*+h1: plain vs transposition (30 puzzles) | " << plain1 << " | " << tt1 << " |\n";
}
}  // namespace

int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "all";
    std::filesystem::create_directories("benchmarks");
    if (what == "all" || what == "verify") verify();
    if (what == "all" || what == "experiments") experiments();
    if (what == "all" || what == "main") main_suite();
    if (what == "all" || what == "frontier") frontier();
    std::cerr << "violations: " << violations << '\n';
    return violations ? 1 : 0;
}
