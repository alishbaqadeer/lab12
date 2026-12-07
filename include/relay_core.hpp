#pragma once
// Core Relay game logic. Nothing here depends on raylib.
// Task 1: board helpers, BFS routing, route planning.
// Task 2: FIFO command queues and command execution.
// Task 3: one simulation tick (stepTick) with cart, deadline and trace output.
// Task 5: seeded 7 x 7 maze carved with an iterative randomized DFS.
// Task 6: objective placement and winning-replay verification.

#include "relay_support.hpp"

#include <deque>
#include <optional>
#include <random>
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

// ---------------------------------------------------------------- Task 2 --
struct BlockInfo {
    bool blocked = false;
    Cell dest{0, 0};
    std::string reason;
};

class Simulation {
public:
    Simulation() = default;
    explicit Simulation(const Level& initial) { load(initial); }

    void load(const Level& initial);     // new level, tick 0
    void reset();                        // initial state, tick 0, history cleared
    void start(const Plans& plans);      // reset, then copy plans into FIFO queues
    ReplayResult stepTick();             // one tick: Engineer, Scout, Runner, cart
    void actRobot(int robot);            // run the front of one robot's queue
    std::string summary() const;         // positions, gate, core, result

    bool gateOpen() const { return pos[Engineer] == level.plate; }
    std::string nextCommandText(int robot) const;

    Level level{};
    Cell pos[robotCount]{};
    Cell cart{0, 0};
    bool cartFrozen = false;
    bool hasCore = false;
    int tick = 0;
    ReplayResult outcome = ReplayResult::Running;
    std::deque<Plans::Command> queue[robotCount];
    BlockInfo blocked[robotCount];
    std::vector<std::string> tickLines;
    std::vector<std::string> history;

private:
    std::string blockReason(int robot, Cell dest) const;
    void actCart();
    void note(const std::string& text, bool keepInHistory = true);
};

// ---------------------------------------------------------------- Task 5 --
struct MazeStats {
    int roomsVisited = 0;
    int passages = 0;
    int reachableFloor = 0;
    bool ok() const { return roomsVisited == 9 && passages == 8 && reachableFloor == 17; }
};
// 7 x 7 maze carved with an iterative randomized DFS using the caller's RNG.
std::vector<std::string> carveMaze(std::mt19937& rng, MazeStats& stats);

// ---------------------------------------------------------------- Task 6 --
struct GeneratedLevel {
    bool ok = false;
    Level level{};
    Plans plans;              // the winning replay found by validateReplay()
    int attempts = 0;         // accepted attempt number (or total tried on failure)
    int deliveryTick = 0;
    unsigned seed = 0;
    MazeStats stats;
    std::string message;
};
// forceReject makes every replay count as rejected (tests the exhaustion branch).
GeneratedLevel generateLevel(unsigned seed, bool forceReject = false, int maxAttempts = 100);

std::string levelToText(const Level& level); // ASCII picture for console output

} // namespace relay
