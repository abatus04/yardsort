# Algorithm Experiments

Each idea: problem, hypothesis, change, check, result, decision. Rejected ideas
are kept. Numbers are total states expanded, from `benchmarks/experiments.md`.
Every comparison also requires equal optimal move counts; there were no
violations.

## 1. h1 against h0

**Problem.** BFS cost grows with the whole reachable space.
**Hypothesis.** Counting forced relocations prunes far more than counting targets.
**Change.** `h1` in `src/solvers.hpp`.
**Check.** Proof in `ALGORITHMS.md`; 25,000 states with no violations.
**Result.** Frontier medians: 41.5 against 8 at 10 containers (5.2x), 554.5
against 15 at 20 containers (37x). On the Large group, median time was 3.41 ms
with h0 and 0.30 ms with h1.
**Decision: keep.** h1 is the production heuristic.

h1 costs more per state than h0. Here it still had the lower median time in every
main-suite group, though the difference on Tiny is a few microseconds and could
change on another machine.

## 2. h2, capacity pressure

**Problem.** Does h1 miss the difficulty of a crowded yard?
**Hypothesis.** Blockers beyond the free slots cost extra moves.
**Change.** `h2 = h1 + max(0, blockers - free_slots)`.
**Check.** Exhaustive verification found **439 states where h2 overestimates**.
**Result.** h1 and h2 expanded the same totals: 706 and 706 at moderate capacity
(80 puzzles), 281 and 281 at tight capacity (60 puzzles).
**Decision: discard.** It can give wrong optima and showed no gain. The finding
is pinned by the test `h2_is_not_admissible`. Equal results on these puzzles did
not reveal the problem; only the exhaustive check did.

## 3. A* tie-breaking

**Problem.** Many states share the same `f`, and FIFO order is an accident.
**Hypothesis.** Deeper states are closer to a goal.
**Change.** Order by `(f, -g, insertion order)`.
**Check.** Ties affect order only; move counts matched.
**Result.** 60 puzzles: 7,196 with FIFO, 532 with larger g (92.6% fewer).
**Decision: keep,** as the default.

## 4. Symmetry reduction

**Problem.** Permuted stacks are searched more than once.
**Hypothesis.** Sorting stacks in the key removes that.
**Change.** `key_of(state, true)`.
**Check.** Same optima and replayable solutions, on and off.
**Result.** BFS over 30 puzzles: 78,861 against 71,244 (9.7% fewer). With A* + h1
the median states were identical in every group, and median time was higher with
symmetry (Large: 0.30 ms against 0.36 ms).
**Decision: optional flag,** off by default.

## 5. IDA* transposition table

**Problem.** Path checking misses the same state reached on another branch.
**Hypothesis.** A per-iteration table of best g prunes these.
**Change.** `solve_ida(..., true)`.
**Check.** Same optima as BFS in the tests.
**Result.** With h1, 40 puzzles: 485 against 485. With h0, 20 puzzles:
2,120,501 against 109,213 (94.8% fewer).
**Decision: not in the production setup.** Useful with a weak heuristic, no
measured effect with h1.

## Pattern across experiments

Symmetry and the transposition table both help a weak search and do nothing
measurable once h1 is active. h2 is different: it never helped and is incorrect.

## What "best" means here

| Measure | Winner |
|---|---|
| States expanded, against BFS and h0 | A* + h1 |
| Median time on the larger groups | IDA* + h1 |
| p95 time on the Large group | IDA* + h1 (6 puzzles only) |
| Not worth shipping | h2; symmetry or transposition on top of h1 |
