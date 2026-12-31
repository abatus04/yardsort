# YardSort

**Container Yard Retrieval Puzzle and Search Optimizer, in C++17**

## Problem

A yard holds several stacks of containers. A truck needs a specific ordered
sequence of containers. In one move the crane either **relocates** the top
container of a stack onto another non-full stack, or **retrieves** a top
container to the truck, but only if it is exactly the next one wanted.

> Retrieve every target container, in the required order, using the minimum
> possible number of crane moves.

The rules live in one place (`src/core.hpp`, `legal_moves` and `is_legal`) and
are shared by every solver and both C++ games.

## Why it is a search problem

A state `(stacks, target_index)` is a graph vertex. Every legal crane move is a
directed edge of cost 1 to the next state.

    yard configuration    -> graph vertex
    crane operation       -> unit-cost edge
    minimum crane moves   -> shortest path from start to any goal vertex

`ALGORITHMS.md` states this precisely, and every solver works on this graph.

## Exact baseline: BFS

Breadth-first search over the implicit graph, with a `std::deque` frontier and a
hash set of visited states. All edges cost 1, so BFS is optimal by construction.
It is the reference for the other solvers: the tests and the benchmark count any
disagreement on the minimum move count as a failure. BFS does not scale, and the
benchmarks show where it stops.

## Heuristic search: A*

A priority queue ordered by `f = g + h`, with lazy deletion and re-queueing when
a cheaper path to a state appears, so answers stay optimal for any admissible
`h`. Ties on `f` go to the larger `g`, chosen deliberately (see below).

## The heuristic h1

`h0`, the number of targets left, is admissible but says little. **h1** adds the
containers that are forced to move: anything sitting above a remaining target
that cannot itself be retrieved before that target.

    h1(state) = h0(state) + |unique forced blockers|

## Proving and checking it

`ALGORITHMS.md` gives the admissibility and consistency proofs. They are also
checked exhaustively over 25,000 reachable states and 103,812 edges:

- admissible against exact BFS distances: **0 violations**
- consistent on every edge: **0 violations**
- never below h0: **0 violations**

## Search-space optimizations

| Optimization | Verdict | Evidence (states expanded) |
|---|---|---|
| A* tie-break on larger g | **Kept**, default | 7,196 with FIFO, 532 with larger g (92.6% fewer) |
| Stack-permutation symmetry | **Optional** | BFS: 9.7% fewer. No gain to A* + h1 medians |
| h2, capacity pressure | **Discarded** | Not admissible: 439 violating states. No gain over h1 either |
| IDA* transposition table | **Experiment only** | With h0: 94.8% fewer. With h1: no difference |

Details in `ALGORITHM_EXPERIMENTS.md`.

## Memory trade-off: IDA*

IDA* keeps A*'s optimality with memory proportional to depth, but revisits
states across branches and thresholds. On the Large group its median was 0.11 ms
against 0.30 ms for A* + h1, and its p95 was 0.13 ms against 0.40 ms. These are
small puzzles on one machine, not a worst-case guarantee.

## Benchmarks

All solvers run in the same binary with the same time and state budgets within a
group. A run that exceeds one records which (`time_budget` or `state_budget`).

**Main suite** (605 runs; Tiny, Small, Medium, Large):

- BFS solved 3 of 10 Medium and 0 of 6 Large puzzles. A* + h1 solved all of both.
- No solver disagreed with another on the minimum move count.

**Difficulty frontier** (5 stacks x 4, 4 to 20 containers, 10 seeds each):
BFS solved 4 of 10 at 10 containers and none at 12. A* + h0, A* + h1 and IDA* + h1
solved everything. At 20 containers the median was 554.5 states for A* + h0 and
15 for A* + h1.

**Case study** (the largest gap among puzzles that BFS and A* + h1 both solved,
so a maximum and not a typical case): 12 containers, 7 moves. BFS expanded
416,838 states in 4.9 s; A* + h1 expanded 7 in 0.09 ms.

Charts are the `.svg` files in `benchmarks/`; `benchmarks/summary.json` holds the
main-suite numbers.

## Play YardSort

**Window (raylib).** 15 levels, hint, solve replay, undo, reset, star ratings.

    pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-raylib     # MSYS2, once

    g++ -std=c++17 -O2 -Isrc apps/gui.cpp -o yardsort-gui -lraylib -lopengl32 -lgdi32 -lwinmm
    ./yardsort-gui

**Terminal.** `g++ -std=c++17 -O2 -static -Isrc apps/game.cpp -o game`

**Browser.** Open `web/yardsort.html`. It runs a JavaScript version of the engine
(not compiled C++), checked against the C++ answers, and adds:

- **Daily Challenge**: a date-seeded puzzle, solvable by construction
- **Level Editor**: build a yard, get the optimal move count, export and import JSON
- **Technical View**: h1 breakdown, blocker highlighting, solver comparison
- **Algorithm Lab**: plots the states each solver actually expands

## Tests

50 tests in `tests/tests.cpp`, with no external framework: rules, state keys,
hand-checked cases, BFS, A*, IDA*, heuristics, symmetry, transposition, the
generator, level files, deadlock detection, undo and reset under random play,
the game logic and all campaign levels.

    g++ -std=c++17 -O2 -static -Isrc tests/tests.cpp -o tests && ./tests

## Reproduce everything

    g++ -std=c++17 -O2 -static -Isrc apps/benchmark.cpp -o benchmark
    ./benchmark                  # verify, experiments, main suite, frontier
    ./benchmark main --quick     # small run into benchmarks/quick/

    g++ -std=c++17 -O2 -Isrc apps/make_fixtures.cpp -o make_fixtures && ./make_fixtures
    node scripts/verify_parity.js

    g++ -std=c++17 -O2 -Isrc apps/build_campaign.cpp -o build_campaign && ./build_campaign

CMake also works: `cmake -S . -B build && cmake --build build`.

## Project layout

    src/core.hpp      State, rules, moves, keys, Yard with undo
    src/solvers.hpp   Heuristics, BFS, A*, IDA* and transposition variant
    src/level.hpp     Level JSON reader and writer, generator
    src/session.hpp   Game logic, independent of the window
    apps/             gui, game, benchmark, make_fixtures, build_campaign
    tests/            tests.cpp, parity_fixtures.json
    levels/           15 campaign levels
    benchmarks/       CSVs, summaries, charts, run log
    web/              yardsort.html

## Further reading

- `DESIGN.md`: architecture and decisions
- `ALGORITHMS.md`: pseudocode, proofs, complexity
- `ALGORITHM_EXPERIMENTS.md`: what was tried, kept and rejected
