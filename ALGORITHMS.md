# Algorithms

## The problem as a graph

Each state is a vertex and each legal move is an edge of cost 1. The fewest
crane moves is the shortest path from the start to any state with every target loaded.
With `s` stacks, a state has at most `s*(s-1)` relocations plus one retrieval.

## BFS

Explores states in order of distance, so the first goal found is optimal. It is
the reference the other solvers are checked against. Time and memory grow with
the number of states within the solution depth.

## A*

Expands the state with the smallest `f = g + h`, where `g` is moves made and `h`
a lower bound on moves left. Ties go to the larger `g`, then to the older entry.
A state reached again by a shorter path is re-queued and the old entry is
skipped, so the answer stays optimal for any admissible `h`.

## Heuristics

**h0** is the number of targets not yet loaded. Each needs its own move.

**h1** is h0 plus the number of distinct *forced blockers*: containers above a
remaining target `T` that are not targets, or are wanted after `T`.

*Admissible:* a forced blocker cannot be loaded before `T`, and `T` cannot be
loaded while it is on top, so it must be relocated at least once. Those
relocations and the retrievals are different moves, so their sum never exceeds
the true distance.

*Consistent* (`h1(s) <= 1 + h1(s')`): a retrieval removes one target and frees no
blocker, so h1 drops by 1. A relocation moves one container, which can stop being
a blocker but cannot change the status of any other, so h1 drops by at most 1.

**h2** adds `max(0, blockers - free slots)`. It is **not admissible**: moving
containers frees slots, so the extra moves are not forced. The check found 439
violating states out of 25,000. It is kept only for the experiment and is not
used by the games.

## IDA*

Depth-first search limited to `f <= threshold`. The threshold then rises to the
smallest `f` that was cut off. Memory is proportional to depth, at the price of
repeating work. States on the current path are not revisited.

The transposition variant also remembers the best `g` seen for each state within
one threshold and skips visits that are no better. It trades memory for fewer visits.

## Complexity

All of these are exponential in the worst case. A good heuristic lowers how many
states are visited, not the worst-case bound.
