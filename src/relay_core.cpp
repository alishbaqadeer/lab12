#include "relay_core.hpp"

#include <algorithm>
#include <queue>
#include <cstdlib>
#include <sstream>

namespace relay {

namespace {
// Neighbour order required by the manual: up, right, down, left.
const int dRow[4] = {-1, 0, 1, 0};
const int dCol[4] = {0, 1, 0, -1};

bool sameRowCol(Cell a, Cell b) { return a.row == b.row && a.col == b.col; }
} // namespace

// ------------------------------------------------------------- helpers ----
const char* robotName(int robot) {
    switch (robot) {
        case Engineer: return "Engineer";
        case Scout: return "Scout";
        default: return "Runner";
    }
}

Cell startOf(const Level& level, int robot) {
    switch (robot) {
        case Engineer: return level.engineer;
        case Scout: return level.scout;
        default: return level.runner;
    }
}

std::vector<Plans::Command>& commandsOf(Plans& plans, int robot) {
    return robot == Engineer ? plans.engineer : robot == Scout ? plans.scout : plans.runner;
}

const std::vector<Plans::Command>& commandsOf(const Plans& plans, int robot) {
    return robot == Engineer ? plans.engineer : robot == Scout ? plans.scout : plans.runner;
}

std::string cellName(Cell c) {
    return std::string(1, static_cast<char>('A' + c.col)) + std::to_string(c.row + 1);
}

std::string commandText(const Plans::Command& c) { return c ? cellName(*c) : "Wait"; }

int rowCount(const Level& level) { return static_cast<int>(level.terrain.size()); }
int colCount(const Level& level) {
    return level.terrain.empty() ? 0 : static_cast<int>(level.terrain[0].size());
}
bool inBounds(const Level& level, Cell c) {
    return c.row >= 0 && c.row < rowCount(level) && c.col >= 0 && c.col < colCount(level);
}
bool isWall(const Level& level, Cell c) {
    return !inBounds(level, c) || level.terrain[c.row][c.col] == '#';
}

// ---------------------------------------------------------------- BFS -----
std::vector<std::vector<int>> distanceGrid(const Level& level, Cell start,
                                           std::optional<Cell> blocked) {
    std::vector<std::vector<int>> dist(rowCount(level),
                                       std::vector<int>(colCount(level), -1));
    if (isWall(level, start) || (blocked && sameRowCol(*blocked, start))) return dist;
    std::queue<Cell> frontier;
    dist[start.row][start.col] = 0; // mark visited when enqueuing
    frontier.push(start);
    while (!frontier.empty()) {
        Cell cur = frontier.front();
        frontier.pop();
        for (int d = 0; d < 4; ++d) {
            Cell next{cur.row + dRow[d], cur.col + dCol[d]};
            if (isWall(level, next) || (blocked && sameRowCol(*blocked, next))) continue;
            if (dist[next.row][next.col] != -1) continue;
            dist[next.row][next.col] = dist[cur.row][cur.col] + 1;
            frontier.push(next);
        }
    }
    return dist;
}

std::vector<Cell> reachableCells(const Level& level, Cell start, std::optional<Cell> blocked) {
    auto dist = distanceGrid(level, start, blocked);
    std::vector<Cell> cells;
    for (int r = 0; r < rowCount(level); ++r)
        for (int c = 0; c < colCount(level); ++c)
            if (dist[r][c] >= 0) cells.push_back({r, c});
    return cells;
}

std::optional<std::vector<Cell>> findPath(const Level& level, Cell start, Cell goal,
                                          std::optional<Cell> blocked) {
    if (isWall(level, start) || isWall(level, goal)) return std::nullopt;
    if (blocked && (sameRowCol(*blocked, start) || sameRowCol(*blocked, goal))) return std::nullopt;
    if (start == goal) return std::vector<Cell>{};

    const int R = rowCount(level), C = colCount(level);
    std::vector<std::vector<bool>> visited(R, std::vector<bool>(C, false));
    std::vector<std::vector<Cell>> parent(R, std::vector<Cell>(C, Cell{-1, -1}));
    std::queue<Cell> frontier;
    visited[start.row][start.col] = true;
    frontier.push(start);

    bool found = false;
    while (!frontier.empty() && !found) {
        Cell cur = frontier.front();
        frontier.pop();
        for (int d = 0; d < 4; ++d) {
            Cell next{cur.row + dRow[d], cur.col + dCol[d]};
            if (isWall(level, next) || (blocked && sameRowCol(*blocked, next))) continue;
            if (visited[next.row][next.col]) continue;
            visited[next.row][next.col] = true;
            parent[next.row][next.col] = cur;
            if (next == goal) { found = true; break; }
            frontier.push(next);
        }
    }
    if (!found) return std::nullopt;

    std::vector<Cell> path;
    for (Cell at = goal; !(at == start); at = parent[at.row][at.col]) path.push_back(at);
    std::reverse(path.begin(), path.end()); // start tile is omitted
    return path;
}

// ----------------------------------------------------------- planning -----
Cell plannedEnd(const Level& level, const Plans& plans, int robot) {
    Cell end = startOf(level, robot);
    for (const auto& cmd : commandsOf(plans, robot))
        if (cmd) end = *cmd;
    return end;
}

PlanResult appendRoute(const Level& level, Plans& plans, int robot, Cell destination) {
    if (!inBounds(level, destination)) return {false, 0, "Rejected: target is outside the board"};
    if (isWall(level, destination)) return {false, 0, cellName(destination) + " is a wall - plan unchanged"};
    Cell from = plannedEnd(level, plans, robot);
    auto path = findPath(level, from, destination);
    if (!path) return {false, 0, cellName(destination) + " is unreachable - plan unchanged"};
    for (Cell step : *path) commandsOf(plans, robot).push_back(step);
    return {true, static_cast<int>(path->size()),
            path->empty() ? "Already at " + cellName(destination) + " (0 moves added)"
                          : std::string(robotName(robot)) + ": +" + std::to_string(path->size()) +
                                " move(s) to " + cellName(destination)};
}

void appendWait(Plans& plans, int robot) { commandsOf(plans, robot).push_back(std::nullopt); }
void clearPlan(Plans& plans, int robot) { commandsOf(plans, robot).clear(); }

// --------------------------------------------------------- simulation -----
void Simulation::load(const Level& initial) {
    level = initial;
    reset();
}

void Simulation::reset() {
    for (int r = 0; r < robotCount; ++r) {
        pos[r] = startOf(level, r);
        queue[r].clear();
        blocked[r] = BlockInfo{};
    }
    cart = level.cartParking;
    cartFrozen = false;
    hasCore = false;
    tick = 0;
    outcome = ReplayResult::Running;
    tickLines.clear();
    history.clear();
}

void Simulation::start(const Plans& plans) {
    reset();
    for (int r = 0; r < robotCount; ++r)
        for (const auto& cmd : commandsOf(plans, r)) queue[r].push_back(cmd);
}

std::string Simulation::nextCommandText(int robot) const {
    if (queue[robot].empty()) return "-";
    return commandText(queue[robot].front());
}

void Simulation::note(const std::string& text, bool keepInHistory) {
    tickLines.push_back(text);
    if (keepInHistory) history.push_back("Tick " + std::to_string(tick) + " | " + text);
}

std::string Simulation::blockReason(int robot, Cell dest) const {
    if (std::abs(dest.row - pos[robot].row) + std::abs(dest.col - pos[robot].col) != 1)
        return "not adjacent";
    if (!inBounds(level, dest)) return "out of bounds";
    if (isWall(level, dest)) return "wall";
    if (dest == level.gate && !gateOpen()) return "closed gate";
    for (int other = 0; other < robotCount; ++other)
        if (other != robot && pos[other] == dest)
            return std::string("occupied by ") + robotName(other);
    if (cart == dest) return "occupied by cart";
    return "";
}

void Simulation::actRobot(int robot) {
    const std::string name = robotName(robot);
    auto& q = queue[robot];
    if (q.empty()) {
        note(name + " idle at " + cellName(pos[robot]), false);
        return;
    }
    Plans::Command cmd = q.front();
    if (!cmd) {
        q.pop_front();
        note(name + " waits at " + cellName(pos[robot]));
        return;
    }
    const Cell dest = *cmd;
    const std::string reason = blockReason(robot, dest);
    if (!reason.empty()) {
        blocked[robot] = {true, dest, reason};
        note(name + " at " + cellName(pos[robot]) + " | " + cellName(dest) + " blocked by " +
             reason + " | Move retained");
        return;
    }

    const bool wasOpen = gateOpen();
    pos[robot] = dest; // legal: move and apply tile effects immediately
    q.pop_front();
    std::string text = name + " moves to " + cellName(dest);

    if (robot == Engineer) {
        if (!wasOpen && gateOpen()) text += " | opens gate";
        if (wasOpen && !gateOpen()) text += " | gate closes";
    } else if (robot == Scout) {
        if (dest == level.switchTile && !cartFrozen) {
            cartFrozen = true;
            text += " | switch freezes cart at " + cellName(cart);
        }
    } else {
        if (dest == level.core && !hasCore) {
            hasCore = true;
            text += " | collects core";
        }
        if (dest == level.exit && hasCore) {
            outcome = ReplayResult::Delivered;
            text += " | delivers core - mission won";
        }
    }
    note(text);
}

// ------------------------------------------------- Task 3: one tick -----
void Simulation::actCart() {
    if (cartFrozen) {
        note("Cart stays at " + cellName(cart) + " (frozen)", false);
        return;
    }
    const Cell target = (cart == level.cartParking) ? level.exit : level.cartParking;
    for (int r = 0; r < robotCount; ++r) {
        if (pos[r] == target) {
            note("Cart stays at " + cellName(cart) + " | " + cellName(target) + " occupied by " +
                 robotName(r));
            return;
        }
    }
    cart = target;
    note("Cart moves to " + cellName(cart));
}

ReplayResult Simulation::stepTick() {
    if (outcome != ReplayResult::Running) return outcome;
    ++tick;
    tickLines.clear();
    for (auto& b : blocked) b = BlockInfo{};

    actRobot(Engineer);
    actRobot(Scout);
    actRobot(Runner);
    if (outcome == ReplayResult::Delivered) return outcome; // stop immediately
    actCart();

    if (tick >= tickLimit) {
        outcome = ReplayResult::Failed;
        note("Deadline reached - mission failed");
    }
    return outcome;
}

std::string Simulation::summary() const {
    std::ostringstream out;
    out << "Engineer " << cellName(pos[Engineer]) << ", Scout " << cellName(pos[Scout])
        << ", Runner " << cellName(pos[Runner]) << ", Cart " << cellName(cart)
        << (cartFrozen ? " (frozen)" : " (moving)") << " | Gate " << (gateOpen() ? "OPEN" : "CLOSED")
        << " | Core " << (hasCore ? "carried" : "not collected") << " | Result "
        << (outcome == ReplayResult::Running ? "Running"
            : outcome == ReplayResult::Delivered ? "DELIVERED" : "FAILED");
    return out.str();
}

// --------------------------------------------------------------- maze -----
std::vector<std::string> carveMaze(std::mt19937& rng, MazeStats& stats) {
    constexpr int N = 7;
    std::vector<std::string> grid(N, std::string(N, '#'));
    bool visited[N][N] = {};
    stats = MazeStats{};

    std::vector<Cell> stack;
    grid[1][1] = '.';
    visited[1][1] = true;
    stats.roomsVisited = 1;
    stack.push_back({1, 1});

    while (!stack.empty()) {
        Cell top = stack.back();
        std::vector<int> options;
        for (int d = 0; d < 4; ++d) {
            int r = top.row + 2 * dRow[d], c = top.col + 2 * dCol[d];
            if (r >= 1 && r <= N - 2 && c >= 1 && c <= N - 2 && !visited[r][c]) options.push_back(d);
        }
        if (options.empty()) {
            stack.pop_back();
            continue;
        }
        std::uniform_int_distribution<int> pick(0, static_cast<int>(options.size()) - 1);
        int d = options[pick(rng)];
        grid[top.row + dRow[d]][top.col + dCol[d]] = '.'; // intervening wall
        Cell room{top.row + 2 * dRow[d], top.col + 2 * dCol[d]};
        grid[room.row][room.col] = '.';
        visited[room.row][room.col] = true;
        ++stats.roomsVisited;
        ++stats.passages;
        stack.push_back(room);
    }

    Level probe{};
    probe.terrain = grid;
    stats.reachableFloor = static_cast<int>(reachableCells(probe, {1, 1}).size());
    return grid;
}

// ------------------------------------------------ Task 6: generator -----
GeneratedLevel generateLevel(unsigned seed, bool forceReject, int maxAttempts) {
    GeneratedLevel out;
    out.seed = seed;
    std::mt19937 rng(seed); // one generator reused across attempts

    Simulation trial; // separate instance: the player's board is never touched
    ReplayHooks hooks;
    hooks.start = [&](const Level& lvl, const Plans& plans) {
        trial.load(lvl);
        trial.start(plans);
    };
    hooks.step = [&]() { return trial.stepTick(); };

    int attempts = 0;
    while (attempts < maxAttempts) {
        MazeStats stats;
        std::vector<std::string> grid = carveMaze(rng, stats);
        if (!stats.ok()) { ++attempts; continue; }

        Level lvl{};
        lvl.terrain = grid;

        std::vector<Cell> rooms;
        for (int r = 1; r < 7; r += 2)
            for (int c = 1; c < 7; c += 2) rooms.push_back({r, c});
        std::uniform_int_distribution<int> pickRoom(0, static_cast<int>(rooms.size()) - 1);
        const Cell start = rooms[pickRoom(rng)];

        // Farthest floor tile; scanning row-major with a strict '>' keeps the
        // smallest row, then smallest column on ties.
        auto dist = distanceGrid(lvl, start);
        Cell farthest = start;
        int best = -1;
        for (int r = 0; r < 7; ++r)
            for (int c = 0; c < 7; ++c)
                if (dist[r][c] > best) { best = dist[r][c]; farthest = {r, c}; }

        auto toFar = findPath(lvl, start, farthest);
        std::vector<Cell> route{start};
        if (toFar) route.insert(route.end(), toFar->begin(), toFar->end());
        if (route.size() < 2) { ++attempts; continue; }

        const Cell parking = route.back();
        const Cell exitTile = route[route.size() - 2];
        route.pop_back(); // remove the parking tile
        const int L = static_cast<int>(route.size()) - 1; // moves from start to exit
        if (L < 4) { ++attempts; continue; }

        lvl.runner = start;
        lvl.exit = exitTile;
        lvl.cartParking = parking;
        lvl.gate = route[L / 2];
        lvl.core = route[L / 2 + 1];

        // With the gate blocked the core must be unreachable.
        std::vector<Cell> reach = reachableCells(lvl, start, lvl.gate);
        if (std::find(reach.begin(), reach.end(), lvl.core) != reach.end()) { ++attempts; continue; }

        const int before = attempts;
        for (const SupportPlacement& p : supportPlacements(reach, route)) {
            if (attempts >= maxAttempts) break;
            auto engineerPath = findPath(lvl, p.engineer, p.plate, lvl.gate);
            auto scoutPath = findPath(lvl, p.scout, p.switchTile, lvl.gate);
            if (!engineerPath || !scoutPath) continue; // placement missing a route

            lvl.engineer = p.engineer;
            lvl.plate = p.plate;
            lvl.scout = p.scout;
            lvl.switchTile = p.switchTile;

            Plans direct;
            for (Cell c : *engineerPath) direct.engineer.push_back(c);
            for (Cell c : *scoutPath) direct.scout.push_back(c);
            for (size_t i = 1; i < route.size(); ++i) direct.runner.push_back(route[i]);

            ++attempts;
            auto win = validateReplay(lvl, direct, hooks);
            if (forceReject) win.reset(); // test hook for the exhaustion branch
            if (win) {
                out.ok = true;
                out.level = lvl;
                out.plans = win->plans;
                out.deliveryTick = win->deliveryTick;
                out.attempts = attempts;
                out.stats = stats;
                out.message = "Seed " + std::to_string(seed) + " accepted on attempt " +
                              std::to_string(attempts) + ", delivery on tick " +
                              std::to_string(win->deliveryTick);
                return out;
            }
        }
        if (attempts == before) ++attempts; // maze offered no usable placement
    }

    out.attempts = attempts;
    out.message = "Could not build a winnable map in " + std::to_string(maxAttempts) +
                  " attempts - the fixed map is still available";
    return out;
}

std::string levelToText(const Level& level) {
    std::ostringstream out;
    for (int r = 0; r < rowCount(level); ++r) {
        for (int c = 0; c < colCount(level); ++c) {
            Cell cell{r, c};
            char ch = level.terrain[r][c] == '#' ? '#' : '.';
            if (cell == level.gate) ch = 'G';
            else if (cell == level.plate) ch = 'P';
            else if (cell == level.switchTile) ch = 'W';
            else if (cell == level.core) ch = 'C';
            else if (cell == level.exit) ch = 'X';
            else if (cell == level.cartParking) ch = 'K';
            if (cell == level.engineer) ch = 'e';
            else if (cell == level.scout) ch = 's';
            else if (cell == level.runner) ch = 'r';
            out << ch;
        }
        out << '\n';
    }
    return out.str();
}

} // namespace relay
