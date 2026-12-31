# Experiments

Numbers are total states expanded, from `./benchmark experiments` and `./benchmark verify`.

| Idea | Baseline | Variant | Verdict |
|---|---|---|---|
| A*: prefer larger g on ties, instead of FIFO (60 puzzles) | 1315 | 392 | Kept, default |
| BFS: symmetry reduction (30 puzzles) | 366802 | 232370 | Optional. In the main suite it did not change A* + h1 medians |
| A*: h2 instead of h1 (140 puzzles) | 885 | 885 | Rejected: no gain and not admissible |
| IDA* + h0: transposition table (30 puzzles) | 816 | 621 | Helps a weak heuristic |
| IDA* + h1: transposition table (30 puzzles) | 169 | 169 | Not worth the memory |

h1 does most of the work: the other ideas add little once it is in use.

In the main and frontier runs IDA* + h1 had the lowest median time on the larger
groups. These are medians on small puzzles and say nothing about worst cases.
