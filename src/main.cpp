// Core Relay - raylib front end. All mission rules live in relay_core.
#include "raylib.h"
#include "relay_core.hpp"

#include <algorithm>
#include <cmath>
#include <string>

using namespace relay;

namespace {

enum class Mode { Planning, Running, Paused, Ended };

const Color robotColor[robotCount] = {{40, 110, 220, 255}, {40, 160, 90, 255}, {235, 130, 30, 255}};
const char robotLetter[robotCount] = {'E', 'S', 'R'};

constexpr int boardX = 50, boardY = 110, boardMax = 600;
constexpr int panelX = 710;

struct App {
    Level level = trainingLevel();
    Plans plans;
    Simulation sim{trainingLevel()};
    Mode mode = Mode::Planning;
    float accum = 0.0f;
    int selected = -1;
    std::string message = "Click a robot, then click a destination tile.";
    std::string mapLabel = "Fixed training map";
    std::string seedText = "42";
    bool seedFocus = false;
    bool generated = false;
    GeneratedLevel gen;

    int tileSize() const {
        return std::max(20, std::min(96, boardMax / std::max(rowCount(level), colCount(level))));
    }
    Rectangle boardRect() const {
        const int t = tileSize();
        return {(float)boardX, (float)boardY, (float)(t * colCount(level)), (float)(t * rowCount(level))};
    }
    Rectangle tileRect(Cell c) const {
        const int t = tileSize();
        return {(float)(boardX + c.col * t), (float)(boardY + c.row * t), (float)t, (float)t};
    }
    bool editable() const { return mode == Mode::Planning && sim.tick == 0; }

    void loadLevel(const Level& lvl, const std::string& label) {
        level = lvl;
        plans = Plans{};           // switching levels clears the old plans
        sim.load(level);
        mode = Mode::Planning;
        accum = 0.0f;
        selected = -1;
        mapLabel = label;
    }
    void loadFixed() {
        generated = false;
        loadLevel(trainingLevel(), "Fixed training map");
        message = "Fixed map loaded.";
    }
    void loadGenerated() {
        unsigned seed = seedText.empty() ? 0u : (unsigned)std::stoul(seedText);
        GeneratedLevel g = generateLevel(seed);
        if (!g.ok) { message = g.message; return; }
        gen = g;
        generated = true;
        loadLevel(g.level, "Generated map, seed " + std::to_string(seed) + ", attempt " +
                               std::to_string(g.attempts));
        message = g.message;
    }
    void reset() {
        sim.load(level);           // initial state, tick 0, history cleared; plans untouched
        mode = Mode::Planning;
        accum = 0.0f;
        message = "Reset. Plans kept - edit them or press Run.";
    }
    void afterTick() {
        if (sim.outcome != ReplayResult::Running) {
            mode = Mode::Ended;
            message = sim.outcome == ReplayResult::Delivered ? "Mission won!" : "Mission failed - Reset, edit the plan, try again.";
        }
    }
    void run() {
        if (mode == Mode::Planning) { sim.start(plans); mode = Mode::Running; }
        else if (mode == Mode::Paused) mode = Mode::Running;
    }
    void pause() { if (mode == Mode::Running) mode = Mode::Paused; }
    void step() {
        if (mode == Mode::Planning) sim.start(plans);
        else if (mode != Mode::Paused) return;
        sim.stepTick();
        mode = Mode::Paused;
        afterTick();
    }
    void update(float dt) {
        if (mode != Mode::Running) return;
        accum += dt;
        while (accum >= 0.5f && mode == Mode::Running) {
            sim.stepTick();
            accum -= 0.5f;
            afterTick();
        }
    }

