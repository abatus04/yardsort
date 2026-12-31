# Design

## Layout

| Path | Contents |
|---|---|
| `src/core.hpp` | State, rules, moves, keys, `Yard` (undo and reset) |
| `src/solvers.hpp` | Heuristics, BFS, A*, IDA* |
| `src/level.hpp` | Level file reader and generator |
| `apps/` | Window, terminal game, benchmark, fixture writer |
| `web/` | Browser version |

Dependencies point one way: core, then solvers and levels, then apps.
Only `apps/gui.cpp` needs raylib. Everything else uses the standard library.

## State

A stack is a `std::string` with one byte per container, top at the back.
Container names are kept in the level, so the search never compares text.
A state is the stacks plus `target_index`, the number of targets already loaded.

The hash key is `target_index` followed by the stacks separated by zero bytes.
Container bytes start at 1, so two different states cannot share a key.
With symmetry reduction the stacks are sorted first: stack position never
affects which moves exist or what they cost.

## Rules in one place

`legal_moves` and `is_legal` are the only C++ definitions of a move. Solvers,
both games and the tests use them. A test checks that the two agree.

## Budgets

Solvers take a time limit and a state limit. A run that hits one returns
`timed_out` with the reason, which is different from "unsolvable".
The clock is read every 256 steps.

## Generator

It starts from a finished yard and walks backwards, either moving a container or
putting a loaded target back. Each step has a legal inverse, so every puzzle is
solvable by construction. It uses `std::mt19937` with its own index selection,
so a seed gives the same puzzle on every compiler.

## Browser version

The page is JavaScript, not compiled C++. `apps/make_fixtures.cpp` writes states
with the C++ legal moves, successors, h0, h1 and optimal distance, and
`scripts/verify_parity.js` checks the page's engine against them.
The two generators differ, so the same seed gives different puzzles.

## Limits

- Exact search grows exponentially with yard size.
- The level reader handles only the level format.
- IDA* recurses once per move of depth.
