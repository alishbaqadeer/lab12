// Task 5: seeded maze generation with iterative DFS.
// Usage: task5_check [seed]   (default seed 42)
#include "relay_core.hpp"

#include <cstdlib>
#include <iostream>

using namespace relay;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << what << "\n";
    if (!ok) ++failures;
}

static bool borderIntact(const std::vector<std::string>& g) {
    for (int i = 0; i < 7; ++i)
        if (g[0][i] != '#' || g[6][i] != '#' || g[i][0] != '#' || g[i][6] != '#') return false;
    return true;
}

int main(int argc, char** argv) {
    const unsigned seed = argc > 1 ? static_cast<unsigned>(std::strtoul(argv[1], nullptr, 10)) : 42u;

    std::mt19937 rng(seed); // one generator, reused across attempts
    MazeStats stats;
    std::vector<std::string> maze = carveMaze(rng, stats);

    std::cout << "Seed " << seed << "\n";
    for (const auto& row : maze) std::cout << "  " << row << "\n";
    std::cout << "Rooms visited: " << stats.roomsVisited << "\nPassages carved: " << stats.passages
              << "\nFloor tiles reachable by BFS: " << stats.reachableFloor << "\n\n";

    check(stats.roomsVisited == 9, "9 rooms visited");
    check(stats.passages == 8, "8 passages carved");
    check(stats.reachableFloor == 17, "17 floor tiles reachable by BFS");
    check(borderIntact(maze), "outer border intact");

    int floors = 0;
    for (const auto& row : maze)
        for (char ch : row) floors += (ch == '.');
    check(floors == 17, "grid holds exactly 17 floor tiles (9 rooms + 8 passages)");

    // Same seed -> same maze (same build).
    std::mt19937 again(seed);
    MazeStats stats2;
    check(carveMaze(again, stats2) == maze, "same seed gives the identical maze");

    // The RNG is reused: a second maze from the same generator differs in general.
    MazeStats stats3;
    std::vector<std::string> second = carveMaze(rng, stats3);
    check(stats3.ok(), "a second maze from the same RNG also passes the counts");

    // Many seeds all satisfy the invariants.
    bool allGood = true;
    int distinct = 0;
    std::vector<std::string> previous;
    for (unsigned s = 1; s <= 500; ++s) {
        std::mt19937 r(s);
        MazeStats st;
        auto g = carveMaze(r, st);
        if (!st.ok() || !borderIntact(g)) allGood = false;
        if (g != previous) ++distinct;
        previous = g;
    }
    check(allGood, "seeds 1-500: every maze has 9 rooms, 8 passages, 17 reachable floor tiles");
    check(distinct > 1, "different seeds produce different mazes");

    std::cout << (failures ? "\nTASK 5 CHECKS FAILED\n" : "\nTASK 5 CHECKS PASSED\n");
    return failures ? 1 : 0;
}
