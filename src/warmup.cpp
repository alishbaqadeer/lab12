// Raylib warm-up: 5x5 practice grid, tile selection, tick counter with Step/Run/Pause.
#include "raylib.h"

#include <cmath>

int main() {
    InitWindow(960, 640, "Core Relay Warm-up");
    SetTargetFPS(60);

    const int tile = 90, ox = 40, oy = 100, n = 5;
    int selRow = -1, selCol = -1, counter = 0;
    bool running = false;
    float accum = 0.0f;
    const Rectangle runBtn{600, 100, 120, 40}, pauseBtn{600, 150, 120, 40}, stepBtn{600, 200, 120, 40};

    while (!WindowShouldClose()) {
        const Vector2 m = GetMousePosition();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (m.x >= ox && m.y >= oy && m.x < ox + n * tile && m.y < oy + n * tile) {
                selCol = (int)std::floor((m.x - ox) / tile);
                selRow = (int)std::floor((m.y - oy) / tile);
            } else if (CheckCollisionPointRec(m, runBtn)) {
                running = true;
            } else if (CheckCollisionPointRec(m, pauseBtn)) {
                running = false;
            } else if (CheckCollisionPointRec(m, stepBtn) && !running) {
                ++counter;
            }
            // Clicks elsewhere leave the selection unchanged.
        }
        if (running) {
            accum += GetFrameTime();
            while (accum >= 0.5f) { ++counter; accum -= 0.5f; }
        }

        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawText(TextFormat("Tick %d", counter), 40, 40, 32, DARKGRAY);
        for (int r = 0; r < n; ++r)
            for (int c = 0; c < n; ++c) {
                Rectangle rect{(float)(ox + c * tile), (float)(oy + r * tile), (float)tile - 2, (float)tile - 2};
                DrawRectangleRec(rect, (r == selRow && c == selCol) ? GOLD : LIGHTGRAY);
            }
        if (selRow >= 0)
            DrawText(TextFormat("Selected row %d, col %d", selRow, selCol), 600, 280, 20, DARKGRAY);
        auto button = [&](Rectangle r, const char* label) {
            DrawRectangleRec(r, CheckCollisionPointRec(m, r) ? SKYBLUE : BLUE);
            DrawText(label, (int)r.x + 20, (int)r.y + 10, 20, WHITE);
        };
        button(runBtn, "Run");
        button(pauseBtn, "Pause");
        button(stepBtn, "Step");
        DrawText(running ? "RUNNING" : "PAUSED", 600, 240, 20, running ? DARKGREEN : MAROON);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
