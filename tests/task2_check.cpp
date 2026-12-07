// Task 2 checks: editable plans are copied into FIFO queues and executed
// one command at a time according to the manual's table.
#include "relay_core.hpp"

#include <iostream>

using namespace relay;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << what << "\n";
    if (!ok) ++failures;
}

int main() {
    const Level level = trainingLevel();
    Simulation sim(level);

    // Plans are copied at the start of a run: later edits do not change the queues.
    Plans plans = trainingPlan();
    sim.start(plans);
    plans.runner.clear();
    check(sim.queue[Runner].size() == 4, "queues are a copy of the editable plans");
    check(sim.nextCommandText(Runner) == "B3" && sim.nextCommandText(Engineer) == "B2",
          "queue fronts are the first planned commands (FIFO order)");

    // Legal move: moves, removes the command.
    sim.actRobot(Runner);
    check(sim.pos[Runner] == Cell{2, 1} && sim.queue[Runner].size() == 3 &&
              sim.nextCommandText(Runner) == "C3",
          "legal Move: Runner goes to B3 and the Move is removed");

    // Blocked move (closed gate): stays, reason recorded, command kept for retry.
    sim.actRobot(Runner); // C3 is the gate and the Engineer has not reached the plate
    check(sim.pos[Runner] == Cell{2, 1} && sim.queue[Runner].size() == 3 &&
              sim.blocked[Runner].blocked && sim.blocked[Runner].reason == "closed gate",
          "blocked Move: Runner stays, 'closed gate' recorded, Move retained");
    std::cout << "      event: " << sim.history.back() << "\n";

    // Engineer opens the gate, then the retry succeeds.
    sim.actRobot(Engineer);
    check(sim.gateOpen() && sim.pos[Engineer] == Cell{1, 1}, "Engineer moves onto the plate, gate opens");
    sim.actRobot(Runner);
    check(sim.pos[Runner] == Cell{2, 2} && sim.nextCommandText(Runner) == "D3",
          "retry succeeds once the gate is open");

    // Wait: stays one tick and is removed.
    check(sim.nextCommandText(Engineer) == "Wait", "Engineer queue front is Wait");
    Cell before = sim.pos[Engineer];
    sim.actRobot(Engineer);
    check(sim.pos[Engineer] == before && sim.queue[Engineer].size() == 2 &&
              sim.nextCommandText(Engineer) == "Wait",
          "Wait: Engineer stays on the plate and that Wait is removed (second Wait is next)");

    // Empty queue: stays and remains empty.
    sim.actRobot(Scout); // its only command: Move B4
    check(sim.pos[Scout] == Cell{3, 1} && sim.queue[Scout].empty(), "Scout reaches B4 and its queue is now empty");
    Cell scoutPos = sim.pos[Scout];
    sim.actRobot(Scout);
    check(sim.pos[Scout] == scoutPos && sim.queue[Scout].empty(), "empty queue: robot stays and queue stays empty");

    // Occupied squares block entry.
    Simulation s2(level);
    Plans p2;
    p2.engineer = {Cell{2, 0}}; // Runner stands on A3
    s2.start(p2);
    s2.actRobot(Engineer);
    check(s2.pos[Engineer] == Cell{1, 0} && s2.blocked[Engineer].reason == "occupied by Runner",
          "occupied square blocks entry (Engineer cannot enter A3)");

    std::cout << (failures ? "\nTASK 2 CHECKS FAILED\n" : "\nTASK 2 CHECKS PASSED\n");
    return failures ? 1 : 0;
}