    void clickBoard(Vector2 m, bool shift) {
        const Rectangle b = boardRect();
        if (!CheckCollisionPointRec(m, b)) return;          // ignore clicks outside the board
        const int t = tileSize();
        Cell c{(int)std::floor((m.y - b.y) / t), (int)std::floor((m.x - b.x) / t)};
        if (!editable()) { message = "Plans are locked during a run - press Reset to edit."; return; }
        // Clicking a robot selects it (unless it is already selected, or Shift is held).
        if (!shift)
            for (int r = 0; r < robotCount; ++r)
                if (r != selected && c == startOf(level, r)) {
                    selected = r;
                    message = std::string(robotName(r)) + " selected.";
                    return;
                }
        if (selected < 0) { message = "Select a robot first."; return; }
        message = appendRoute(level, plans, selected, c).message;
    }
};

bool button(Rectangle r, const char* label, bool enabled, Vector2 m, bool clicked) {
    const bool hover = enabled && CheckCollisionPointRec(m, r);
    DrawRectangleRec(r, !enabled ? Color{190, 190, 190, 255} : hover ? Color{90, 140, 230, 255} : Color{50, 90, 200, 255});
    const int w = MeasureText(label, 18);
    DrawText(label, (int)(r.x + (r.width - w) / 2), (int)(r.y + 9), 18, WHITE);
    return hover && clicked;
}

void drawBoard(const App& app) {
    const Level& L = app.level;
    const Simulation& S = app.sim;
    const int t = app.tileSize();
    for (int c = 0; c < colCount(L); ++c)
        DrawText(std::string(1, (char)('A' + c)).c_str(), boardX + c * t + t / 2 - 5, boardY - 22, 18, DARKGRAY);
    for (int r = 0; r < rowCount(L); ++r)
        DrawText(std::to_string(r + 1).c_str(), boardX - 22, boardY + r * t + t / 2 - 9, 18, DARKGRAY);

    for (int r = 0; r < rowCount(L); ++r)
        for (int c = 0; c < colCount(L); ++c) {
            Cell cell{r, c};
            Rectangle rect = app.tileRect(cell);
            Rectangle inner{rect.x + 1, rect.y + 1, rect.width - 2, rect.height - 2};
            if (isWall(L, cell)) { DrawRectangleRec(inner, DARKGRAY); continue; }
            Color fill{225, 225, 220, 255};
            const char* tag = nullptr;
            if (cell == L.plate) { fill = {170, 200, 245, 255}; tag = "PLATE"; }
            else if (cell == L.switchTile) { fill = {170, 235, 190, 255}; tag = "SWITCH"; }
            else if (cell == L.exit) { fill = {215, 185, 240, 255}; tag = "EXIT"; }
            else if (cell == L.cartParking) { fill = {235, 235, 195, 255}; tag = "PARK"; }
            DrawRectangleRec(inner, fill);
            if (cell == L.gate) {
                if (S.gateOpen()) { DrawRectangleLinesEx(inner, 4, DARKGREEN); tag = "GATE open"; }
                else { DrawRectangleRec({inner.x + 6, inner.y + 6, inner.width - 12, inner.height - 12}, {150, 90, 40, 255}); tag = "GATE shut"; }
            }
            if (tag) DrawText(tag, (int)inner.x + 4, (int)inner.y + 3, 12, BLACK);
            if (cell == L.core && !S.hasCore)
                DrawCircle((int)(rect.x + t / 2), (int)(rect.y + t * 0.72f), t * 0.14f, GOLD);
        }

    // planned routes
    for (int r = 0; r < robotCount; ++r) {
        int idx = 0;
        for (const auto& cmd : commandsOf(app.plans, r)) {
            if (!cmd) continue;
            ++idx;
            Rectangle rc = app.tileRect(*cmd);
            Color col = robotColor[r];
            col.a = (r == app.selected) ? 255 : 120;
            DrawCircle((int)(rc.x + rc.width / 2 + (r - 1) * 14), (int)(rc.y + rc.height - 14), r == app.selected ? 10.0f : 7.0f, col);
            DrawText(std::to_string(idx).c_str(), (int)(rc.x + rc.width / 2 + (r - 1) * 14) - 4, (int)(rc.y + rc.height - 20), 12, WHITE);
        }
    }

    // cart
    {
        Rectangle rc = app.tileRect(S.cart);
        DrawRectangle((int)rc.x + t / 4, (int)rc.y + t / 3, t / 2, t / 3, S.cartFrozen ? Color{90, 90, 200, 255} : Color{120, 120, 120, 255});
        DrawText(S.cartFrozen ? "CART (frozen)" : "CART", (int)rc.x + 4, (int)rc.y + t - 16, 12, BLACK);
    }
    // robots
    for (int r = 0; r < robotCount; ++r) {
        Rectangle rc = app.tileRect(S.pos[r]);
        const int cx = (int)(rc.x + rc.width / 2), cy = (int)(rc.y + rc.height / 2);
        DrawCircle(cx, cy, t * 0.28f, robotColor[r]);
        const char s[2] = {robotLetter[r], 0};
        DrawText(s, cx - 7, cy - 11, 22, WHITE);
        if (r == Runner && S.hasCore) DrawCircleLines(cx, cy, t * 0.28f + 4, GOLD);
        if (r == app.selected) DrawRectangleLinesEx(rc, 4, YELLOW);
    }
    // blocked highlight
    for (int r = 0; r < robotCount; ++r)
        if (S.blocked[r].blocked) DrawRectangleLinesEx(app.tileRect(S.blocked[r].dest), 5, RED);
}

void drawPanel(App& app, Vector2 m, bool clicked) {
    const Simulation& S = app.sim;
    DrawText("Core Relay", panelX, 20, 34, DARKGRAY);
    DrawText(app.mapLabel.c_str(), panelX, 62, 18, GRAY);

    const bool planning = app.editable();
    if (button({panelX, 100, 105, 38}, "Run", app.mode == Mode::Planning || app.mode == Mode::Paused, m, clicked)) app.run();
    if (button({panelX + 115, 100, 105, 38}, "Pause", app.mode == Mode::Running, m, clicked)) app.pause();
    if (button({panelX + 230, 100, 105, 38}, "Step", app.mode == Mode::Planning || app.mode == Mode::Paused, m, clicked)) app.step();
    if (button({panelX + 345, 100, 105, 38}, "Reset", true, m, clicked)) app.reset();

    if (button({panelX, 148, 105, 38}, "Wait", planning && app.selected >= 0, m, clicked)) {
        appendWait(app.plans, app.selected);
        app.message = std::string(robotName(app.selected)) + ": Wait added.";
    }
    if (button({panelX + 115, 148, 135, 38}, "Clear Plan", planning && app.selected >= 0, m, clicked)) {
        clearPlan(app.plans, app.selected);
        app.message = std::string(robotName(app.selected)) + " plan cleared.";
    }
    if (button({panelX + 260, 148, 190, 38}, "Load Solution", planning && app.generated, m, clicked)) {
        app.plans = app.gen.plans;
        app.message = "Winning replay loaded - press Run.";
    }

    if (button({panelX, 196, 120, 38}, "Fixed Map", true, m, clicked)) app.loadFixed();
    DrawText("Seed:", panelX + 132, 206, 18, DARKGRAY);
    Rectangle seedBox{panelX + 190, 196, 120, 38};
    DrawRectangleRec(seedBox, WHITE);
    DrawRectangleLinesEx(seedBox, 2, app.seedFocus ? BLUE : GRAY);
    DrawText(app.seedText.c_str(), (int)seedBox.x + 8, (int)seedBox.y + 9, 20, BLACK);
    if (clicked) app.seedFocus = CheckCollisionPointRec(m, seedBox);
    if (button({panelX + 320, 196, 130, 38}, "Generate", true, m, clicked)) app.loadGenerated();

    const char* modeText = app.mode == Mode::Planning ? "PLANNING" : app.mode == Mode::Running ? "RUNNING"
                           : app.mode == Mode::Paused ? "PAUSED" : "ENDED";
    DrawText(TextFormat("Tick %d / %d     %s", S.tick, tickLimit, modeText), panelX, 252, 22, BLACK);
    const char* res = S.outcome == ReplayResult::Delivered ? "WON - core delivered" : S.outcome == ReplayResult::Failed ? "FAILED - deadline reached" : "In progress";
    DrawText(TextFormat("Outcome: %s", res), panelX, 282, 18, S.outcome == ReplayResult::Failed ? RED : S.outcome == ReplayResult::Delivered ? DARKGREEN : DARKGRAY);
    DrawText(TextFormat("Gate: %s    Cart: %s    Core: %s", S.gateOpen() ? "open" : "closed", S.cartFrozen ? "frozen" : "moving", S.hasCore ? "carried" : "on map"), panelX, 308, 16, DARKGRAY);

    DrawText("Plans (next command highlighted)", panelX, 344, 18, DARKGRAY);
    for (int r = 0; r < robotCount; ++r) {
        const int y = 372 + r * 34;
        DrawRectangle(panelX, y, 450, 30, r == app.selected ? Color{255, 245, 190, 255} : Color{240, 240, 240, 255});
        DrawCircle(panelX + 15, y + 15, 11, robotColor[r]);
        const char s[2] = {robotLetter[r], 0};
        DrawText(s, panelX + 10, y + 7, 16, WHITE);
        const auto& cmds = commandsOf(app.plans, r);
        const int done = app.mode == Mode::Planning ? 0 : (int)cmds.size() - (int)S.queue[r].size();
        int x = panelX + 36;
        for (size_t i = 0; i < cmds.size(); ++i) {
            std::string tok = cmds[i] ? cellName(*cmds[i]) : "wait";
            const int w = MeasureText(tok.c_str(), 16);
            if (x + w > panelX + 440) { DrawText("...", x, y + 7, 16, GRAY); break; }
            if ((int)i == done && app.mode != Mode::Planning && !S.queue[r].empty())
                DrawRectangle(x - 3, y + 3, w + 6, 24, YELLOW);
            DrawText(tok.c_str(), x, y + 7, 16, (int)i < done ? GRAY : BLACK);
            x += w + 12;
        }
        if (cmds.empty()) DrawText("(empty)", x, y + 7, 16, GRAY);
    }
    DrawText(TextFormat("Next:  E %s    S %s    R %s", S.nextCommandText(Engineer).c_str(), S.nextCommandText(Scout).c_str(), S.nextCommandText(Runner).c_str()), panelX, 478, 16, DARKGRAY);

    DrawText("Recent events", panelX, 508, 18, DARKGRAY);
    const int total = (int)S.history.size();
    for (int i = std::max(0, total - 7), row = 0; i < total; ++i, ++row) {
        const bool isBlock = S.history[i].find("blocked") != std::string::npos;
        DrawText(S.history[i].c_str(), panelX, 534 + row * 20, 14, isBlock ? RED : DARKGRAY);
    }
    DrawText(app.message.c_str(), 50, 690, 18, DARKBLUE);
}

} // namespace

int main() {
    InitWindow(1200, 730, "Core Relay");
    SetTargetFPS(60);
    App app;

    while (!WindowShouldClose()) {
        const Vector2 m = GetMousePosition();
        const bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

        if (app.seedFocus) {
            for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed())
                if (ch >= '0' && ch <= '9' && app.seedText.size() < 9) app.seedText.push_back((char)ch);
            if (IsKeyPressed(KEY_BACKSPACE) && !app.seedText.empty()) app.seedText.pop_back();
            if (IsKeyPressed(KEY_ENTER)) app.loadGenerated();
        }
        if (IsKeyPressed(KEY_SPACE) && !app.seedFocus) {
            if (app.mode == Mode::Running) app.pause(); else app.run();
        }
        if (clicked) app.clickBoard(m, IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
        app.update(GetFrameTime());

        BeginDrawing();
        ClearBackground(RAYWHITE);
        drawBoard(app);
        drawPanel(app, m, clicked);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
