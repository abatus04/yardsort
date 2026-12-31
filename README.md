# YardSort

Container yard retrieval puzzle and search optimizer in C++17.

A yard holds stacks of containers and a truck wants some of them in a fixed order.
Each crane move either relocates a top container or loads it onto the truck.
The goal is to finish in the fewest moves, found with BFS, A* and IDA*.

## Window version (raylib)

In the MSYS2 UCRT64 terminal, once:

    pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-raylib

Then in PowerShell, from this folder:

    $env:Path = "C:\msys64\ucrt64\bin;" + $env:Path
    g++ -std=c++17 -O2 -Isrc apps/gui.cpp -o yardsort-gui -lraylib -lopengl32 -lgdi32 -lwinmm
    ./yardsort-gui

Click a stack, then another stack to relocate, or the truck to retrieve.

## Terminal version, tests, benchmarks

    g++ -std=c++17 -O2 -static -Isrc apps/game.cpp -o game
    g++ -std=c++17 -O2 -static -Isrc tests/tests.cpp -o tests
    g++ -std=c++17 -O2 -static -Isrc apps/benchmark.cpp -o benchmark
    ./game
    ./tests
    ./benchmark            # all; or main, frontier, verify, experiments

## Browser version

Open `web/yardsort.html`. It has the campaign, daily puzzle, level editor and solver race.
The page runs a JavaScript version of the engine, checked against C++:

    g++ -std=c++17 -O2 -Isrc apps/make_fixtures.cpp -o make_fixtures
    ./make_fixtures
    node scripts/verify_parity.js

## Results

- Medium puzzles: BFS solved 3 of 10 within budget, A* + h1 solved all 10. Large: 0 of 6 against 6 of 6.
- Largest gap among puzzles both solved: 416,838 states (BFS) against 7 (A* + h1).
- h1 showed no admissibility or consistency violations over 25,000 states.

Timings depend on the machine. See `benchmarks/`, `DESIGN.md`, `ALGORITHMS.md`
and `ALGORITHM_EXPERIMENTS.md`.
