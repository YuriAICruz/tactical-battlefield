# 34 Benchmark and stress tests

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 30 (large maps, thousands of objects,
hundreds of units). Depends on [24](24-grid-objects.md) for the object scenarios; phase 1 can start earlier. Size M.

## Shape

A separate program, `GridBench` (`GridTests/Bench/`), **not** part of the unit suite or CTest's default run: timings
depend on the machine. It prints one line per scenario (median and worst time of N runs) and returns non-zero when a
scenario exceeds its budget. Budgets are set from the first Release run on the reference machine, with margin.

## Scenarios

| Scenario | Size | Measures |
|---|---|---|
| `PathLargeOpen` | 1024×1024, empty | A* corner to corner |
| `PathMaze` | 512×512 maze, fixed seed | BFS and A* |
| `AreaManyUnits` | 256×256, 500 units | `GetWeightedNeighbours` budget 12 for every unit |
| `LineOfFireAllPairs` | 64×64, 20% blockers | every pair |
| `PlaceRemoveObjects` | 512×512, 10 000 objects | place, rotate, remove |
| `AgentsPlan` | 256×256, 200 agents | reservation planning ([27](27-grid-multi-agent.md)) |
| `SaveLoad` | 1024×1024 with objects | `Serialize` + `Deserialize` ([33](33-grid-serialization.md)) |
| `ParallelReads` | 512×512, 8 threads | searches with contexts ([23](23-grid-thread-safety.md)) |

## Phases

### Phase 1 — harness and current features
* `GridBench` target, timer, budget check, `--filter` and `--repeat` flags; scenarios that need only today's API
  (`PathLargeOpen`, `PathMaze`, `AreaManyUnits`, `LineOfFireAllPairs`).
* Correctness checks inside each scenario (a path is valid, counts match) so a fast wrong answer fails.

### Phase 2 — memory and stress
* Report bytes per tile and peak memory; a stress run of 1 000 000 random operations (place, move, remove, search)
  that checks grid invariants after each batch (every unit's record points at its tile, no tile holds two things).

### Phase 3 — new features
* Add each scenario when its task lands.

### Phase 4 — scripts
* `Generate.bat bench Release` / `./Generate.sh Release bench`; results written to `build/bench.txt`.

## Docs to update
`docs/testing.md` (how to run, budgets), roadmap status, README (bench command).
