#include <cmath>
#include <map>
// Usage: benchmark [main|frontier|verify|experiments|report|all] [--quick]  (run from the project folder)
// --quick runs a small subset into benchmarks/quick/ and is not registered.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <ctime>

#include "level.hpp"
#include "solvers.hpp"

using namespace ys;

namespace {
int violations = 0;
bool quick = false;
std::string out = "benchmarks/";

struct Row { std::string group, algorithm; int size, seed, rep; Result r; };

void run_instance(std::vector<Row>& rows, const std::string& group, int size, int seed, const Level& lv,
                  Budget b, bool extra, int reps) {
    const State& s = lv.initial;
    const Rules& r = lv.rules;
    int reference = -1;
    for (int rep = 0; rep < reps; ++rep) {
        std::vector<std::pair<std::string, Result>> runs = {{"BFS", solve_bfs(s, r, b)},
                                                            {"A*+h0", solve_astar(s, r, h0, b)},
                                                            {"A*+h1", solve_astar(s, r, h1, b)},
                                                            {"IDA*+h1", solve_ida(s, r, h1, b)}};
        if (extra) runs.push_back({"A*+h1+sym", solve_astar(s, r, h1, b, true)});
        for (auto& [name, res] : runs) {
            if (res.solvable) {
                if (reference < 0) reference = res.minimum_moves;
                else if (res.minimum_moves != reference) ++violations;
            }
            rows.push_back({group, name, size, seed, rep, res});
        }
    }
}

double median(std::vector<double> v) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    const auto n = v.size();
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2;
}

double percentile(std::vector<double> v, double p) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    const double pos = p * (v.size() - 1);
    const auto lo = static_cast<std::size_t>(pos);
    const auto hi = std::min(lo + 1, v.size() - 1);
    return v[lo] + (v[hi] - v[lo]) * (pos - lo);
}

std::string stamp(const char* format) {
    char buf[32];
    const std::time_t now = std::time(nullptr);
    std::strftime(buf, sizeof buf, format, std::localtime(&now));
    return buf;
}

// benchmarks/runs.csv keeps one line per completed full run.
void register_run(const std::string& kind, std::size_t rows) {
    if (quick || violations) return;
    const std::string path = out + "runs.csv";
    const bool fresh = !std::filesystem::exists(path);
    std::ofstream f(path, std::ios::app);
    if (fresh) f << "kind,run_id,rows,optimality_violations\n";
    f << kind << ',' << stamp("%Y%m%dT%H%M%S") << ',' << rows << ",0\n";
}

void write_csv(const std::string& path, const std::vector<Row>& rows) {
    std::ofstream f(path);
    f << "group,containers,seed,rep,algorithm,solved,moves,runtime_ms,expanded,generated,duplicates,peak,budget_reason\n";
    for (const auto& x : rows)
        f << x.group << ',' << x.size << ',' << x.seed << ',' << x.rep << ',' << x.algorithm << ',' << x.r.solvable
          << ',' << x.r.minimum_moves << ',' << x.r.runtime_ms << ',' << x.r.expanded << ',' << x.r.generated << ','
          << x.r.duplicates << ',' << x.r.peak_frontier << ',' << x.r.budget_reason << '\n';
}

