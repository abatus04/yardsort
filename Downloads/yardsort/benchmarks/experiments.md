# Total states expanded

| Experiment | Puzzles | Baseline | Variant |
|---|---|---|---|
| Tie-break: FIFO vs larger g | 60 (5x4, 12 containers) | 7196 | 532 |
| BFS: plain vs symmetry | 30 (4x3, 8 containers) | 78861 | 71244 |
| A*: h1 vs h2, moderate capacity | 80 (5x4, 12 containers) | 706 | 706 |
| A*: h1 vs h2, tight capacity | 60 (4x2, 6 containers) | 281 | 281 |
| IDA*+h1: plain vs transposition | 40 (6x4, 16 containers) | 485 | 485 |
| IDA*+h0: plain vs transposition | 20 (5x4, 14 containers) | 2120501 | 109213 |
