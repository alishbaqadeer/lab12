# Task 10 - Playtest both levels

Group members: Alishba Memon (574640), Erina Bilal (540754)
Playtester: maidah
Date of playtest: 7/12//26



## 1\. Fixed level - broken Engineer plan

Plan given to the playtester (both Engineer waits removed):

|Robot|Commands|
|-|-|
|Engineer|B2 -> A2|
|Scout|B4|
|Runner|B3 -> C3 -> D3 -> E3|

### Console trace (broken plan)

|Tick|Engineer|Scout and cart|Runner|
|-|-|-|-|
|1|Moves to plate B2, gate opens|Switch at B4 freezes cart at E4|Moves to B3|
|2|Leaves to A2, gate closes|Cart stays frozen at E4|**C3 blocked by closed gate**, Move retained|
|3-11|Idle at A2|Cart frozen at E4|Still at B3, C3 blocked each tick|
|12|Idle at A2|Cart frozen at E4|Blocked again, deadline reached - mission failed|

Result: **FAILED at tick 12.**

* **Failed move:** the Runner's B3 -> C3 on **tick 2**.
* **Cause:** the Engineer acts before the Runner within a tick, so the Engineer has already left the plate and the gate is closed when the Runner tries to enter.
* **Front of the Runner's queue after the failure:** `C3` (queue is C3, D3, E3).
* Event line: `Tick 2 | Runner at B3 | C3 blocked by closed gate | Move retained`

### Repair

Insert one Engineer wait: **B2 -> Wait -> A2**.

|Tick|Engineer|Scout and cart|Runner|
|-|-|-|-|
|1|Moves to B2, gate opens|Switch freezes cart at E4|Moves to B3|
|2|Waits on plate|Cart stays at E4|Enters gate at C3|
|3|Leaves to A2, gate closes|Cart stays at E4|Leaves closed gate to D3, collects core|
|4|Idle at A2|Cart stays at E4|Delivers at E3 - **WIN**|

Console sweep of Engineer waits: 0 waits -> failed at tick 12; 1, 2 and 3 waits -> delivered on tick 4. **Minimum = 1 wait.**

**Why a shorter plan fails:** the Runner enters C3 on tick 2 and the Engineer is processed first. With zero waits the Engineer is already off the plate by then, so the gate is closed. One wait keeps the Engineer on the plate through tick 2. A second wait is unnecessary because a robot already inside a closed gate may leave, so the Engineer can go back on tick 3.

### Additional checks (each started from the original successful plan)

|Change|Expected|Observed (console)|
|-|-|-|
|Clear the Scout plan|Cart blocks E3 on tick 4; Runner retries and wins on tick 5|Delivered on tick 5, Runner first blocked on tick 4 - PASS|
|Delay the Scout by one tick|Switch freezes cart on E3; no delivery by deadline|Failed at tick 12, Runner first blocked on tick 4 - PASS|
|Append waypoint C2|Wall rejected, existing commands intact|Rejected ("C2 is a wall - plan unchanged"), Runner still has 4 commands - PASS|
|Reset and repeat|Identical events and outcome|Identical, 9 events each - PASS|

## 2\. Generated level

* **Seed:** 42
* **Accepted attempt number:** 5 (delivery on tick 11)

Generated board (console, e/s/r = robots, P plate, G gate, W switch, C core, X exit, K cart parking):

```
#######
#ePsWr#
#####.#
#CG...#
#.#####
#...XK#
#######
```

Winning replay found by the generator:

* Engineer: C2 (goes to the plate and stays)
* Scout: E2 (goes to the switch)
* Runner: F3 F4 E4 D4 C4 B4 B5 B6 C6 D6 E6

Console checks for seed 42, all PASS: 9 rooms / 8 passages / 17 reachable floor tiles; gate at index floor(L/2) and core right after it; core unreachable with the gate blocked; four distinct support positions; replay delivers by tick 12 (tick 11); Reset and replay reproduce identical events; generating twice with the same seed gives identical layouts; forced rejection stops after 100 attempts with a failure message; seeds 1-300 all produced boards that replay to a win.

Generated-level playtest (classmate): \_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_

## 3\. Demonstration checklist (raylib window)

|Demonstration|Done|Notes|
|-|-|-|
|Pause 5 s, board responsive, tick fixed; Step once = exactly one tick|\[ ]|Pausing held the action for 5 seconds while buttons and hover highlights still worked|
|Console vs raylib trace of the same fixed plan match tick by tick|\[ ]|Running the fixed plan (Engineer holding the plate, Scout stopping the cart, Runner crossing the gate and delivering) matched the text log step by step through the win on turn 4.|
|Generated board: edge clicks match highlighted cells|\[ ]|On map seed 42, clicking map squares near edges or corners picked the exact tiles shown on screen and blocked wall clicks cleanly.|
|Same seed + same plan reproduces the same outcome in the window|\[ ]|loading seed 42 with the winning plan and resetting/replaying gave the exact same moves and win on turn 11 every time.|

## 4\. Playtest observation

*(One honest observation about what helped or confused the classmate.)*

Setting paths with the mouse: Clicking squares on the map to build a robot's route and remembering to press Wait so the Engineer stayed on the pressure plate took a little getting used to on the longer generated path.

