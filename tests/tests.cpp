#include <filesystem>
#include <functional>
#include <iostream>

#include "level.hpp"
#include "session.hpp"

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


// ---- hand-checked cases, on BFS, A* and IDA*
static void expect(const State& s, const Rules& r, int moves) {
    for (const Result& x : {solve_bfs(s, r), solve_astar(s, r, h0), solve_astar(s, r, h1), solve_ida(s, r, h1),
                            solve_ida(s, r, h1, {}, true)}) {
        CHECK(x.minimum_moves == moves);
        if (moves >= 0) CHECK(replay(s, r, x.moves));
    }
}
TEST(case_direct_retrieval) { expect(state({"A", "", ""}), rules(3, 3, "A"), 1); }
TEST(case_one_blocker) { expect(state({"AB", "", ""}), rules(3, 3, "A"), 2); }
TEST(case_already_ordered) { expect(state({"BA", "", ""}), rules(3, 3, "AB"), 2); }
TEST(case_multiple_blockers) { expect(state({"ABC", "", ""}), rules(3, 3, "A"), 3); }
TEST(case_independent_blockers) { expect(state({"AB", "CD", ""}), rules(3, 3, "AC"), 4); }
TEST(case_later_target_blocks_earlier) { expect(state({"AB", "", ""}), rules(3, 3, "AB"), 3); }
TEST(case_unsolvable_yard) { expect(state({"AB", "CD"}), rules(2, 2, "A"), -1); }

// ---- large cross-checks
TEST(bfs_and_astar_h0_h1_agree_on_500_puzzles) {
    for (unsigned seed = 0; seed < 500; ++seed) {
        const Level l = generate(seed, 3, 3, 5, 3);
        const int want = solve_bfs(l.initial, l.rules).minimum_moves;
        CHECK(want >= 0);
        CHECK(solve_astar(l.initial, l.rules, h0).minimum_moves == want);
        CHECK(solve_astar(l.initial, l.rules, h1).minimum_moves == want);
    }
}
TEST(h1_expands_no_more_than_h0_overall) {
    long long a = 0, b = 0;
    for (unsigned seed = 0; seed < 60; ++seed) {
        const Level l = generate(seed, 4, 4, 9, 5);
        a += solve_astar(l.initial, l.rules, h0).expanded;
        b += solve_astar(l.initial, l.rules, h1).expanded;
    }
    CHECK(b <= a);
}
TEST(transposition_expands_no_more_on_tested_seeds) {
    for (unsigned seed = 0; seed < 30; ++seed) {
        const Level l = generate(seed, 3, 3, 6, 4);
        CHECK(solve_ida(l.initial, l.rules, h0, {}, true).expanded <= solve_ida(l.initial, l.rules, h0).expanded);
    }
}
TEST(symmetry_preserves_optimality_and_expands_no_more_in_bfs) {
    for (unsigned seed = 0; seed < 60; ++seed) {
        const Level l = generate(seed, 4, 3, 6, 4);
        const Result a = solve_bfs(l.initial, l.rules), b = solve_bfs(l.initial, l.rules, {}, true);
        CHECK(a.minimum_moves == b.minimum_moves && replay(l.initial, l.rules, b.moves));
        CHECK(b.expanded <= a.expanded);
    }
}
TEST(h2_is_not_admissible) {
    // Guards the documented finding: h2 overestimates on some reachable state.
    bool found = false;
    for (unsigned seed = 0; seed < 40 && !found; ++seed) {
        const Level l = generate(seed, 3, 3, 6, 4);
        std::unordered_set<std::string> seen{key_of(l.initial)};
        std::deque<State> q{l.initial};
        while (!q.empty() && !found && seen.size() < 3000) {
            const State s = q.front();
            q.pop_front();
            const Result b = solve_bfs(s, l.rules);
            found = b.solvable && h2(s, l.rules) > b.minimum_moves;
            for (const Move& m : legal_moves(s, l.rules)) {
                const State n = apply_move(s, m);
                if (seen.insert(key_of(n)).second) q.push_back(n);
            }
        }
    }
    CHECK(found);
}