// One line per series over labelled x positions.
void write_chart(const std::string& path, const std::string& title, const std::string& x_name,
                 const std::vector<std::string>& xs, const std::vector<std::pair<std::string, std::vector<double>>>& series,
                 bool log_scale) {
    const char* colours[] = {"#8d99ae", "#e07a5f", "#3d8bd6", "#5fa777", "#9b5de5"};
    double top = 1, bottom = 1;
    for (const auto& s : series)
        for (double v : s.second) {
            top = std::max(top, v);
            if (v > 0) bottom = std::min(bottom, v);
        }
    auto scale = [&](double v) {
        if (!log_scale) return v / top;
        return std::log10(std::max(v, bottom) / bottom) / std::max(1e-9, std::log10(top / bottom));
    };
    std::ofstream f(path);
    f << "<svg xmlns='http://www.w3.org/2000/svg' width='760' height='420' font-family='sans-serif' font-size='13'>"
      << "<rect width='760' height='420' fill='white'/><text x='60' y='28' font-size='17'>" << title << "</text>";
    auto px = [&](std::size_t i) { return 70 + i * 540.0 / std::max<std::size_t>(1, xs.size() - 1); };
    for (int i = 0; i <= 4; ++i) {
        const double frac = i / 4.0, y = 370 - frac * 320;
        const double value = log_scale ? bottom * std::pow(top / bottom, frac) : top * frac;
        char label[32];
        std::snprintf(label, sizeof label, "%.3g", value);
        f << "<line x1='70' y1='" << y << "' x2='610' y2='" << y << "' stroke='#ddd'/><text x='64' y='" << y + 4
          << "' text-anchor='end'>" << label << "</text>";
    }
    for (std::size_t i = 0; i < xs.size(); ++i)
        f << "<text x='" << px(i) << "' y='392' text-anchor='middle'>" << xs[i] << "</text>";
    f << "<text x='340' y='412' text-anchor='middle'>" << x_name << "</text>";
    int c = 0;
    for (const auto& [name, values] : series) {
        f << "<polyline fill='none' stroke-width='2.5' stroke='" << colours[c % 5] << "' points='";
        for (std::size_t i = 0; i < values.size(); ++i) f << px(i) << ',' << 370 - scale(values[i]) * 320 << ' ';
        f << "'/><text x='630' y='" << 70 + c * 22 << "' fill='" << colours[c % 5] << "'>" << name << "</text>";
        ++c;
    }
    f << "</svg>\n";
}

struct Group { const char* name; int stacks, cap, lo, hi, seeds, reps; Budget budget; };
const Group GROUPS[] = {{"tiny", 3, 3, 4, 6, 20, 3, {5000, 500000}},
                        {"small", 4, 4, 7, 10, 15, 3, {8000, 1000000}},
                        {"medium", 5, 5, 10, 16, 10, 1, {10000, 1500000}},
                        {"large", 7, 5, 16, 26, 6, 1, {12000, 1500000}}};
const char* const MAIN_ALGOS[] = {"BFS", "A*+h0", "A*+h1", "A*+h1+sym", "IDA*+h1"};
const char* const FRONTIER_ALGOS[] = {"BFS", "A*+h0", "A*+h1", "IDA*+h1"};

struct Stats { int solved = 0, total = 0; double states = 0, ms = 0, p95 = 0; };

template <class Pred>
Stats stats(const std::vector<Row>& rows, Pred pred) {
    Stats s;
    std::vector<double> e, t;
    for (const auto& x : rows)
        if (pred(x)) {
            ++s.total;
            s.solved += x.r.solvable;
            e.push_back(static_cast<double>(x.r.expanded));
            t.push_back(x.r.runtime_ms);
        }
    s.states = median(e);
    s.ms = median(t);
    s.p95 = percentile(t, 0.95);
    return s;
}

void json_stats(std::ostream& j, const Stats& s) {
    j << "{\"solved\": " << s.solved << ", \"runs\": " << s.total << ", \"median_expanded\": " << s.states
      << ", \"median_ms\": " << s.ms << ", \"p95_ms\": " << s.p95 << "}";
}

