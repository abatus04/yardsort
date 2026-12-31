#pragma once
// Game logic shared by the window, kept free of raylib so it can be tested.
#include "level.hpp"
#include "solvers.hpp"

namespace ys {

inline int stars_for(int moves, int optimal) {
    if (optimal <= 0 || moves <= optimal) return 3;
    return moves <= optimal * 1.2 ? 2 : 1;
}

struct Session {
    Level level;
    Yard yard{State{}, Rules{}};
    int selected = -1, optimal = -1;
    std::deque<Move> queue;  // auto-solve moves still to play
    Move hint{-1, -1};
    std::string message;

    void load(const Level& lv) {
        level = lv;
        yard = Yard(lv.initial, lv.rules);
        optimal = solve_astar(lv.initial, lv.rules, h1, {8000, 0}).minimum_moves;
        clear();
    }
    void clear() {
        selected = -1;
        queue.clear();
        hint = {-1, -1};
        message.clear();
    }
    void attempt(const Move& m) {
        if (yard.apply(m)) {
            selected = -1;
            message.clear();
        } else {
            message = m.is_retrieve() ? "Not the next required container" : "Destination is full";
        }
    }
    void click_stack(int i) {
        if (!queue.empty() || yard.solved()) return;
        if (selected < 0) {
            if (!yard.state().stacks[i].empty()) selected = i;
        } else if (selected == i) {
            selected = -1;
        } else {
            attempt({selected, i});
        }
    }
    void click_truck() {
        if (queue.empty() && !yard.solved() && selected >= 0) attempt({selected, -1});
    }
    void reset() { yard.reset(); clear(); }
    void undo() { yard.undo(); clear(); }
    // Returns false (and sets message) if the solver finds nothing.
    bool ask(bool solve_all) {
        const Result res = solve_astar(yard.state(), yard.rules(), h1, {8000, 0});
        if (!res.solvable || res.moves.empty()) {
            message = "No solution found";
            return false;
        }
        if (solve_all) queue.assign(res.moves.begin(), res.moves.end());
        else hint = res.moves.front();
        return true;
    }
    // Plays one queued move.
    void step() {
        if (queue.empty()) return;
        hint = queue.front();
        queue.pop_front();
        yard.apply(hint);
    }
};

}  // namespace ys
