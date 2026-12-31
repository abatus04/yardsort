#pragma once
#include <cctype>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <stdexcept>

#include "core.hpp"

namespace ys {

struct Level {
    std::string name, description;
    Rules rules;
    State initial;
    std::vector<std::string> names{""};  // byte value -> container name
    std::vector<Move> constructive;      // filled by generate()
};

// Small JSON reader for the level format only.
class LevelReader {
public:
    explicit LevelReader(std::string text) : t_(std::move(text)) {}

    Level read() {
        Level lv;
        std::map<std::string, char> ids;
        auto id = [&](const std::string& n) {
            auto it = ids.find(n);
            if (it != ids.end()) return it->second;
            if (lv.names.size() > 255) throw std::runtime_error("too many containers");
            const char c = static_cast<char>(lv.names.size());
            lv.names.push_back(n);
            return ids[n] = c;
        };
        expect('{');
        do {
            const std::string key = str();
            expect(':');
            if (key == "name") lv.name = str();
            else if (key == "description") lv.description = str();
            else if (key == "stack_count") lv.rules.stack_count = num();
            else if (key == "capacity") lv.rules.capacity = num();
            else if (key == "targets") list([&] { lv.rules.targets.push_back(id(str())); });
            else if (key == "stacks")
                list([&] {
                    Stack s;
                    list([&] { s.push_back(id(str())); });
                    lv.initial.stacks.push_back(s);
                });
            else throw std::runtime_error("unknown key: " + key);
        } while (eat(','));
        expect('}');
        if (static_cast<int>(lv.initial.stacks.size()) != lv.rules.stack_count)
            throw std::runtime_error("stacks length != stack_count");
        for (const auto& s : lv.initial.stacks)
            if (static_cast<int>(s.size()) > lv.rules.capacity)
                throw std::runtime_error("a stack exceeds capacity");
        return lv;
    }

private:
    bool eat(char c) {
        while (i_ < t_.size() && std::isspace(static_cast<unsigned char>(t_[i_]))) ++i_;
        if (i_ < t_.size() && t_[i_] == c) { ++i_; return true; }
        return false;
    }
    void expect(char c) {
        if (!eat(c)) throw std::runtime_error(std::string("bad level file, expected ") + c);
    }
    std::string str() {
        expect('"');
        std::string out;
        while (i_ < t_.size() && t_[i_] != '"') {
            char c = t_[i_++];
            if (c == '\\' && i_ < t_.size()) {
                c = t_[i_++];
                if (c == 'n') c = '\n';
                else if (c == 't') c = '\t';
            }
            out.push_back(c);
        }
        expect('"');
        return out;
    }
    int num() {
        eat(' ');
        std::size_t used = 0;
        const int v = std::stoi(t_.substr(i_, 12), &used);
        i_ += used;
        return v;
    }
    template <class F>
    void list(F item) {
        expect('[');
        if (eat(']')) return;
        do item(); while (eat(','));
        expect(']');
    }
    std::string t_;
    std::size_t i_ = 0;
};

inline Level load_level(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return LevelReader(ss.str()).read();
}

inline std::string quote(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        if (c == '\n') out += "\\n";
        else out += c;
    }
    return out + "\"";
}

inline std::string to_json(const Level& lv) {
    auto list = [&](const std::string& s) {
        std::string out = "[";
        for (std::size_t i = 0; i < s.size(); ++i)
            out += (i ? ", " : "") + quote(lv.names[static_cast<unsigned char>(s[i])]);
        return out + "]";
    };
    std::string out = "{\n  \"name\": " + quote(lv.name) + ",\n  \"description\": " + quote(lv.description) +
                      ",\n  \"stack_count\": " + std::to_string(lv.rules.stack_count) +
                      ",\n  \"capacity\": " + std::to_string(lv.rules.capacity) +
                      ",\n  \"targets\": " + list(lv.rules.targets) + ",\n  \"stacks\": [";
    for (std::size_t i = 0; i < lv.initial.stacks.size(); ++i) out += (i ? ", " : "") + list(lv.initial.stacks[i]);
    return out + "]\n}\n";
}

inline void save_level(const Level& lv, const std::string& path) {
    std::ofstream f(path);
    if (!f) throw std::runtime_error("cannot write " + path);
    f << to_json(lv);
}

// Reverse-scramble generator: solvable by construction.
inline Level generate(unsigned seed, int stacks, int capacity, int containers, int targets) {
    if (containers > stacks * capacity || containers > 255) throw std::runtime_error("too many containers");
    if (targets < 0 || targets > containers) throw std::runtime_error("invalid target count");
    std::mt19937 rng(seed);
    auto pick = [&](std::size_t n) { return rng() % n; };  // same result on every compiler

    Level lv;
    lv.name = "generated_seed" + std::to_string(seed);
    std::string all;
    for (int i = 0; i < containers; ++i) {
        lv.names.push_back(i < 26 ? std::string(1, static_cast<char>('A' + i)) : "C" + std::to_string(i));
        all.push_back(static_cast<char>(i + 1));
    }
    for (std::size_t i = all.size(); i > 1; --i) std::swap(all[i - 1], all[pick(i)]);
    lv.rules = {stacks, capacity, all.substr(0, targets)};

    State& s = lv.initial;
    s.stacks.assign(stacks, "");
    auto has_room = [&](int i) { return static_cast<int>(s.stacks[i].size()) < capacity; };
    for (std::size_t c = targets; c < all.size(); ++c) {
        std::vector<int> open;
        for (int i = 0; i < stacks; ++i)
            if (has_room(i)) open.push_back(i);
        s.stacks[open[pick(open.size())]].push_back(all[c]);
    }

    s.target_index = targets;
    const int steps = std::max(targets, containers * 2);
    for (int step = 0; step < steps; ++step) {
        const bool must_unretrieve = s.target_index > 0 && steps - step <= s.target_index;
        std::vector<std::pair<int, int>> options;  // src -1 = put a target back
        if (s.target_index > 0)
            for (int i = 0; i < stacks; ++i)
                if (has_room(i)) options.push_back({-1, i});
        if (!must_unretrieve)
            for (int a = 0; a < stacks; ++a)
                for (int b = 0; b < stacks; ++b)
                    if (a != b && !s.stacks[a].empty() && has_room(b)) options.push_back({a, b});
        if (options.empty()) break;
        const auto [a, b] = options[pick(options.size())];
        lv.constructive.insert(lv.constructive.begin(), a < 0 ? Move{b, -1} : Move{b, a});
        if (a < 0) {
            s.stacks[b].push_back(lv.rules.targets[--s.target_index]);
        } else {
            s.stacks[b].push_back(s.stacks[a].back());
            s.stacks[a].pop_back();
        }
    }
    return lv;
}

}  // namespace ys
