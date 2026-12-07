// Task 3 checks: stepTick() order, cart behaviour, deadline, trace printing, Reset.
#include "relay_core.hpp"

#include <iostream>

using namespace relay;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << what << "\n";
    if (!ok) ++failures;
}

// Runs a plan to the end, printing one block per tick.
static void printRun(Simulation& sim) {
    while (sim.outcome == ReplayResult::Running) {
        std::string fronts = "E=" + sim.nextCommandText(Engineer) + " S=" + sim.nextCommandText(Scout) +
                             " R=" + sim.nextCommandText(Runner);
        sim.stepTick();
        std::cout << "Tick " << sim.tick << "  (attempting " << fronts << ")\n";
        for (const auto& line : sim.tickLines) std::cout << "    " << line << "\n";
        std::cout << "    -> " << sim.summary() << "\n";
    }
}

int main() {
    const Level level = trainingLevel();
    Simulation sim(level);

    std::cout << "--- successful plan ---\n";
    sim.start(trainingPlan());
    check(sim.tick == 0, "a run starts at tick 0");
    printRun(sim);
    check(sim.outcome == ReplayResult::Delivered && sim.tick == 4, "Runner delivers on tick 4");
    check(sim.cartFrozen && sim.cart == Cell{3, 4}, "Scout froze the cart at E4");
    check(sim.stepTick() == ReplayResult::Delivered && sim.tick == 4, "stepping after victory changes nothing");

    std::cout << "\n--- Reset keeps plans, clears the run ---\n";
    Plans plans = trainingPlan();
    sim.reset();
    check(sim.tick == 0 && sim.history.empty() && sim.pos[Runner] == level.runner && !sim.hasCore &&
              !sim.cartFrozen && sim.outcome == ReplayResult::Running,
          "reset restores the initial level and tick 0 and clears history");
    check(plans.runner.size() == 4, "the editable plans are untouched by reset");
    sim.start(plans);
    printRun(sim);
    check(sim.outcome == ReplayResult::Delivered && sim.tick == 4, "rebuilding the queues and running again wins again");

    std::cout << "\n--- Cart moves when the Scout plan is cleared ---\n";
    Plans noScout = trainingPlan();
    noScout.scout.clear();
    sim.start(noScout);
    sim.stepTick();
    check(sim.cart == Cell{2, 4}, "tick 1: moving cart goes from E4 to E3");
    sim.stepTick();
    check(sim.cart == Cell{3, 4}, "tick 2: cart returns to E4");
    sim.stepTick();
    sim.stepTick(); // tick 4: Runner wants E3 while the cart is on it
    check(sim.blocked[Runner].blocked && sim.blocked[Runner].reason == "occupied by cart",
          "tick 4: cart blocks E3, Runner retries");
    sim.stepTick();
    check(sim.outcome == ReplayResult::Delivered && sim.tick == 5, "Runner wins on tick 5");

    std::cout << "\n--- Deadline: unfinished run fails after tick 12 ---\n";
    Plans idle;
    sim.start(idle);
    for (int i = 0; i < 11; ++i) sim.stepTick();
    check(sim.outcome == ReplayResult::Running && sim.tick == 11, "still running after tick 11");
    sim.stepTick();
    check(sim.outcome == ReplayResult::Failed && sim.tick == 12, "failure at the end of tick 12");
    sim.stepTick();
    check(sim.tick == 12, "no more ticks after the deadline");

    std::cout << (failures ? "\nTASK 3 CHECKS FAILED\n" : "\nTASK 3 CHECKS PASSED\n");
    return failures ? 1 : 0;
}
