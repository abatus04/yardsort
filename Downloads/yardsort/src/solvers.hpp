#pragma once
#include <chrono>
#include <climits>
#include <deque>
#include <queue>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

#include "core.hpp"

namespace ys {

using Heuristic = int (*)(const State&, const Rules&);

inline int h0(const State& s, const Rules& r) { return std::max(0, r.target_count() - s.target_index); }

// Unique containers that must be moved out of the way of some remaining target.
inline int forced_blockers(const State& s, const Rules& r) {
    if (is_goal(s, r)) return 0;
    int order[256];
    std::fill(order, order + 256, -1);
    for (int i = s.target_index; i < r.target_count(); ++i)
        order[static_cast<unsigned char>(r.targets[i])] = i;
    bool blocker[256] = {false};
    int count = 0;
    for (int i = s.target_index; i < r.target_count(); ++i) {
        for (const auto& st : s.stacks) {
            const auto pos = st.find(r.targets[i]);
            if (pos == Stack::npos) continue;
            for (auto k = pos + 1; k < st.size(); ++k) {
                const auto c = static_cast<unsigned char>(st[k]);
                if ((order[c] < 0 || order[c] > i) && !blocker[c]) {
                    blocker[c] = true;
                    ++count;
                }
            }
            break;
        }
    }
    return count;
}

inline int h1(const State& s, const Rules& r) {
    const int rem = h0(s, r);
    return rem == 0 ? 0 : rem + forced_blockers(s, r);
}

inline int h2(const State& s, const Rules& r) {
    const int base = h1(s, r);
    if (base == 0) return 0;
    int free_slots = 0;
    for (const auto& st : s.stacks) free_slots += r.capacity - static_cast<int>(st.size());
    return base + std::max(0, forced_blockers(s, r) - free_slots);
}

struct Budget {
    double max_ms = 0;       // 0 = unlimited
    long long max_states = 0;  // 0 = unlimited
};

struct Result {
    bool solvable = false;
    int minimum_moves = -1;
    std::vector<Move> moves;
    long long expanded = 0, generated = 0, duplicates = 0, peak_frontier = 0;
    long long table_peak = 0;  // IDA* transposition table only
    double runtime_ms = 0;
    bool timed_out = false;
    std::string budget_reason;
};

class Timer {
public:
    double ms() const {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0_).count();
    }

private:
    std::chrono::steady_clock::time_point t0_ = std::chrono::steady_clock::now();
};

using ParentMap = std::unordered_map<std::string, std::pair<std::string, Move>>;

inline void finish_path(Result& res, const ParentMap& parent, const std::string& start, std::string k) {
    while (k != start) {
        const auto& p = parent.at(k);
        res.moves.push_back(p.second);
        k = p.first;
    }
    std::reverse(res.moves.begin(), res.moves.end());
    res.solvable = true;
    res.minimum_moves = static_cast<int>(res.moves.size());
}

inline bool over_budget(Result& res, const Budget& b, const Timer& t, long long tick) {
    if (b.max_states > 0 && res.expanded >= b.max_states) res.budget_reason = "state_budget";
    else if (b.max_ms > 0 && tick % 256 == 0 && t.ms() > b.max_ms) res.budget_reason = "time_budget";
    else return false;
    res.timed_out = true;
    return true;
}

inline Result solve_bfs(const State& start, const Rules& r, Budget budget = {}, bool symmetry = false) {
    Timer timer;
    Result res;
    res.generated = res.peak_frontier = 1;
    if (is_goal(start, r)) {
        res.solvable = true;
        res.minimum_moves = 0;
        return res;
    }
    const std::string start_key = key_of(start, symmetry);
    std::deque<State> frontier{start};
    std::unordered_set<std::string> visited{start_key};
    ParentMap parent;
    while (!frontier.empty()) {
        res.peak_frontier = std::max<long long>(res.peak_frontier, frontier.size());
        const State cur = std::move(frontier.front());
        frontier.pop_front();
        const std::string cur_key = key_of(cur, symmetry);
        ++res.expanded;
        if (over_budget(res, budget, timer, res.expanded)) break;
        for (const Move& m : legal_moves(cur, r)) {
            State next = apply_move(cur, m);
            ++res.generated;
            std::string k = key_of(next, symmetry);
            if (!visited.insert(k).second) {
                ++res.duplicates;
                continue;
            }
            parent[k] = {cur_key, m};
            if (is_goal(next, r)) {
                finish_path(res, parent, start_key, k);
                res.runtime_ms = timer.ms();
                return res;
            }
            frontier.push_back(std::move(next));
        }
    }
    res.runtime_ms = timer.ms();
    return res;
}

