// Task 1 checkpoint: BFS routing and plan rejection rules.
#include "relay_core.hpp"

#include <iostream>

using namespace relay;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << what << "\n";
    if (!ok) ++failures;
}

int main() {
    const Level level = trainingLevel(); // the gate starts closed

    auto path = findPath(level, {2, 0}, {2, 4}); // A3 -> E3
    std::cout << "A3 -> E3: ";
    if (path) for (Cell c : *path) std::cout << cellName(c) << " ";
    std::cout << "\n";
    check(path && path->size() == 4 && (*path)[0] == Cell{2, 1} && (*path)[1] == Cell{2, 2} &&
              (*path)[2] == Cell{2, 3} && (*path)[3] == Cell{2, 4},
          "A3 to E3 gives B3, C3, D3, E3 (start tile omitted, gate ignored)");
    check(!findPath(level, {2, 0}, {0, 0}), "wall target rejected");
    check(!findPath(level, {2, 0}, {9, 9}), "out-of-bounds target rejected");
    check(findPath(level, {2, 0}, {2, 0}) && findPath(level, {2, 0}, {2, 0})->empty(),
          "start == goal gives zero moves");

    Plans plans;
    PlanResult wall = appendRoute(level, plans, Runner, {1, 2}); // C2 is a wall
    check(!wall.ok && plans.runner.empty(), "wall waypoint rejected, plan unchanged: " + wall.message);
    PlanResult oob = appendRoute(level, plans, Runner, {5, 5});
    check(!oob.ok && plans.runner.empty(), "out-of-bounds waypoint rejected: " + oob.message);
    PlanResult first = appendRoute(level, plans, Runner, {2, 2}); // A3 -> C3
    check(first.ok && plans.runner.size() == 2, "route A3 -> C3 appends 2 moves");
    PlanResult second = appendRoute(level, plans, Runner, {2, 4}); // continues from C3
    check(second.ok && plans.runner.size() == 4 && plannedEnd(level, plans, Runner) == Cell{2, 4},
          "next route starts from the last planned position (C3 -> E3)");
    PlanResult same = appendRoute(level, plans, Runner, {2, 4});
    check(same.ok && same.added == 0 && plans.runner.size() == 4, "selecting the current endpoint adds zero moves");
    appendWait(plans, Engineer);
    check(plans.engineer.size() == 1 && !plans.engineer[0], "Wait appends one idle tick");

    std::cout << (failures ? "\nTASK 1 CHECKS FAILED\n" : "\nTASK 1 CHECKS PASSED\n");
    return failures ? 1 : 0;
}
