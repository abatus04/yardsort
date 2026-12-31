// Writes states with their C++ answers so the browser engine can be checked against them.
#include <fstream>
#include <iostream>

#include "level.hpp"
#include "solvers.hpp"

using namespace ys;

static std::string state_json(const Level& l, const State& s) {
    std::string out = "{\"stacks\":[";
    for (std::size_t i = 0; i < s.stacks.size(); ++i) {
        out += i ? ",[" : "[";
        for (std::size_t k = 0; k < s.stacks[i].size(); ++k)
            out += (k ? ",\"" : "\"") + l.names[static_cast<unsigned char>(s.stacks[i][k])] + "\"";
        out += "]";
    }
    return out + "],\"targetIndex\":" + std::to_string(s.target_index) + "}";
}

int main() {
    std::ofstream f("tests/parity_fixtures.json");
    f << "[\n";
    int count = 0;
    for (unsigned seed = 0; count < 240; ++seed) {
        const Level l = generate(seed, 4, 3, 7, 4);
        std::string targets;
        for (char c : l.rules.targets)
            targets += (targets.empty() ? "\"" : ",\"") + l.names[static_cast<unsigned char>(c)] + "\"";
        State s = l.initial;
        for (int step = 0; step < 4 && count < 240; ++step) {
            const auto moves = legal_moves(s, l.rules);
            const Result b = solve_bfs(s, l.rules);
            f << (count ? ",\n" : "") << "{\"state\":" << state_json(l, s) << ",\"rules\":{\"stackCount\":4,\"capacity\":3,\"targets\":["
              << targets << "]},\"h0\":" << h0(s, l.rules) << ",\"h1\":" << h1(s, l.rules)
              << ",\"distance\":" << b.minimum_moves << ",\"moves\":[";
            for (std::size_t i = 0; i < moves.size(); ++i)
                f << (i ? "," : "") << "{\"src\":" << moves[i].src << ",\"dst\":" << moves[i].dst
                  << ",\"next\":" << state_json(l, apply_move(s, moves[i])) << "}";
            f << "]}";
            ++count;
            if (moves.empty()) break;
            s = apply_move(s, moves[(seed + step) % moves.size()]);
        }
    }
    f << "\n]\n";
    std::cout << count << " fixtures written\n";
}
