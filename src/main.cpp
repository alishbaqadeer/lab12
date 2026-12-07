// Core Relay - Task 8: plan routes with the mouse.
// Click a robot to select it, then click a destination tile to append a BFS route
// from its planned endpoint. Wait adds one idle tick; Clear Plan empties only the
// selected robot's list. Playback controls arrive in Task 9; for now Space steps
// the current plan one tick (plans lock until R resets) so you can test what you built.
#include "raylib.h"
#include "relay_core.hpp"

#include <algorithm>
#include <cmath>
#include <string>

using namespace relay;

namespace {

const Color robotColor[robotCount] = {{40, 110, 220, 255}, {40, 160, 90, 255}, {235, 130, 30, 255}};
const char robotLetter[robotCount] = {'E', 'S', 'R'};

constexpr int boardX = 50, boardY = 110, boardMax = 600;
constexpr int panelX = 710;

struct App {
    Level level = trainingLevel();
    Plans plans;                          // the editable command lists
    Simulation sim{trainingLevel()};
    int selected = -1;                    // -1 = nobody selected
    std::string mapLabel = "Fixed training map";
    std::string seedText = "42";
    bool seedFocus = false;
    std::string message = "Click a robot, then click a destination tile.";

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
    bool editable() const { return sim.tick == 0; }

    void loadLevel(const Level& lvl, const std::string& label) {
        level = lvl;
        plans = Plans{};                  // switching levels clears the old plans
        selected = -1;
        sim.load(level);
        mapLabel = label;
    }
    void loadFixed() {
        loadLevel(trainingLevel(), "Fixed training map");
        message = "Fixed map loaded. Plans cleared.";
    }
    void loadGenerated() {
        const unsigned seed = seedText.empty() ? 0u : (unsigned)std::stoul(seedText);
        GeneratedLevel g = generateLevel(seed);
        if (!g.ok) { message = g.message; return; }
        loadLevel(g.level, "Generated map, seed " + std::to_string(seed) + ", attempt " + std::to_string(g.attempts));
        message = g.message + ". Plans cleared.";
    }

    // Temporary test aid until Task 9 adds the real controls.
    void previewStep() {
        if (sim.tick == 0) sim.start(plans);
        sim.stepTick();
    }
    void previewReset() { sim.load(level); message = "Reset. Plans kept."; }

