#include <filesystem>
#include <functional>
#include <iostream>

#include "level.hpp"
#include "solvers.hpp"

using namespace ys;

struct Test { const char* name; std::function<void()> fn; };
static std::vector<Test>& registry() { static std::vector<Test> t; return t; }
struct Register { Register(const char* n, std::function<void()> f) { registry().push_back({n, std::move(f)}); } };
static int failures = 0;
#define TEST(name) static void name(); static Register reg_##name(#name, name); static void name()
#define CHECK(x) do { if (!(x)) { ++failures; std::cerr << "  line " << __LINE__ << ": " #x "\n"; } } while (0)

// Containers are written as letters; A = 1, B = 2, ...
static std::string ids(const std::string& s) {
    std::string out;
    for (char c : s) out.push_back(static_cast<char>(c - 'A' + 1));
    return out;
}
static State state(std::vector<std::string> stacks, int ti = 0) {
    State s;
    s.target_index = ti;
    for (const auto& x : stacks) s.stacks.push_back(ids(x));
    return s;
}
static Rules rules(int n, int cap, const std::string& t) { return {n, cap, ids(t)}; }
static bool replay(const State& s, const Rules& r, const std::vector<Move>& moves) {
    Yard y(s, r);
    for (const Move& m : moves)
        if (!y.apply(m)) return false;
    return y.solved();
}
static bool same(const State& a, const State& b) { return key_of(a) == key_of(b); }

// Every state reachable from a few small puzzles.
static void each_reachable(const std::function<void(const State&, const Rules&)>& fn) {
    for (unsigned seed = 0; seed < 8; ++seed) {
        const Level l = generate(seed, 3, 3, 5, 3);
        std::unordered_set<std::string> seen{key_of(l.initial)};
        std::deque<State> q{l.initial};
        while (!q.empty()) {
            const State s = q.front();
            q.pop_front();
            fn(s, l.rules);
            for (const Move& m : legal_moves(s, l.rules)) {
                const State n = apply_move(s, m);
                if (seen.insert(key_of(n)).second) q.push_back(n);
            }
        }
    }
}

// ---- rules and state
TEST(retrieve_only_next_target) {
    const Rules r = rules(2, 3, "AB");
    CHECK(is_legal(state({"A", "B"}), r, {0, -1}));
    CHECK(!is_legal(state({"A", "B"}), r, {1, -1}));
}
TEST(retrieve_only_from_top) { CHECK(!is_legal(state({"AB", ""}), rules(2, 3, "A"), {0, -1})); }
TEST(relocate_respects_capacity) { CHECK(!is_legal(state({"A", "BC"}), rules(2, 2, "A"), {0, 1})); }
TEST(rejects_self_empty_and_out_of_range) {
    const Rules r = rules(2, 3, "A");
    const State s = state({"A", ""});
    CHECK(!is_legal(s, r, {0, 0}));
    CHECK(!is_legal(s, r, {1, 0}));
    CHECK(!is_legal(s, r, {5, 0}));
    CHECK(!is_legal(s, r, {0, 5}));
    CHECK(!is_legal(s, r, {-1, 0}));
}
TEST(legal_moves_are_exactly_the_legal_ones) {
    each_reachable([](const State& s, const Rules& r) {
        std::size_t n = 0;
        for (int a = 0; a < r.stack_count; ++a)
            for (int b = -1; b < r.stack_count; ++b) n += is_legal(s, r, {a, b});
        CHECK(n == legal_moves(s, r).size());
    });
}
TEST(apply_does_not_change_the_original) {
    const State s = state({"AB", ""});
    apply_move(s, {0, 1});
    CHECK(same(s, state({"AB", ""})));
}
TEST(goal_is_all_targets_retrieved) {
    CHECK(is_goal(state({"B"}, 1), rules(1, 2, "A")));
    CHECK(!is_goal(state({"A"}), rules(1, 2, "A")));
}
TEST(keys) {
    CHECK(key_of(state({"A", "B"})) != key_of(state({"B", "A"})));
    CHECK(key_of(state({"AB", ""})) != key_of(state({"A", "B"})));
    CHECK(key_of(state({"A"}, 0)) != key_of(state({"A"}, 1)));
    CHECK(key_of(state({"A", "B"}), true) == key_of(state({"B", "A"}), true));
}

