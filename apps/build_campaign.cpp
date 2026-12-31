// Rewrites the campaign level files after checking each one is solvable.
#include <filesystem>
#include <iostream>

#include "level.hpp"
#include "solvers.hpp"

using namespace ys;

int main() {
    std::vector<std::string> files;
    for (const auto& e : std::filesystem::directory_iterator("levels")) files.push_back(e.path().string());
    std::sort(files.begin(), files.end());
    for (const auto& path : files) {
        const Level lv = load_level(path);
        const Result r = solve_astar(lv.initial, lv.rules, h1, {10000, 0});
        if (!r.solvable) {
            std::cerr << path << " is not solvable within budget\n";
            return 1;
        }
        save_level(lv, path);
        std::cout << lv.name << ": " << r.minimum_moves << " moves\n";
    }
}