inline Result solve_astar(const State& start, const Rules& r, Heuristic h, Budget budget = {},
                          bool symmetry = false, bool fifo_ties = false) {
    Timer timer;
    Result res;
    res.generated = res.peak_frontier = 1;
    // (f, -g, insertion order, key): ties on f prefer deeper nodes, then FIFO.
    using Entry = std::tuple<int, int, long long, std::string>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    const std::string start_key = key_of(start, symmetry);
    std::unordered_map<std::string, std::pair<int, State>> best{{start_key, {0, start}}};
    ParentMap parent;
    long long order = 0;
    open.emplace(h(start, r), 0, order++, start_key);
    while (!open.empty()) {
        res.peak_frontier = std::max<long long>(res.peak_frontier, open.size());
        const std::string key = std::get<3>(open.top());
        const int g = fifo_ties ? best.at(key).first : -std::get<1>(open.top());
        const int f_popped = std::get<0>(open.top());
        open.pop();
        const auto& entry = best.at(key);
        // stale entry: a cheaper path to this state was found later
        if (g > entry.first || (fifo_ties && f_popped > entry.first + h(entry.second, r))) continue;
        const State cur = entry.second;
        if (is_goal(cur, r)) {
            finish_path(res, parent, start_key, key);
            break;
        }
        ++res.expanded;
        if (over_budget(res, budget, timer, res.expanded)) break;
        for (const Move& m : legal_moves(cur, r)) {
            State next = apply_move(cur, m);
            ++res.generated;
            std::string k = key_of(next, symmetry);
            const auto it = best.find(k);
            if (it != best.end() && g + 1 >= it->second.first) {
                ++res.duplicates;
                continue;
            }
            const int f = g + 1 + h(next, r);
            parent[k] = {key, m};
            best[k] = {g + 1, std::move(next)};
            open.emplace(f, fifo_ties ? 0 : -(g + 1), order++, std::move(k));
        }
    }
    res.runtime_ms = timer.ms();
    return res;
}

// IDA*. With transposition=false, only cycles on the current path are pruned.
class IdaStar {
public:
    IdaStar(const Rules& r, Heuristic h, Budget b, bool transposition)
        : r_(r), h_(h), budget_(b), transposition_(transposition) {}

    Result solve(const State& start) {
        res_.peak_frontier = 0;
        int threshold = h_(start, r_);
        while (true) {
            path_.clear();
            on_path_.clear();
            table_.clear();
            const int t = search(start, 0, threshold);
            if (res_.timed_out) break;
            if (t == kFound) {
                res_.solvable = true;
                res_.moves = path_;
                res_.minimum_moves = static_cast<int>(path_.size());
                break;
            }
            if (t == INT_MAX) break;
            threshold = t;
        }
        res_.runtime_ms = timer_.ms();
        return res_;
    }

private:
    static constexpr int kFound = -1;

    int search(const State& node, int g, int threshold) {
        if (over_budget(res_, budget_, timer_, ++ticks_)) return kFound;
        const int f = g + h_(node, r_);
        if (f > threshold) return f;
        if (is_goal(node, r_)) return kFound;
        const std::string key = key_of(node);
        if (transposition_) {
            const auto it = table_.find(key);
            if (it != table_.end() && it->second <= g) {
                ++res_.duplicates;
                return INT_MAX;
            }
            table_[key] = g;
            res_.table_peak = std::max<long long>(res_.table_peak, table_.size());
        } else {
            on_path_.insert(key);
        }
        ++res_.expanded;
        int min_exceed = INT_MAX;
        for (const Move& m : legal_moves(node, r_)) {
            const State next = apply_move(node, m);
            ++res_.generated;
            if (!transposition_ && on_path_.count(key_of(next))) {
                ++res_.duplicates;
                continue;
            }
            path_.push_back(m);
            const int t = search(next, g + 1, threshold);
            res_.peak_frontier = std::max<long long>(res_.peak_frontier, path_.size());
            if (t == kFound) return kFound;
            path_.pop_back();
            min_exceed = std::min(min_exceed, t);
        }
        if (!transposition_) on_path_.erase(key);
        return min_exceed;
    }

    Rules r_;
    Heuristic h_;
    Budget budget_;
    bool transposition_;
    Timer timer_;
    Result res_;
    long long ticks_ = 0;
    std::vector<Move> path_;
    std::unordered_set<std::string> on_path_;
    std::unordered_map<std::string, int> table_;
};

inline Result solve_ida(const State& s, const Rules& r, Heuristic h, Budget b = {}, bool tt = false) {
    return IdaStar(r, h, b, tt).solve(s);
}

}  // namespace ys
