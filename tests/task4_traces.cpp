// Task 4: trace the successful plan, the broken plan, the repair and the
// additional checks. Prints expected vs observed for every check.
#include "relay_core.hpp"

#include <iostream>

using namespace relay;

static int failures = 0;

struct Run {
    ReplayResult outcome = ReplayResult::Running;
    int endTick = 0;
    int firstBlockedTick = 0;
    std::string firstBlockedLine;
    std::string runnerFront;
    std::vector<std::string> history;
};

static Run execute(const Level& level, const Plans& plans, bool print) {
    Simulation sim(level);
    sim.start(plans);
    Run run;
    while (sim.outcome == ReplayResult::Running) {
        const std::string fronts = "E=" + sim.nextCommandText(Engineer) + " S=" + sim.nextCommandText(Scout) +
                                   " R=" + sim.nextCommandText(Runner);
        sim.stepTick();
        if (print) {
            std::cout << "Tick " << sim.tick << "  (attempting " << fronts << ")\n";
            for (const auto& line : sim.tickLines) std::cout << "    " << line << "\n";
            std::cout << "    -> " << sim.summary() << "\n";
        }
        if (!run.firstBlockedTick && sim.blocked[Runner].blocked) {
            run.firstBlockedTick = sim.tick;
            run.firstBlockedLine = sim.tickLines[2];
            run.runnerFront = sim.nextCommandText(Runner); // still at the front after the block
        }
    }
    run.outcome = sim.outcome;
    run.endTick = sim.tick;
    run.history = sim.history;
    return run;
}

static Plans engineerWaits(int waits) {
    Plans p = trainingPlan();
    p.engineer = {Cell{1, 1}};
    for (int i = 0; i < waits; ++i) p.engineer.push_back(std::nullopt);
    p.engineer.push_back(Cell{1, 0});
    return p;
}

static void row(const std::string& change, const std::string& expected, const std::string& observed, bool ok) {
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << change << "\n         expected: " << expected
              << "\n         observed: " << observed << "\n";
    if (!ok) ++failures;
}

static std::string describe(const Run& r) {
    std::string s = r.outcome == ReplayResult::Delivered ? "delivered on tick " + std::to_string(r.endTick)
                                                         : "failed at tick " + std::to_string(r.endTick);
    if (r.firstBlockedTick) s += ", Runner first blocked on tick " + std::to_string(r.firstBlockedTick);
    return s;
}

int main() {
    const Level level = trainingLevel();

    std::cout << "==================== SUCCESSFUL PLAN ====================\n";
    std::cout << "Engineer: B2 > Wait > Wait > A2 | Scout: B4 | Runner: B3 > C3 > D3 > E3\n\n";
    Run good = execute(level, trainingPlan(), true);
    row("Original successful plan", "delivered on tick 4", describe(good),
        good.outcome == ReplayResult::Delivered && good.endTick == 4);

    std::cout << "\n==================== BROKEN PLAN (both Engineer waits removed) ====================\n";
    std::cout << "Engineer: B2 > A2 | Scout: B4 | Runner: B3 > C3 > D3 > E3\n\n";
    Run bad = execute(level, engineerWaits(0), true);
    std::cout << "\nFirst blocked tick: " << bad.firstBlockedTick << "  -> " << bad.firstBlockedLine << "\n";
    std::cout << "Command still at the front of the Runner's queue: " << bad.runnerFront << "\n";
    row("Broken plan", "Runner blocked on tick 2, C3 stays at the front, mission fails",
        describe(bad) + ", front " + bad.runnerFront,
        bad.outcome == ReplayResult::Failed && bad.firstBlockedTick == 2 && bad.runnerFront == "C3");

    std::cout << "\n==================== FEWEST ENGINEER WAITS ====================\n";
    int minWaits = -1;
    for (int w = 0; w <= 3; ++w) {
        Run r = execute(level, engineerWaits(w), false);
        std::cout << "Engineer waits = " << w << " -> " << describe(r) << "\n";
        if (minWaits < 0 && r.outcome == ReplayResult::Delivered) minWaits = w;
    }
    row("Minimum waits", "1", std::to_string(minWaits), minWaits == 1);
    std::cout << "\nRepaired plan (Engineer: B2 > Wait > A2):\n\n";
    execute(level, engineerWaits(1), true);
    std::cout <<
        "\nWhy a shorter plan fails: the Runner reaches B3 on tick 1 and tries to enter the gate at C3 on tick 2.\n"
        "The gate is open only while the Engineer stands on the plate (B2). With no wait the Engineer leaves on\n"
        "tick 2, and the Engineer acts before the Runner, so the gate is already closed when the Runner moves.\n"
        "The Runner is blocked, C3 stays at the front of its queue, and it retries forever because the Engineer's\n"
        "queue is empty and nobody ever reopens the gate. One wait keeps the Engineer on the plate through tick 2\n"
        "so the Runner gets inside the gate; a robot already inside a closed gate may leave, so tick 3 is fine.\n";

    std::cout << "\n==================== ADDITIONAL CHECKS (start from the original plan) ====================\n";
    {
        Plans p = trainingPlan();
        p.scout.clear();
        Run r = execute(level, p, false);
        row("Clear the Scout plan", "cart blocks E3 on tick 4; Runner retries and wins on tick 5", describe(r),
            r.outcome == ReplayResult::Delivered && r.endTick == 5 && r.firstBlockedTick == 4);
    }
    {
        Plans p = trainingPlan();
        p.scout.insert(p.scout.begin(), std::nullopt);
        Run r = execute(level, p, false);
        row("Delay the Scout by one tick", "switch freezes the cart on E3; Runner cannot deliver before the deadline",
            describe(r), r.outcome == ReplayResult::Failed);
    }
    {
        Plans p = trainingPlan();
        const size_t before = p.runner.size();
        PlanResult res = appendRoute(level, p, Runner, {1, 2});
        row("Append waypoint C2", "wall destination rejected; existing commands intact",
            std::string(res.ok ? "accepted" : "rejected") + " (" + res.message + "), Runner commands " +
                std::to_string(p.runner.size()),
            !res.ok && p.runner.size() == before);
    }
    {
        Simulation sim(level);
        sim.start(trainingPlan());
        while (sim.stepTick() == ReplayResult::Running) {}
        const auto first = sim.history;
        const ReplayResult firstOutcome = sim.outcome;
        sim.reset();
        sim.start(trainingPlan());
        while (sim.stepTick() == ReplayResult::Running) {}
        row("Reset and repeat", "both runs produce the same sequence of events and outcome",
            std::string(first == sim.history && firstOutcome == sim.outcome ? "identical" : "different") + " (" +
                std::to_string(first.size()) + " events each)",
            first == sim.history && firstOutcome == sim.outcome);
    }

    std::cout << (failures ? "\nTASK 4 CHECKS FAILED\n" : "\nTASK 4 CHECKS PASSED\n");
    return failures ? 1 : 0;
}