    void clickBoard(Vector2 m, bool shift) {
        const Rectangle b = boardRect();
        if (!CheckCollisionPointRec(m, b)) return;        // ignore clicks outside the board
        // Subtract the board origin, divide by the tile size, round down.
        const int t = tileSize();
        const Cell c{(int)std::floor((m.y - b.y) / t), (int)std::floor((m.x - b.x) / t)};

        if (!editable()) { message = "Plans are locked after the first tick - press R to reset."; return; }

        // Clicking a robot selects it (unless it is already selected, or Shift is held).
        if (!shift)
            for (int r = 0; r < robotCount; ++r)
                if (r != selected && c == startOf(level, r)) {
                    selected = r;
                    message = std::string(robotName(r)) + " selected.";
                    return;
                }
        if (selected < 0) { message = "Select a robot first."; return; }
        message = appendRoute(level, plans, selected, c).message;   // rejected targets leave the plan alone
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
            const Cell cell{r, c};
            const Rectangle rect = app.tileRect(cell);
            const Rectangle inner{rect.x + 1, rect.y + 1, rect.width - 2, rect.height - 2};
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

    // Planned routes: numbered dots in each robot's colour, bigger for the selected robot.
    for (int r = 0; r < robotCount; ++r) {
        int step = 0;
        for (const auto& cmd : commandsOf(app.plans, r)) {
            if (!cmd) continue;
            ++step;
            const Rectangle rc = app.tileRect(*cmd);
            Color col = robotColor[r];
            col.a = (r == app.selected) ? 255 : 120;
            const int dx = (int)(rc.x + rc.width / 2 + (r - 1) * 14), dy = (int)(rc.y + rc.height - 14);
            DrawCircle(dx, dy, r == app.selected ? 10.0f : 7.0f, col);
            DrawText(std::to_string(step).c_str(), dx - 4, dy - 6, 12, WHITE);
        }
    }

    const Rectangle cr = app.tileRect(S.cart);
    DrawRectangle((int)cr.x + t / 4, (int)cr.y + t / 3, t / 2, t / 3, S.cartFrozen ? Color{90, 90, 200, 255} : Color{120, 120, 120, 255});
    DrawText(S.cartFrozen ? "CART frozen" : "CART moving", (int)cr.x + 4, (int)cr.y + t - 16, 12, BLACK);

    for (int r = 0; r < robotCount; ++r) {
        const Rectangle rc = app.tileRect(S.pos[r]);
        const int cx = (int)(rc.x + rc.width / 2), cy = (int)(rc.y + rc.height / 2);
        DrawCircle(cx, cy, t * 0.28f, robotColor[r]);
        const char s[2] = {robotLetter[r], 0};
        DrawText(s, cx - 7, cy - 11, 22, WHITE);
        if (r == Runner && S.hasCore) DrawCircleLines(cx, cy, t * 0.28f + 4, GOLD);
        if (r == app.selected) DrawRectangleLinesEx(rc, 4, YELLOW);   // selection highlight
    }
}

void drawPanel(App& app, Vector2 m, bool clicked) {
    DrawText("Core Relay", panelX, 20, 34, DARKGRAY);
    DrawText(app.mapLabel.c_str(), panelX, 62, 18, GRAY);

    const bool canEdit = app.editable() && app.selected >= 0;
    if (button({panelX, 100, 120, 38}, "Wait", canEdit, m, clicked)) {
        appendWait(app.plans, app.selected);
        app.message = std::string(robotName(app.selected)) + ": Wait added.";
    }
    if (button({panelX + 130, 100, 160, 38}, "Clear Plan", canEdit, m, clicked)) {
        clearPlan(app.plans, app.selected);   // only the selected robot's list
        app.message = std::string(robotName(app.selected)) + " plan cleared.";
    }

    if (button({panelX, 148, 120, 38}, "Fixed Map", true, m, clicked)) app.loadFixed();
    DrawText("Seed:", panelX + 132, 158, 18, DARKGRAY);
    const Rectangle seedBox{panelX + 190, 148, 120, 38};
    DrawRectangleRec(seedBox, WHITE);
    DrawRectangleLinesEx(seedBox, 2, app.seedFocus ? BLUE : GRAY);
    DrawText(app.seedText.c_str(), (int)seedBox.x + 8, (int)seedBox.y + 9, 20, BLACK);
    if (clicked) app.seedFocus = CheckCollisionPointRec(m, seedBox);
    if (button({panelX + 320, 148, 130, 38}, "Generate", true, m, clicked)) app.loadGenerated();

    DrawText("Command rows (one per robot)", panelX, 214, 18, DARKGRAY);
    for (int r = 0; r < robotCount; ++r) {
        const int y = 244 + r * 36;
        DrawRectangle(panelX, y, 450, 32, r == app.selected ? Color{255, 245, 190, 255} : Color{240, 240, 240, 255});
        DrawCircle(panelX + 16, y + 16, 12, robotColor[r]);
        const char s[2] = {robotLetter[r], 0};
        DrawText(s, panelX + 11, y + 8, 16, WHITE);
        const auto& cmds = commandsOf(app.plans, r);
        int x = panelX + 38;
        for (size_t i = 0; i < cmds.size(); ++i) {
            const std::string tok = cmds[i] ? cellName(*cmds[i]) : "wait";
            const int w = MeasureText(tok.c_str(), 16);
            if (x + w > panelX + 440) { DrawText("...", x, y + 8, 16, GRAY); break; }
            DrawText(tok.c_str(), x, y + 8, 16, BLACK);
            x += w + 12;
        }
        if (cmds.empty()) DrawText("(empty)", x, y + 8, 16, GRAY);
    }

    DrawText("Click a robot to select it. Click a tile to add a route.", panelX, 370, 16, DARKGRAY);
    DrawText("Shift+click picks a tile that holds another robot.", panelX, 392, 16, DARKGRAY);
    DrawText("Test aid: Space = step the plan, R = reset (Task 9 adds real controls)", panelX, 430, 16, DARKBLUE);
    DrawText(TextFormat("Tick %d / %d", app.sim.tick, tickLimit), panelX, 460, 18, DARKGRAY);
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
        } else {
            if (IsKeyPressed(KEY_SPACE)) app.previewStep();
            if (IsKeyPressed(KEY_R)) app.previewReset();
        }
        if (clicked) app.clickBoard(m, IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));

        BeginDrawing();
        ClearBackground(RAYWHITE);
        drawBoard(app);
        drawPanel(app, m, clicked);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
