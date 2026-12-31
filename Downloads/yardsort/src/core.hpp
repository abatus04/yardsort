#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace ys {

// Containers are stored as one byte each; Level::names maps them back to text.
using Stack = std::string;  // back() is the top

struct State {
    std::vector<Stack> stacks;
    int target_index = 0;
};

struct Rules {
    int stack_count = 0;
    int capacity = 0;
    std::string targets;
    int target_count() const { return static_cast<int>(targets.size()); }
};

struct Move {
    int src = 0;
    int dst = -1;  // -1 means retrieve to truck
    bool is_retrieve() const { return dst < 0; }
    std::string str() const {
        if (is_retrieve()) return "retrieve(stack " + std::to_string(src) + " -> truck)";
        return "relocate(stack " + std::to_string(src) + " -> stack " + std::to_string(dst) + ")";
    }
};

inline bool is_goal(const State& s, const Rules& r) { return s.target_index >= r.target_count(); }

inline std::vector<Move> legal_moves(const State& s, const Rules& r) {
    std::vector<Move> moves;
    const int n = static_cast<int>(s.stacks.size());
    const bool have_next = !is_goal(s, r);
    for (int a = 0; a < n; ++a) {
        if (s.stacks[a].empty()) continue;
        if (have_next && s.stacks[a].back() == r.targets[s.target_index]) moves.push_back({a, -1});
        for (int b = 0; b < n; ++b)
            if (a != b && static_cast<int>(s.stacks[b].size()) < r.capacity) moves.push_back({a, b});
    }
    return moves;
}

inline bool is_legal(const State& s, const Rules& r, const Move& m) {
    const int n = static_cast<int>(s.stacks.size());
    if (m.src < 0 || m.src >= n || s.stacks[m.src].empty()) return false;
    if (m.is_retrieve()) return !is_goal(s, r) && s.stacks[m.src].back() == r.targets[s.target_index];
    return m.dst < n && m.dst != m.src && static_cast<int>(s.stacks[m.dst].size()) < r.capacity;
}

// Caller must pass a legal move.
inline State apply_move(State s, const Move& m) {
    const char c = s.stacks[m.src].back();
    s.stacks[m.src].pop_back();
    if (m.is_retrieve()) ++s.target_index;
    else s.stacks[m.dst].push_back(c);
    return s;
}

// Hash key. With symmetry=true, stack order is ignored.
inline std::string key_of(const State& s, bool symmetry = false) {
    std::vector<Stack> stacks = s.stacks;
    if (symmetry) std::sort(stacks.begin(), stacks.end());
    std::string key = std::to_string(s.target_index);
    for (const auto& st : stacks) {
        key.push_back('\0');  // container bytes start at 1, so 0 is a safe separator
        key += st;
    }
    return key;
}

// No legal move and not finished: provably stuck.
inline bool is_deadlocked(const State& s, const Rules& r) { return !is_goal(s, r) && legal_moves(s, r).empty(); }

// Game wrapper with undo and reset.
class Yard {
public:
    Yard(State initial, Rules rules) : initial_(initial), state_(initial), rules_(rules) {}
    bool apply(const Move& m) {
        if (!is_legal(state_, rules_, m)) return false;
        state_ = apply_move(state_, m);
        history_.push_back(m);
        return true;
    }
    bool undo() {
        if (history_.empty()) return false;
        const Move m = history_.back();
        history_.pop_back();
        if (m.is_retrieve()) {
            state_.stacks[m.src].push_back(rules_.targets[--state_.target_index]);
        } else {
            state_.stacks[m.src].push_back(state_.stacks[m.dst].back());
            state_.stacks[m.dst].pop_back();
        }
        return true;
    }
    void reset() { state_ = initial_; history_.clear(); }
    const State& state() const { return state_; }
    const Rules& rules() const { return rules_; }
    int move_count() const { return static_cast<int>(history_.size()); }
    bool solved() const { return is_goal(state_, rules_); }

private:
    State initial_, state_;
    Rules rules_;
    std::vector<Move> history_;
};

}  // namespace ys