// ---- solvers
TEST(known_optimal_lengths) {
    CHECK(solve_bfs(state({"A", "", ""}), rules(3, 3, "A")).minimum_moves == 1);
    CHECK(solve_bfs(state({"AB", "", ""}), rules(3, 3, "A")).minimum_moves == 2);
    CHECK(solve_bfs(state({"ABC", "", ""}), rules(3, 3, "A")).minimum_moves == 3);
}
TEST(solved_start_needs_no_moves) {
    const Rules r = rules(2, 2, "");
    const State s = state({"A", ""});
    CHECK(solve_bfs(s, r).minimum_moves == 0);
    CHECK(solve_astar(s, r, h1).minimum_moves == 0);
    CHECK(solve_ida(s, r, h1).minimum_moves == 0);
}
TEST(unsolvable_is_reported) {
    const Rules r = rules(2, 2, "A");
    const State s = state({"AB", "CD"});  // both stacks full, nothing retrievable
    for (const Result& x : {solve_bfs(s, r), solve_astar(s, r, h1), solve_ida(s, r, h1)}) {
        CHECK(!x.solvable);
        CHECK(!x.timed_out);
    }
}
TEST(state_budget_is_reported) {
    const Level l = generate(3, 5, 4, 14, 8);
    for (const Result& x : {solve_bfs(l.initial, l.rules, {0, 5}), solve_astar(l.initial, l.rules, h0, {0, 5}),
                            solve_ida(l.initial, l.rules, h0, {0, 5})}) {
        CHECK(x.timed_out);
        CHECK(x.budget_reason == "state_budget");
        CHECK(x.minimum_moves == -1);
    }
}
TEST(all_solvers_agree_with_bfs) {
    for (unsigned seed = 0; seed < 120; ++seed) {
        const Level l = generate(seed, 3, 3, 6, 4);
        const State& s = l.initial;
        const Rules& r = l.rules;
        const Result bfs = solve_bfs(s, r);
        CHECK(bfs.solvable && replay(s, r, bfs.moves));
        for (const Result& x : {solve_astar(s, r, h0), solve_astar(s, r, h1),
                                solve_astar(s, r, h1, {}, true), solve_astar(s, r, h1, {}, false, true),
                                solve_ida(s, r, h1), solve_ida(s, r, h1, {}, true), solve_bfs(s, r, {}, true)}) {
            CHECK(x.minimum_moves == bfs.minimum_moves);
            CHECK(replay(s, r, x.moves));
        }
    }
}
TEST(solvers_are_deterministic) {
    const Level l = generate(11, 4, 4, 10, 6);
    const Result a = solve_astar(l.initial, l.rules, h1), b = solve_astar(l.initial, l.rules, h1);
    CHECK(a.expanded == b.expanded && a.generated == b.generated && a.moves.size() == b.moves.size());
    for (std::size_t i = 0; i < a.moves.size(); ++i)
        CHECK(a.moves[i].src == b.moves[i].src && a.moves[i].dst == b.moves[i].dst);
}

// ---- heuristics
TEST(h0_counts_remaining_targets) { CHECK(h0(state({"ABC"}, 1), rules(1, 3, "CBA")) == 2); }
TEST(h1_counts_blockers) {
    CHECK(h1(state({"ABC", ""}), rules(2, 3, "A")) == 3);
    CHECK(h1(state({"AB", ""}), rules(2, 3, "BA")) == 2);  // B leaves first, not a blocker
    CHECK(h1(state({"AB", ""}), rules(2, 3, "AB")) == 3);
}
TEST(h1_admissible_and_dominates_h0) {
    each_reachable([](const State& s, const Rules& r) {
        const Result b = solve_bfs(s, r);
        CHECK(h1(s, r) >= h0(s, r));
        if (b.solvable) CHECK(h1(s, r) <= b.minimum_moves);
    });
}
TEST(h1_consistent) {
    each_reachable([](const State& s, const Rules& r) {
        for (const Move& m : legal_moves(s, r)) CHECK(h1(s, r) <= 1 + h1(apply_move(s, m), r));
    });
}

// ---- generator
TEST(generator_is_deterministic) {
    CHECK(same(generate(7, 4, 4, 10, 6).initial, generate(7, 4, 4, 10, 6).initial));
    CHECK(!same(generate(7, 4, 4, 10, 6).initial, generate(8, 4, 4, 10, 6).initial));
}
TEST(generator_respects_limits) {
    for (unsigned seed = 0; seed < 100; ++seed) {
        const Level l = generate(seed, 4, 3, 8, 5);
        std::string all;
        for (const auto& s : l.initial.stacks) {
            CHECK(s.size() <= 3);
            all += s;
        }
        CHECK(static_cast<int>(all.size()) == 8 - l.initial.target_index);
    }
}
TEST(generator_rejects_bad_sizes) {
    for (auto bad : {std::pair<int, int>{20, 3}, {5, 9}}) {
        bool threw = false;
        try { generate(1, 3, 3, bad.first, bad.second); } catch (const std::runtime_error&) { threw = true; }
        CHECK(threw);
    }
}

// ---- yard, levels
TEST(random_play_then_undo) {
    std::mt19937 rng(5);
    for (unsigned seed = 0; seed < 50; ++seed) {
        const Level l = generate(seed, 4, 4, 10, 6);
        Yard y(l.initial, l.rules);
        for (int i = 0; i < 200 && !y.solved(); ++i) {
            const auto m = legal_moves(y.state(), l.rules);
            if (m.empty()) break;
            CHECK(y.apply(m[rng() % m.size()]));
        }
        while (y.undo()) {}
        CHECK(same(y.state(), l.initial) && y.move_count() == 0);
        y.apply(legal_moves(y.state(), l.rules)[0]);
        y.reset();
        CHECK(same(y.state(), l.initial));
    }
}
TEST(illegal_move_changes_nothing) {
    Yard y(state({"AB", ""}), rules(2, 3, "A"));
    CHECK(!y.apply({0, -1}));
    CHECK(y.move_count() == 0 && same(y.state(), state({"AB", ""})));
}
TEST(campaign_levels_load_and_solve) {
    int n = 0;
    for (const auto& e : std::filesystem::directory_iterator("levels")) {
        const Level l = load_level(e.path().string());
        const Result x = solve_astar(l.initial, l.rules, h1, {8000, 0});
        CHECK(x.solvable && replay(l.initial, l.rules, x.moves));
        ++n;
    }
    CHECK(n == 15);
}
TEST(bad_level_file_is_rejected) {
    for (const char* text : {"{", "{\"stack_count\":2,\"stacks\":[[]]}", "{\"wrong\":1}"}) {
        bool threw = false;
        try { LevelReader(text).read(); } catch (const std::exception&) { threw = true; }
        CHECK(threw);
    }
}

int main() {
    int failed = 0;
    for (const auto& t : registry()) {
        const int before = failures;
        t.fn();
        if (failures != before) { ++failed; std::cerr << "FAIL " << t.name << '\n'; }
    }
    std::cout << registry().size() - failed << '/' << registry().size() << " tests passed\n";
    return failed ? 1 : 0;
}
