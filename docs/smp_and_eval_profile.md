# Thread scaling and where an evaluation's nanoseconds go

Two measurements taken together because the second prices the first: whether more
threads buy depth, and what one evaluation costs against the cost of one node.

Engine build `a07abc6`, net `net_d5` (md5 `874a713d95eceb3dacd93e69637635ca`).
Machine: Kaggle CPU kernel, four logical processors, **two** unique
(package, core) pairs, cgroup `cpu.max` 400000/100000 so four CPUs of quota.
Kaggle kernel `theli6ero/chess-smp-scale`, source dataset
`theli6ero/chess-engine-src`.

## Thread count now sized to physical cores

`physical_cores()` in `main.c` counts unique (physical id, core id) pairs in
`/proc/cpuinfo` and falls back to `sysconf(_SC_NPROCESSORS_ONLN)` if the topology
is not readable. The UCI `Threads` option advertises that count as its default and
the engine starts on it. Verified: default 2 on the two-core Kaggle box, default 1
on a one-core box.

Logical processors are the wrong number to size by. A hyperthread pair shares one
core's execution units, which is why the earlier run found two threads neutral and
four harmful: four logical processors were two physical cores.

## Scaling, eight-position bench, best of three, 128 MB hash

| movetime | threads | nps | vs 1 thread | depthsum |
| --- | --- | --- | --- | --- |
| 100 ms | 1 | 805,238 | x1.00 | 51 |
| 100 ms | 2 | 1,466,549 | x1.82 | 51 (+0) |
| 100 ms | 3 | 1,599,726 | x1.99 | 49 (-2) |
| 100 ms | 4 | 1,626,297 | x2.02 | 48 (-3) |
| 300 ms | 1 | 794,273 | x1.00 | 63 |
| 300 ms | 2 | 1,424,069 | x1.79 | 66 (+3) |
| 300 ms | 3 | 1,536,140 | x1.93 | 61 (-2) |
| 300 ms | 4 | 1,696,243 | x2.14 | 60 (-3) |

Two threads get 1.82 times the nodes on two physical cores, 91 percent of linear,
so the threads own separate cores and contention costs 9 percent. Depth does not
follow: zero plies at 0.1 s, three plies summed over eight positions at 0.3 s.
Past two threads nodes keep rising while depth falls by two to three plies.

The scaling is lost in the tree, not in the machine. The helpers run the same
search from the same root with one difference, a start depth offset of one ply,
over a shared transposition table, so most helper nodes duplicate work the main
thread is already doing. Past two threads the duplicates also write shallow
entries into the shared table, and the time control then stops the main thread
mid-iteration. Fixing this needs diversification or a real split (per-thread root
move orders, wider depth staggering, separate aspiration windows, YBWC), not more
threads. None of that is built.

## Where one evaluation goes

Same process, same build, trained net, 300,000 iterations per component:

| component | ns | share |
| --- | --- | --- |
| dense layer, 512 in by 16 out | 452.1 | 93.1 percent |
| accumulator read and ReLU | 12.2 | 2.5 percent |
| output layer | 0.0 | 0.0 percent |
| remainder | 21.1 | 4.3 percent |
| **one evaluation** | **485.4** | |

Evaluations per node: **0.90**, counted by a counter in `evaluate_nnue`, not
assumed. Cost of one node: 1,302 ns middlegame, 1,232 ns opening.

So one evaluation is 437 ns of a 1,302 ns node, 33.5 percent, and the dense layer
is 407 ns, 31 percent.

## The correction this forces

The 748 ns figure in `docs/net_size_curve.md` is the cost of a **node**, one over
the 1.34 million nodes a second, not the cost of an evaluation. The 89 percent is
right, but it is the dense layer's share of an evaluation, not of a node.

Halving the dense layer removes 15.5 percent of node time, 1.18 times the nodes,
about plus 29 Elo at the measured 120 Elo per doubling. A free evaluation, zero
nanoseconds, gives 1.5 times the nodes, about plus 70 Elo. Halving a whole node
would be worth about plus 120; the evaluation is a third of a node.

## What is left in the other two thirds

865 ns of a 1,302 ns node is move generation, make and unmake, transposition
probing and move ordering. That is larger than the evaluation and has not been
profiled.

The dense layer is already AVX2 int16 (`_mm256_madd_epi16`), 8,192
multiply-accumulates in 452 ns, about six per cycle, close to the load-bandwidth
ceiling for a 16 KB weight matrix. A generic vectorisation pass has little left;
int8 weights with VNNI would roughly halve the layer.

## Tooling added

- `physical_cores()` and the sized `Threads` default.
- `profileeval <fen> [iters]`: times the dense layer, the output layer, the
  accumulator read and the whole evaluation in one process.
- `evalshare <fen> [ms]`: evaluations per node and nanoseconds per node from a
  real search.
