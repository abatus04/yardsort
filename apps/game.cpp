#include <filesystem>
#include <iostream>

#include "level.hpp"
#include "solvers.hpp"

using namespace ys;

static void draw(const Level& lv, const Yard& y) {
    const State& s = y.state();
    std::cout << "\n=== " << lv.name << " ===   moves: " << y.move_count() << "\nTruck wants: ";
    for (int i = s.target_index; i < lv.rules.target_count(); ++i)
        std::cout << lv.names[static_cast<unsigned char>(lv.rules.targets[i])] << ' ';
    std::cout << "\n\n";
    for (int row = lv.rules.capacity - 1; row >= 0; --row) {
        for (const auto& st : s.stacks) {
            std::string n = row < static_cast<int>(st.size()) ? lv.names[static_cast<unsigned char>(st[row])] : "";
            n.resize(3, ' ');
            std::cout << '[' << n << "] ";
        }
        std::cout << '\n';
    }
    for (std::size_t i = 0; i < s.stacks.size(); ++i) std::cout << "  " << i + 1 << "   ";
    std::cout << "\n\n";
}

static Result solve(const Yard& y) { return solve_astar(y.state(), y.rules(), h1, {8000, 0}); }

// Returns false if the player wants to quit the program.
static bool play(const Level& lv) {
    Yard y(lv.initial, lv.rules);
    const Result best = solve_astar(lv.initial, lv.rules, h1, {8000, 0});
    std::string line;
    while (!y.solved()) {
        draw(lv, y);
        std::cout << "move 'from to' | 'from t' (truck) | u undo | r reset | h hint | s solve | m menu | q quit\n> ";
        if (!std::getline(std::cin, line) || line == "q") return false;
        if (line == "m") return true;
        if (line == "u") { y.undo(); continue; }
        if (line == "r") { y.reset(); continue; }
        if (line == "h" || line == "s") {
            const Result res = solve(y);
            if (!res.solvable) { std::cout << "No solution found (unsolvable or over budget)\n"; continue; }
            for (const Move& m : res.moves) {
                const std::string to = m.is_retrieve() ? "t" : std::to_string(m.dst + 1);
                std::cout << "  " << m.src + 1 << ' ' << to << '\n';
                if (line == "h") break;
                y.apply(m);
            }
            continue;
        }
        std::istringstream in(line);
        int from = 0;
        std::string to;
        bool ok = false;
        if (in >> from >> to) {
            int dst = -1;
            if (to != "t") {
                std::istringstream number(to);
                ok = static_cast<bool>(number >> dst) && dst >= 1;
                --dst;
            } else {
                ok = true;
            }
            ok = ok && y.apply({from - 1, dst});
        }
        if (!ok) std::cout << "Illegal move\n";
    }
    draw(lv, y);
    std::cout << "Solved in " << y.move_count() << " moves.";
    if (best.solvable) {
        const int stars = y.move_count() <= best.minimum_moves ? 3 : y.move_count() <= best.minimum_moves * 1.2 ? 2 : 1;
        std::cout << " Optimal: " << best.minimum_moves << ". Stars: " << std::string(stars, '*');
    }
    std::cout << '\n';
    return true;
}

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    try {
        std::vector<std::string> files;
        for (const auto& e : fs::directory_iterator(argc > 1 ? argv[1] : "levels"))
            if (e.path().extension() == ".json") files.push_back(e.path().string());
        std::sort(files.begin(), files.end());
        std::vector<Level> levels;
        for (const auto& f : files) levels.push_back(load_level(f));
        std::string line;
        while (true) {
            std::cout << "\nYardSort\n";
            for (std::size_t i = 0; i < levels.size(); ++i) std::cout << "  " << i + 1 << ". " << levels[i].name << '\n';
            std::cout << "Level number (q to quit): ";
            if (!std::getline(std::cin, line) || line == "q") break;
            std::istringstream in(line);
            std::size_t n = 0;
            if (in >> n && n >= 1 && n <= levels.size() && !play(levels[n - 1])) break;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\nRun from the project folder, or pass the levels folder.\n";
        return 1;
    }
}
