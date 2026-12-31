# Algorithms

## 1. The graph formulation

Vertices are states `(stacks, target_index)`. There is an edge of weight 1 from
`s` to `s'` when one legal move turns `s` into `s'`. Goals are all states with
every target retrieved. The answer is the length of a shortest path from the
start to any goal. The graph is never built; neighbours are generated on demand.

## 2. Notation

`S` stacks, `H` capacity, `T` targets, `b` branching factor, `d` optimal depth.
`b <= S(S-1) + 1`. `h*(s)` is the true number of moves left from `s`.

## 3. BFS

    queue <- [start]; visited <- {key(start)}
    while queue not empty:
        s <- queue.pop_front()
        for m in legal_moves(s):
            n <- apply(s, m)
            if key(n) in visited: continue
            visited.add(key(n)); parent[key(n)] <- (key(s), m)
            if goal(n): return path(n)
            queue.push_back(n)
    return unsolvable

**Optimality.** States leave the queue in order of distance, and the first goal
generated is at the smallest distance. **Cost.** `O(b^d)` time and memory, also
bounded by the number of reachable states.

## 4. A*

    open <- {(h(start), 0, start)}; best_g[start] <- 0
    while open not empty:
        take the entry with smallest f, then largest g, then oldest
        if its g > best_g[state]: continue          # stale
        if goal(state): return path(state)
        for each successor n:
            if n has best_g <= g + 1: continue
            best_g[n] <- g + 1; parent[n] <- ...
            push (g + 1 + h(n), g + 1, n)

**Optimality for admissible h.** Suppose A* returns a goal with cost `C > C*`.
Some state `n` on an optimal path is in the open set with its optimal `g`, since
cheaper paths are always re-queued. Then `f(n) = g(n) + h(n) <= C* < C`, so `n`
would have been taken first. Contradiction. Consistency is not needed.

The goal test happens when a state is taken, not when it is generated.

## 5. Heuristics

### h0

Targets left. One move retrieves at most one, so it never overestimates.

### h1

h0 plus the number of distinct **forced blockers**: containers above a remaining
target `t` that are not targets or come after `t` in the order.

**Admissible.** Take a forced blocker `c` above `t`. Before `t` can be retrieved
`c` must leave. It cannot be retrieved first, so it must be relocated at least
once. Retrievals and relocations are different moves, and each blocker is
counted once, so `h0 + blockers <= h*`.

**Consistent**, meaning `h1(s) <= 1 + h1(s')` for each move. A retrieval takes the
next target, which has nothing above it. It cannot have been a blocker, and no
other container changes status, so h1 drops by exactly 1. A relocation moves one
container. That may stop it being a blocker, but no other container gains or
loses anything above a target that was below it, so h1 drops by at most 1.

**Check.** 25,000 states, 103,812 edges: no violations of either property.

### h2

`h1 + max(0, blockers - free_slots)`. The idea is that blockers need somewhere to
go. It is wrong, because free slots are not fixed: retrievals and relocations
create new ones. 439 of 25,000 states violate admissibility. h2 is not used by
the games.

## 6. IDA*

    threshold <- h(start)
    repeat:
        t <- search(start, 0, threshold)
        if found: return
        if t = infinity: return unsolvable
        threshold <- t

    search(s, g, threshold):
        f <- g + h(s)
        if f > threshold: return f
        if goal(s): return found
        for each successor n not on the current path:
            recurse, keeping the smallest returned value

**Optimality.** Thresholds only take the smallest `f` that was cut off, so they
never skip past `C*`. **Memory** is `O(d)` for the path. **Time** repeats work
between iterations and across branches.

**Transposition variant.** A table of the best `g` per state, cleared for each
threshold, skips visits with `g` no better. It replaces the path check, and
costs memory in proportion to states touched in one iteration.

## 7. Symmetry reduction

Legality and cost never depend on which position a stack is in, so states that
differ by a permutation of stacks have the same distance to a goal. Sorting the
stacks in the visited key merges them without losing optimality.

## 8. Complexity

| Solver | Time (worst) | Memory |
|---|---|---|
| BFS | exponential in d | all visited states |
| A* | exponential in d | all generated states |
| IDA* | exponential in d, with repeats | O(d) |
| h1 per state | O(T x total containers) | O(1) |

A better heuristic reduces what is visited in practice. It does not change the
worst-case class.
