// Task 6: objective placement and winning-replay verification.
// Usage: task6_check [seed]   (default seed 42)
#include "relay_core.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace relay;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << what << "\n";
    if (!ok) ++failures;
}

static bool sameLayout(const GeneratedLevel& a, const GeneratedLevel& b) {
    return a.ok == b.ok && a.attempts == b.attempts && a.level.terrain == b.level.terrain &&
           a.level.engineer == b.level.engineer && a.level.scout == b.level.scout &&
           a.level.runner == b.level.runner && a.level.plate == b.level.plate &&
           a.level.gate == b.level.gate && a.level.switchTile == b.level.switchTile &&
           a.level.core == b.level.core && a.level.exit == b.level.exit &&
           a.level.cartParking == b.level.cartParking;
}

static std::string plan(const std::vector<Plans::Command>& cmds) {
    std::string s;
    for (const auto& c : cmds) s += commandText(c) + " ";
    return s.empty() ? "(empty)" : s;
}

int main(int argc, char** argv) {
    const unsigned seed = argc > 1 ? static_cast<unsigned>(std::strtoul(argv[1], nullptr, 10)) : 42u;

    GeneratedLevel g = generateLevel(seed);
    std::cout << "Seed: " << seed << "\nAccepted attempt number: " << g.attempts << "\n" << g.message << "\n\n";
    check(g.ok, "a winning board was generated");
    if (!g.ok) return 1;

    std::cout << "Legend: e/s/r robots, P plate, G gate, W switch, C core, X exit, K cart parking\n"
              << levelToText(g.level) << "\n";
    std::cout << "Winning replay (delivery on tick " << g.deliveryTick << ")\n  Engineer: " << plan(g.plans.engineer)
              << "\n  Scout:    " << plan(g.plans.scout) << "\n  Runner:   " << plan(g.plans.runner) << "\n\n";

    const Level& L = g.level;
    check(g.stats.ok(), "maze counts: 9 rooms, 8 passages, 17 reachable floor tiles");

    // Runner route and objective placement.
    auto route = findPath(L, L.runner, L.exit);
    check(route && route->size() >= 4, "Runner route has at least four moves");
    if (route) {
        const int len = static_cast<int>(route->size());
        std::vector<Cell> full{L.runner};
        full.insert(full.end(), route->begin(), route->end());
        check(full[len / 2] == L.gate && full[len / 2 + 1] == L.core,
              "gate at index floor(L/2) and core at the next index");
    }
    auto toParking = findPath(L, L.exit, L.cartParking);
    check(toParking && toParking->size() == 1, "exit sits right beside the cart parking dead end");

    // Gate blocked -> core unreachable.
    auto coreReach = findPath(L, L.runner, L.core, L.gate);
    check(!coreReach, "with the gate blocked the core is unreachable");

    // Four distinct support positions, none on the Runner route, both able to reach objectives.
    std::vector<Cell> pts{L.engineer, L.plate, L.scout, L.switchTile};
    bool distinct = true;
    for (size_t i = 0; i < pts.size(); ++i)
        for (size_t j = i + 1; j < pts.size(); ++j)
            if (pts[i] == pts[j]) distinct = false;
    check(distinct, "Engineer, plate, Scout and switch are four distinct positions");
    check(findPath(L, L.engineer, L.plate, L.gate) && findPath(L, L.scout, L.switchTile, L.gate),
          "both support robots reach their objectives with the gate closed");

    // The accepted plan really wins when replayed from the original state.
    Simulation sim(L);
    sim.start(g.plans);
    while (sim.stepTick() == ReplayResult::Running) {}
    check(sim.outcome == ReplayResult::Delivered && sim.tick == g.deliveryTick && sim.tick <= tickLimit,
          "replaying the plan delivers by tick 12 (tick " + std::to_string(sim.tick) + ")");
    const auto firstHistory = sim.history;
    sim.reset();
    sim.start(g.plans);
    while (sim.stepTick() == ReplayResult::Running) {}
    check(sim.history == firstHistory, "Reset and replay reproduce the same events");

    // Same seed twice -> identical layouts.
    GeneratedLevel again = generateLevel(seed);
    check(sameLayout(g, again), "generating twice with the same seed gives identical layouts");

    // Forced rejection exhausts the attempts.
    GeneratedLevel forced = generateLevel(seed, true);
    std::cout << "\nForced rejection: " << forced.message << " (attempts " << forced.attempts << ")\n";
    check(!forced.ok && forced.attempts == 100, "forced rejection stops after 100 attempts with a failure message");

    // Wide sweep.
    int wins = 0;
    for (unsigned s = 1; s <= 300; ++s) {
        GeneratedLevel x = generateLevel(s);
        if (!x.ok) continue;
        Simulation t(x.level);
        t.start(x.plans);
        while (t.stepTick() == ReplayResult::Running) {}
        if (t.outcome == ReplayResult::Delivered && t.tick <= tickLimit) ++wins;
        else wins -= 1000;
    }
    check(wins > 0, "seeds 1-300: every accepted board replays to a win (" + std::to_string(wins) + " boards)");

    std::cout << (failures ? "\nTASK 6 CHECKS FAILED\n" : "\nTASK 6 CHECKS PASSED\n");
    return failures ? 1 : 0;
}
