# YardSort Design Document

## 1. Problem framing

A yard has `S` stacks of capacity `H`. Containers have unique labels. A truck
wants some of them in a fixed order. Two actions exist, each costing 1:

- **relocate**: move the top of stack A to stack B (A != B, B not full)
- **retrieve**: move a top container to the truck, only if it is the next wanted

The puzzle is solved when `target_index` equals the number of targets. This is a
unit-cost shortest path problem on an implicit graph.

## 2. State representation

    using Stack = std::string;           // one byte per container, back() is top
    struct State { std::vector<Stack> stacks; int target_index; };

Names are stored once in the level and containers are bytes 1 to 255, so the
search never compares strings and copying a stack is cheap. Solvers take states
by value and never change one already stored.

`Yard` is the mutable wrapper used by the games. It adds a move history for undo
and is not used by the solvers.

## 3. Move representation

    struct Move { int src; int dst; };   // dst == -1 means retrieve

## 4. Legality

- relocate a to b: a != b, stack a not empty, stack b below capacity
- retrieve a: stack a not empty, targets remain, its top is the next target

`legal_moves` enumerates them and `is_legal` checks one. A test verifies they
agree on every reachable state of several puzzles. `apply_move` expects a legal
move. `is_deadlocked` reports a state with no moves that is not a goal.

## 5. Goal condition

    target_index >= targets.size()

## 6. Cost model

Uniform cost makes BFS exact, and means A* only needs a lower bound on the number
of moves left.

## 7. Keys and hashing

`key_of` builds a string: `target_index`, then each stack after a zero byte.
Container bytes are never zero, so distinct states get distinct keys. With
symmetry reduction the stacks are sorted first. This only decides whether a state
counts as already visited; the state that is queued keeps its real layout, so
the replayed solution is legal on the real puzzle.

## 8. Solver interface

    Result solve_bfs(state, rules, budget = {}, symmetry = false);
    Result solve_astar(state, rules, heuristic, budget = {}, symmetry = false, fifo_ties = false);
    Result solve_ida(state, rules, heuristic, budget = {}, transposition = false);

`Result` reports solvability, the move list, states expanded and generated,
duplicates, peak frontier (peak depth for IDA*), table size, runtime, and whether
a budget stopped the run. `fifo_ties` exists only for the tie-break experiment.

## 9. Layering

    core.hpp  <-  solvers.hpp  <-  session.hpp  <-  gui.cpp
    core.hpp  <-  level.hpp    <-  apps and tests

Dependencies point one way. Only `gui.cpp` includes raylib, so everything else
builds and tests with the standard library and no display.

## 10. Budgets, fairness and runs

Each solver accepts a time limit and a state limit. Exceeding one sets
`timed_out` and `budget_reason`; it is never reported as unsolvable. Solvers
compared in a benchmark group get identical budgets. A full run with no
optimality violations adds a line to `benchmarks/runs.csv`. Result files are
overwritten by each run. Quick runs go to `benchmarks/quick/`.

## 11. Why header-only

The project is small, every program compiles with one `g++` command, and the
compiler can inline the search loop. The cost is that each program recompiles
the whole engine.

## 12. The browser version

`web/yardsort.html` holds a JavaScript version of the rules, heuristics and
solvers. It is not compiled from the C++ and the two can drift.
`apps/make_fixtures.cpp` records 240 states with their C++ legal moves,
successors, h0, h1 and optimal distance; `scripts/verify_parity.js` takes the
engine code out of the page and checks it against them. Generators differ, so a
seed gives different puzzles in the two.