// ---- generator, level files, deadlock
TEST(constructive_solution_solves_the_level) {
    for (unsigned seed = 0; seed < 200; ++seed) {
        const Level l = generate(seed, 4, 4, 10, 6);
        CHECK(replay(l.initial, l.rules, l.constructive));
    }
}
TEST(optimal_is_never_longer_than_constructive) {
    for (unsigned seed = 0; seed < 50; ++seed) {
        const Level l = generate(seed, 4, 4, 9, 5);
        const Result x = solve_astar(l.initial, l.rules, h1);
        CHECK(x.solvable && x.moves.size() <= l.constructive.size());
    }
}
TEST(level_json_round_trip) {
    for (unsigned seed = 0; seed < 20; ++seed) {
        Level l = generate(seed, 4, 4, 30 > 16 ? 12 : 30, 7);
        l.description = "two\nlines with a \"quote\" and \\ slash";
        const Level back = LevelReader(to_json(l)).read();
        CHECK(back.name == l.name && back.description == l.description);
        CHECK(to_json(back) == to_json(l));
    }
}
TEST(deadlock_detection) {
    CHECK(is_deadlocked(state({"AB", "CD"}), rules(2, 2, "A")));
    CHECK(!is_deadlocked(state({"A", "CD"}), rules(2, 2, "A")));
    CHECK(!is_deadlocked(state({"BB", "CD"}, 1), rules(2, 2, "A")));
}

// ---- game session
static Level make_level(const State& s, const Rules& r) {
    Level l;
    l.initial = s;
    l.rules = r;
    l.names = {"", "A", "B", "C", "D"};
    return l;
}
TEST(game_illegal_move_does_not_mutate) {
    Session g;
    g.load(make_level(state({"AB", ""}), rules(2, 3, "A")));
    g.click_stack(0);
    g.click_truck();
    CHECK(g.yard.move_count() == 0 && !g.message.empty() && same(g.yard.state(), state({"AB", ""})));
}
TEST(game_relocate_and_retrieve_flow) {
    Session g;
    g.load(make_level(state({"AB", ""}), rules(2, 3, "A")));
    g.click_stack(0);
    g.click_stack(1);
    g.click_stack(0);
    g.click_truck();
    CHECK(g.yard.solved() && g.yard.move_count() == 2 && g.optimal == 2);
}
TEST(game_selection_rules) {
    Session g;
    g.load(make_level(state({"A", ""}), rules(2, 3, "A")));
    g.click_stack(1);
    CHECK(g.selected == -1);
    g.click_stack(0);
    g.click_stack(0);
    CHECK(g.selected == -1);
}
TEST(game_hint_is_a_legal_move) {
    Session g;
    g.load(make_level(state({"ABC", "", ""}), rules(3, 3, "A")));
    CHECK(g.ask(false) && is_legal(g.yard.state(), g.yard.rules(), g.hint));
    CHECK(g.yard.move_count() == 0);
}
TEST(game_solve_queues_a_full_solution) {
    Session g;
    g.load(make_level(state({"ABC", "", ""}), rules(3, 3, "A")));
    CHECK(g.ask(true) && static_cast<int>(g.queue.size()) == g.optimal);
    while (!g.queue.empty()) g.step();
    CHECK(g.yard.solved());
}
TEST(game_reset_and_undo) {
    Session g;
    g.load(make_level(state({"AB", ""}), rules(2, 3, "A")));
    g.click_stack(0);
    g.click_stack(1);
    g.undo();
    CHECK(g.yard.move_count() == 0 && same(g.yard.state(), state({"AB", ""})));
    g.click_stack(0);
    g.click_stack(1);
    g.reset();
    CHECK(g.yard.move_count() == 0 && same(g.yard.state(), state({"AB", ""})));
}
TEST(star_thresholds) {
    CHECK(stars_for(10, 10) == 3 && stars_for(12, 10) == 2 && stars_for(13, 10) == 1 && stars_for(1, 0) == 3);
}

// ---- campaign
static std::vector<Level> campaign() {
    std::vector<std::string> files;
    for (const auto& e : std::filesystem::directory_iterator("levels")) files.push_back(e.path().string());
    std::sort(files.begin(), files.end());
    std::vector<Level> out;
    for (const auto& f : files) out.push_back(load_level(f));
    return out;
}
TEST(small_campaign_levels_bfs_matches_astar) {
    const auto levels = campaign();
    for (std::size_t i = 0; i < 8; ++i)
        CHECK(solve_bfs(levels[i].initial, levels[i].rules).minimum_moves ==
              solve_astar(levels[i].initial, levels[i].rules, h1).minimum_moves);
}
TEST(campaign_gets_harder) {
    const auto levels = campaign();
    auto par = [&](std::size_t i) { return solve_astar(levels[i].initial, levels[i].rules, h1).minimum_moves; };
    CHECK(par(0) < par(7) && par(7) < par(14));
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
