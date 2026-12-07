// Core Relay - Task 7: draw the current game state.
// Draws the loaded map, robots, gate, cart and core, and lets you load the fixed
// map or generate a map from a seed. Playback and planning come in Tasks 8-9.
// Preview: Space steps the reference plan one tick so you can see the gate open,
// the cart freeze and the Runner carry the core; R resets.
#include "raylib.h"
#include "relay_core.hpp"

#include <algorithm>
#include <string>

using namespace relay;

namespace {

const Color robotColor[robotCount] = {{40, 110, 220, 255}, {40, 160, 90, 255}, {235, 130, 30, 255}};
const char robotLetter[robotCount] = {'E', 'S', 'R'};

constexpr int boardX = 50, boardY = 110, boardMax = 600;
constexpr int panelX = 710;

struct App {
    Level level = trainingLevel();
    Plans previewPlan = trainingPlan();   // reference plan used only for the preview
    Simulation sim{trainingLevel()};
    std::string mapLabel = "Fixed training map";
    std::string seedText = "42";
    bool seedFocus = false;
    std::string message = "Load the fixed map or generate one from a seed.";

    int tileSize() const {
        return std::max(20, std::min(96, boardMax / std::max(rowCount(level), colCount(level))));
    }
    Rectangle tileRect(Cell c) const {
        const int t = tileSize();
        return {(float)(boardX + c.col * t), (float)(boardY + c.row * t), (float)t, (float)t};
    }
    void loadLevel(const Level& lvl, const Plans& preview, const std::string& label) {
        level = lvl;
        previewPlan = preview;
        sim.load(level);
        sim.start(previewPlan);
        mapLabel = label;
    }
    void loadFixed() {
        loadLevel(trainingLevel(), trainingPlan(), "Fixed training map");
        message = "Fixed map loaded.";
    }
    void loadGenerated() {
        const unsigned seed = seedText.empty() ? 0u : (unsigned)std::stoul(seedText);
        GeneratedLevel g = generateLevel(seed);
        if (!g.ok) { message = g.message; return; }
        loadLevel(g.level, g.plans, "Generated map, seed " + std::to_string(seed) + ", attempt " + std::to_string(g.attempts));
        message = g.message;
    }
    void previewStep() {
        if (sim.tick == 0 && sim.queue[Runner].empty() && sim.queue[Engineer].empty()) sim.start(previewPlan);
        sim.stepTick();
    }
    void previewReset() { sim.load(level); sim.start(previewPlan); }
};

bool button(Rectangle r, const char* label, Vector2 m, bool clicked) {
    const bool hover = CheckCollisionPointRec(m, r);
    DrawRectangleRec(r, hover ? Color{90, 140, 230, 255} : Color{50, 90, 200, 255});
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

    // Terrain is drawn from the level, so plates, switches and exits stay visible after a robot leaves.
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

            if (cell == L.gate) {   // open vs closed gate
                if (S.gateOpen()) { DrawRectangleLinesEx(inner, 4, DARKGREEN); tag = "GATE open"; }
                else { DrawRectangleRec({inner.x + 6, inner.y + 6, inner.width - 12, inner.height - 12}, {150, 90, 40, 255}); tag = "GATE shut"; }
            }
            if (tag) DrawText(tag, (int)inner.x + 4, (int)inner.y + 3, 12, BLACK);
            if (cell == L.core && !S.hasCore)
                DrawCircle((int)(rect.x + t / 2), (int)(rect.y + t * 0.72f), t * 0.14f, GOLD);
        }

    // Cart: grey while moving, blue and labelled when frozen.
    const Rectangle cr = app.tileRect(S.cart);
    DrawRectangle((int)cr.x + t / 4, (int)cr.y + t / 3, t / 2, t / 3, S.cartFrozen ? Color{90, 90, 200, 255} : Color{120, 120, 120, 255});
    DrawText(S.cartFrozen ? "CART frozen" : "CART moving", (int)cr.x + 4, (int)cr.y + t - 16, 12, BLACK);

    // Robots: labelled circles; gold ring when the Runner carries the core.
    for (int r = 0; r < robotCount; ++r) {
        const Rectangle rc = app.tileRect(S.pos[r]);
        const int cx = (int)(rc.x + rc.width / 2), cy = (int)(rc.y + rc.height / 2);
        DrawCircle(cx, cy, t * 0.28f, robotColor[r]);
        const char s[2] = {robotLetter[r], 0};
        DrawText(s, cx - 7, cy - 11, 22, WHITE);
        if (r == Runner && S.hasCore) DrawCircleLines(cx, cy, t * 0.28f + 4, GOLD);
    }
}

void drawPanel(App& app, Vector2 m, bool clicked) {
    const Simulation& S = app.sim;
    DrawText("Core Relay", panelX, 20, 34, DARKGRAY);
    DrawText(app.mapLabel.c_str(), panelX, 62, 18, GRAY);

    if (button({panelX, 100, 120, 38}, "Fixed Map", m, clicked)) app.loadFixed();
    DrawText("Seed:", panelX + 132, 110, 18, DARKGRAY);
    const Rectangle seedBox{panelX + 190, 100, 120, 38};
    DrawRectangleRec(seedBox, WHITE);
    DrawRectangleLinesEx(seedBox, 2, app.seedFocus ? BLUE : GRAY);
    DrawText(app.seedText.c_str(), (int)seedBox.x + 8, (int)seedBox.y + 9, 20, BLACK);
    if (clicked) app.seedFocus = CheckCollisionPointRec(m, seedBox);
    if (button({panelX + 320, 100, 130, 38}, "Generate", m, clicked)) app.loadGenerated();

    DrawText(TextFormat("Tick %d / %d", S.tick, tickLimit), panelX, 170, 22, BLACK);
    DrawText(TextFormat("Gate: %s", S.gateOpen() ? "open" : "closed"), panelX, 205, 18, DARKGRAY);
    DrawText(TextFormat("Cart: %s", S.cartFrozen ? "frozen" : "moving"), panelX, 232, 18, DARKGRAY);
    DrawText(TextFormat("Core: %s", S.hasCore ? "carried by Runner" : "on the map"), panelX, 259, 18, DARKGRAY);

    DrawText("Legend", panelX, 310, 18, DARKGRAY);
    DrawText("E Engineer   S Scout   R Runner (gold ring = has core)", panelX, 336, 16, DARKGRAY);
    DrawText("PLATE opens the gate while the Engineer stands on it", panelX, 360, 16, DARKGRAY);
    DrawText("SWITCH freezes the cart   EXIT delivers   PARK = cart home", panelX, 384, 16, DARKGRAY);

    DrawText("Preview:  Space = step reference plan,  R = reset", panelX, 440, 16, DARKBLUE);
    DrawText(app.message.c_str(), 50, 690, 18, DARKBLUE);
}

} // namespace

int main() {
    InitWindow(1200, 730, "Core Relay");
    SetTargetFPS(60);
    App app;
    app.sim.start(app.previewPlan);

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

        BeginDrawing();
        ClearBackground(RAYWHITE);
        drawBoard(app);
        drawPanel(app, m, clicked);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