void main_suite() {
    std::vector<Row> rows;
    for (const auto& g : GROUPS)
        for (int seed = 0; seed < (quick ? 3 : g.seeds); ++seed) {
            const int n = g.lo + seed % (g.hi - g.lo + 1);
            const Level lv = generate(seed, g.stacks, g.cap, n, std::max(1, (n * 6 + 5) / 10));
            run_instance(rows, g.name, n, seed, lv, g.budget, true, quick ? 1 : g.reps);
            std::cerr << g.name << ' ' << seed << " done\n";
        }
    write_csv(out + "results.csv", rows);

    std::ofstream md(out + "summary.md"), js(out + "summary.json");
    md << "# Main suite\n\n| Group | Algorithm | Solved | Median states | Median ms | p95 ms |\n|---|---|---|---|---|---|\n";
    js << "{\n\"groups\": {";
    std::vector<std::string> names;
    std::map<std::string, std::vector<double>> states, times;
    bool first = true;
    for (const auto& g : GROUPS) {
        names.push_back(g.name);
        js << (first ? "" : ",") << "\n  \"" << g.name << "\": {";
        first = false;
        for (std::size_t i = 0; i < 5; ++i) {
            const char* a = MAIN_ALGOS[i];
            const Stats s = stats(rows, [&](const Row& x) { return x.group == g.name && x.algorithm == a; });
            states[a].push_back(s.states);
            times[a].push_back(s.ms);
            md << "| " << g.name << " | " << a << " | " << s.solved << '/' << s.total << " | " << s.states << " | "
               << s.ms << " | " << s.p95 << " |\n";
            js << (i ? ", " : "") << "\"" << a << "\": ";
            json_stats(js, s);
        }
        js << "}";
    }
    md << "\nUnsolved runs hit a budget; their states and times are included.\n";

    // Largest BFS / A*+h1 expansion ratio among instances both solved.
    double best = 0;
    const Row *case_bfs = nullptr, *case_h1 = nullptr;
    for (const auto& b : rows) {
        if (b.algorithm != "BFS" || !b.r.solvable || b.rep) continue;
        for (const auto& a : rows)
            if (a.algorithm == "A*+h1" && !a.rep && a.r.solvable && a.group == b.group && a.seed == b.seed) {
                const double ratio = static_cast<double>(b.r.expanded) / std::max<long long>(1, a.r.expanded);
                if (ratio > best) { best = ratio; case_bfs = &b; case_h1 = &a; }
            }
    }
    js << "\n},\n\"case_study\": ";
    if (case_bfs)
        js << "{\"group\": \"" << case_bfs->group << "\", \"seed\": " << case_bfs->seed << ", \"containers\": "
           << case_bfs->size << ", \"moves\": " << case_bfs->r.minimum_moves << ", \"bfs_expanded\": "
           << case_bfs->r.expanded << ", \"astar_h1_expanded\": " << case_h1->r.expanded << ", \"bfs_ms\": "
           << case_bfs->r.runtime_ms << ", \"astar_h1_ms\": " << case_h1->r.runtime_ms << ", \"ratio\": " << best << "}";
    else js << "null";
    js << ",\n\"optimality_violations\": " << violations << "\n}\n";

    auto pick = [](std::map<std::string, std::vector<double>>& m, std::initializer_list<const char*> keys) {
        std::vector<std::pair<std::string, std::vector<double>>> s;
        for (const char* k : keys) s.push_back({k, m[k]});
        return s;
    };
    write_chart(out + "scaling.svg", "Median states expanded by group (log)", "group", names,
                pick(states, {"BFS", "A*+h0", "A*+h1", "IDA*+h1"}), true);
    write_chart(out + "runtime.svg", "Median runtime in ms (log)", "group", names,
                pick(times, {"BFS", "A*+h0", "A*+h1", "IDA*+h1"}), true);
    write_chart(out + "symmetry_reduction.svg", "A*+h1 with and without symmetry: median ms", "group", names,
                pick(times, {"A*+h1", "A*+h1+sym"}), true);
    register_run("main", rows.size());
}

void frontier() {
    std::vector<int> sizes = {4, 6, 8, 10, 12, 14, 16, 18, 20};
    if (quick) sizes.resize(3);
    const int seeds = quick ? 2 : 10;
    std::vector<Row> rows;
    for (int n : sizes) {
        for (int seed = 0; seed < seeds; ++seed)
            run_instance(rows, "frontier", n, seed,
                         generate(seed + 1000, 5, 4, n, std::max(1, (n * 6 + 5) / 10)), {6000, 400000}, false, 1);
        std::cerr << "frontier " << n << " done\n";
    }
    write_csv(out + "frontier.csv", rows);
    std::map<std::string, std::vector<double>> expanded, rate;
    std::ofstream md(out + "frontier.md");
    md << "# Difficulty frontier (5 stacks x 4, " << seeds << " seeds per size)\n\n"
       << "| Containers | Algorithm | Solved | Median states | Median ms |\n|---|---|---|---|---|\n";
    std::vector<std::string> names;
    for (int n : sizes) {
        names.push_back(std::to_string(n));
        for (const char* a : FRONTIER_ALGOS) {
            const Stats s = stats(rows, [&](const Row& x) { return x.size == n && x.algorithm == a; });
            expanded[a].push_back(s.states);
            rate[a].push_back(s.total ? 100.0 * s.solved / s.total : 0);
            md << "| " << n << " | " << a << " | " << s.solved << '/' << s.total << " | " << s.states << " | " << s.ms << " |\n";
        }
    }
    std::vector<std::pair<std::string, std::vector<double>>> e, r;
    for (const char* a : FRONTIER_ALGOS) {
        e.push_back({a, expanded[a]});
        r.push_back({a, rate[a]});
    }
    write_chart(out + "states_expanded.svg", "Median states expanded (log)", "containers", names, e, true);
    write_chart(out + "solve_rate.svg", "Solved within budget (%)", "containers", names, r, false);
    register_run("frontier", rows.size());
}

