#pragma once
// Core Relay game logic. Nothing here depends on raylib.
// Task 1: board helpers, BFS routing, and route planning.

#include "relay_support.hpp"

#include <optional>
#include <string>
#include <vector>

namespace relay {

enum RobotId { Engineer = 0, Scout = 1, Runner = 2 };
inline constexpr int robotCount = 3;

inline bool operator!=(Cell a, Cell b) { return !(a == b); }

const char* robotName(int robot);
Cell startOf(const Level& level, int robot);
std::vector<Plans::Command>& commandsOf(Plans& plans, int robot);
const std::vector<Plans::Command>& commandsOf(const Plans& plans, int robot);

std::string cellName(Cell c);                   // {2,0} -> "A3"
std::string commandText(const Plans::Command&); // "B3" or "Wait"

// Terrain is stored in Level::terrain ('#' wall, '.' floor). Moving objects
// are NOT stored there, so plates, switches and exits stay visible later.
int rowCount(const Level& level);
int colCount(const Level& level);
bool inBounds(const Level& level, Cell c);
bool isWall(const Level& level, Cell c);        // true for walls and out-of-bounds

// BFS over terrain only, neighbours in order up, right, down, left.
// Cells are marked visited when enqueued; parents are recorded.
// Returns the route from start to goal WITHOUT the start tile.
// Empty vector: start == goal. std::nullopt: wall, out of bounds, unreachable.
// `blocked` optionally treats one extra cell as a wall (used later to close the gate).
std::optional<std::vector<Cell>> findPath(const Level& level, Cell start, Cell goal,
                                          std::optional<Cell> blocked = std::nullopt);
std::vector<std::vector<int>> distanceGrid(const Level& level, Cell start,
                                           std::optional<Cell> blocked = std::nullopt);
std::vector<Cell> reachableCells(const Level& level, Cell start,
                                 std::optional<Cell> blocked = std::nullopt);

// Planning: append a BFS route from the robot's last planned position.
struct PlanResult {
    bool ok = false;
    int added = 0;
    std::string message;
};
Cell plannedEnd(const Level& level, const Plans& plans, int robot);
PlanResult appendRoute(const Level& level, Plans& plans, int robot, Cell destination);
void appendWait(Plans& plans, int robot);
void clearPlan(Plans& plans, int robot);

} // namespace relay
