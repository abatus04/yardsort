#include <cmath>
#include <cstring>
#include <filesystem>

#include "level.hpp"
#include "raylib.h"
#include "session.hpp"

using namespace ys;

namespace {
constexpr int W = 1180, H = 780, FLOOR = 620, SW = 92, GAP = 26, CH = 44;
const Color BG{20, 24, 32, 255}, PANEL{30, 36, 48, 255}, INK{230, 234, 240, 255}, MUTED{140, 150, 165, 255},
    ACCENT{90, 170, 255, 255}, GOOD{90, 210, 140, 255}, BAD{230, 90, 90, 255}, LINE{60, 70, 88, 255},
    PICK{255, 210, 90, 255};
const Color PALETTE[] = {{230, 111, 81, 255}, {233, 196, 106, 255}, {42, 157, 143, 255}, {244, 162, 97, 255},
                         {129, 178, 154, 255}, {231, 111, 143, 255}, {94, 96, 206, 255}, {247, 127, 0, 255},
                         {76, 149, 108, 255}, {168, 100, 168, 255}, {0, 150, 199, 255}};

void text(const std::string& s, int x, int y, int size, Color c) { DrawText(s.c_str(), x, y, size, c); }
void centered(const std::string& s, int cx, int y, int size, Color c) {
    text(s, cx - MeasureText(s.c_str(), size) / 2, y, size, c);
}
Color colour(const std::string& name) {
    unsigned h = 0;
    for (char c : name) h = h * 31 + static_cast<unsigned char>(c);
    return PALETTE[h % (sizeof(PALETTE) / sizeof(PALETTE[0]))];
}
void box(Rectangle r, const std::string& name) {
    DrawRectangleRounded(r, 0.2f, 6, colour(name));
    centered(name, static_cast<int>(r.x + r.width / 2), static_cast<int>(r.y + r.height / 2 - 10), 20, BG);
}
bool button(Rectangle r, const char* label) {
    const bool over = CheckCollisionPointRec(GetMousePosition(), r);
    DrawRectangleRounded(r, 0.25f, 6, over ? ACCENT : PANEL);
    centered(label, static_cast<int>(r.x + r.width / 2), static_cast<int>(r.y + 13), 20, over ? BG : INK);
    return over && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

struct App {
    std::vector<Level> levels;
    int current = -1;  // -1 = menu
    Session g;
    double message_until = 0, next_step = 0, hint_until = 0;
    std::string shown;

    void load(int i) {
        current = i;
        g.load(levels[i]);
        shown.clear();
    }

    void menu() {
        centered("YARDSORT", W / 2, 40, 44, INK);
        centered("Container yard retrieval puzzle", W / 2, 95, 18, MUTED);
        const Vector2 mouse = GetMousePosition();
        for (int i = 0; i < static_cast<int>(levels.size()); ++i) {
            const Rectangle r{50.f + (i % 3) * 370, 140.f + (i / 3) * 120, 340, 100};
            const bool over = CheckCollisionPointRec(mouse, r);
            DrawRectangleRounded(r, 0.15f, 6, over ? ACCENT : PANEL);
            const Level& lv = levels[i];
            text(std::to_string(i + 1) + ". " + lv.name, r.x + 16, r.y + 18, 22, over ? BG : INK);
            text(lv.description.substr(0, 40), r.x + 16, r.y + 46, 10, over ? BG : MUTED);
            text(std::to_string(lv.rules.stack_count) + " stacks x " + std::to_string(lv.rules.capacity) + "  |  " +
                     std::to_string(lv.rules.target_count()) + " targets",
                 r.x + 16, r.y + 62, 16, over ? BG : MUTED);
            if (over && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) { load(i); return; }
        }
    }

    void play() {
        const Level& lv = g.level;
        const State& s = g.yard.state();
        const double now = GetTime();
        if (!g.queue.empty() && now >= next_step) {
            g.step();
            hint_until = next_step = now + 0.5;
        }
        if (now > hint_until && g.queue.empty()) g.hint = {-1, -1};
        if (!g.message.empty()) {
            shown = g.message;
            g.message.clear();
            message_until = now + 1.5;
        }

        text("YARDSORT", 40, 28, 40, INK);
        text(lv.name, 40, 84, 24, ACCENT);
        text("Moves: " + std::to_string(g.yard.move_count()), 40, 118, 20, INK);
        if (g.optimal >= 0) text("Optimal: " + std::to_string(g.optimal), 170, 118, 20, MUTED);
        if (now < message_until) text(shown, 40, 150, 18, BAD);

        const int n = lv.rules.stack_count;
        const int x0 = std::max(40, (W - 320 - (n * SW + (n - 1) * GAP)) / 2 + 40);
        const bool click = IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && g.queue.empty() && !g.yard.solved();
        for (int i = 0; i < n; ++i) {
            const float x = static_cast<float>(x0 + i * (SW + GAP));
            const Rectangle area{x, 190, SW, FLOOR - 190};
            DrawRectangle(x, FLOOR, SW, 8, LINE);
            for (int k = 0; k < static_cast<int>(s.stacks[i].size()); ++k)
                box({x, static_cast<float>(FLOOR - (k + 1) * (CH + 4)), SW, CH},
                    lv.names[static_cast<unsigned char>(s.stacks[i][k])]);
            if (i == g.selected) DrawRectangleLinesEx(area, 3, PICK);
            if (i == g.hint.src) DrawRectangleLinesEx(area, 3, ACCENT);
            if (i == g.hint.dst) DrawRectangleLinesEx(area, 3, GOOD);
            centered(std::to_string(i + 1), x + SW / 2, FLOOR + 18, 18, MUTED);
            if (click && CheckCollisionPointRec(GetMousePosition(), area)) g.click_stack(i);
        }

        const Rectangle truck{W - 220.f, 150, 180, 500};
        DrawRectangleRoundedLines(truck, 0.08f, 6, g.hint.src >= 0 && g.hint.is_retrieve() ? GOOD : LINE);
        centered("TRUCK (click)", W - 130, 162, 18, MUTED);
        for (int i = 0; i < lv.rules.target_count(); ++i) {
            const Rectangle r{W - 205.f + (i % 3) * 52, 195.f + (i / 3) * 48, 46, 40};
            if (i < s.target_index) DrawRectangleRounded(r, 0.2f, 6, PANEL);
            else box(r, lv.names[static_cast<unsigned char>(lv.rules.targets[i])]);
            if (i == s.target_index) DrawRectangleLinesEx(r, 3, PICK);
        }
        if (click && CheckCollisionPointRec(GetMousePosition(), truck)) g.click_truck();

        const char* labels[] = {"Reset", "Undo", "Hint", "Solve", "Menu"};
        for (int i = 0; i < 5; ++i) {
            if (!button({40.f + i * 142, 700, 128, 44}, labels[i])) continue;
            if (i == 0) g.reset();
            if (i == 1) g.undo();
            if (i == 2 && g.ask(false)) hint_until = now + 2.5;
            if (i == 3) g.ask(true);
            if (i == 4) { current = -1; return; }
        }

        if (g.yard.solved()) {
            const int m = g.yard.move_count();
            const int stars = stars_for(m, g.optimal);
            DrawRectangle(0, 190, W - 240, 430, {10, 12, 18, 225});
            centered("LEVEL COMPLETE", (W - 240) / 2, 260, 40, GOOD);
            centered("Your moves: " + std::to_string(m) + "    Optimal: " + std::to_string(g.optimal), (W - 240) / 2, 340, 24, INK);
            for (int i = 0; i < 3; ++i)
                DrawPoly({(W - 240) / 2.f - 70 + i * 70, 430}, 5, 28, -90, i < stars ? PICK : LINE);
            centered("Use Menu or Reset below", (W - 240) / 2, 520, 18, MUTED);
        }
    }
};
}  // namespace

// Usage: yardsort-gui [levels_dir] [--screenshot out.png]
int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    std::string dir = "levels", shot;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) shot = argv[++i];
        else dir = argv[i];
    }
    App app;
    try {
        std::vector<std::string> files;
        for (const auto& e : fs::directory_iterator(dir))
            if (e.path().extension() == ".json") files.push_back(e.path().string());
        std::sort(files.begin(), files.end());
        for (const auto& f : files) app.levels.push_back(load_level(f));
        if (app.levels.empty()) throw std::runtime_error("no levels found");
    } catch (const std::exception& e) {
        TraceLog(LOG_ERROR, "%s (run from the project folder)", e.what());
        return 1;
    }
    InitWindow(W, H, "YardSort");
    SetTargetFPS(60);
    if (!shot.empty()) app.load(8);
    for (int frame = 0; !WindowShouldClose(); ++frame) {
        BeginDrawing();
        ClearBackground(BG);
        if (app.current < 0) app.menu();
        else app.play();
        EndDrawing();
        if (!shot.empty() && frame == 5) { TakeScreenshot(shot.c_str()); break; }
    }
    CloseWindow();
}