// Exhaustive check of h1 and h2 against exact BFS distances.
void verify() {
    const long long limit = quick ? 2000 : 25000;
    long long states = 0, edges = 0, admissible1 = 0, consistent1 = 0, dominance = 0, admissible2 = 0;
    for (unsigned seed = 0; seed < 40 && states < limit; ++seed) {
        const Level l = generate(seed, 3, 3, 6, 4);
        std::unordered_set<std::string> seen{key_of(l.initial)};
        std::deque<State> q{l.initial};
        while (!q.empty() && states < limit) {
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
    std::ofstream f(out + "heuristic_verification.json");
    f << "{\"states\": " << states << ", \"edges\": " << edges << ", \"h1_admissibility_violations\": " << admissible1
      << ", \"h1_consistency_violations\": " << consistent1 << ", \"h1_dominance_violations\": " << dominance
      << ", \"h2_admissibility_violations\": " << admissible2 << "}\n";
    violations += static_cast<int>(admissible1 + consistent1 + dominance);
}

void experiments() {
    const Budget b{0, 2000000};
    std::ofstream f(out + "experiments.md");
    f << "# Total states expanded\n\n| Experiment | Puzzles | Baseline | Variant |\n|---|---|---|---|\n";
    // Runs two solvers on the same puzzles and checks they agree on the move count.
    auto compare = [&](const char* name, int count, int stacks, int cap, int n, int targets, auto base, auto variant) {
        long long a = 0, c = 0;
        int used = 0;
        for (int seed = 0; seed < (quick ? 3 : count); ++seed) {
            const Level l = generate(seed, stacks, cap, n, targets);
            const Result x = base(l.initial, l.rules), y = variant(l.initial, l.rules);
            if (x.timed_out || y.timed_out) continue;
            violations += x.minimum_moves != y.minimum_moves;
            a += x.expanded;
            c += y.expanded;
            ++used;
        }
        f << "| " << name << " | " << used << " (" << stacks << 'x' << cap << ", " << n << " containers) | " << a
          << " | " << c << " |\n";
        std::cerr << name << " done\n";
    };
    auto astar1 = [&](const State& s, const Rules& r) { return solve_astar(s, r, h1, b); };
    compare("Tie-break: FIFO vs larger g", 60, 5, 4, 12, 7,
            [&](const State& s, const Rules& r) { return solve_astar(s, r, h1, b, false, true); }, astar1);
    compare("BFS: plain vs symmetry", 30, 4, 3, 8, 5, [&](const State& s, const Rules& r) { return solve_bfs(s, r, b); },
            [&](const State& s, const Rules& r) { return solve_bfs(s, r, b, true); });
    auto astar2 = [&](const State& s, const Rules& r) { return solve_astar(s, r, h2, b); };
    compare("A*: h1 vs h2, moderate capacity", 80, 5, 4, 12, 7, astar1, astar2);
    compare("A*: h1 vs h2, tight capacity", 60, 4, 2, 6, 4, astar1, astar2);
    auto ida = [&](Heuristic h, bool tt) {
        return [&b, h, tt](const State& s, const Rules& r) { return solve_ida(s, r, h, b, tt); };
    };
    compare("IDA*+h1: plain vs transposition", 40, 6, 4, 16, 10, ida(h1, false), ida(h1, true));
    compare("IDA*+h0: plain vs transposition", 20, 5, 4, 14, 8, ida(h0, false), ida(h0, true));
}

}  // namespace

int main(int argc, char** argv) {
    std::string what = "all";
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--quick") quick = true;
        else what = arg;
    }
    if (quick) out = "benchmarks/quick/";
    std::filesystem::create_directories(out);
    if (what == "all" || what == "verify") verify();
    if (what == "all" || what == "experiments") experiments();
    if (what == "all" || what == "main") main_suite();
    if (what == "all" || what == "frontier") frontier();
    std::cerr << "violations: " << violations << '\n';
    return violations ? 1 : 0;
}
