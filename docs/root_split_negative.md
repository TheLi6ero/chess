# The root split: a bench gain that did not survive a clock match

Built, measured twice, and disabled. Recorded because the bench number is real
and the match result is what it is worth.

## What was built

Lazy SMP left the main thread doing the whole root search while helpers
duplicated it: two threads measured 1.82 times the nodes for zero extra depth.
A root split instead divides the root moves at each depth across the threads, so
one iteration finishes in about one over N of the time and the main thread spends
the saving on the next ply. Each thread takes the root moves whose index is
congruent to its id modulo the thread count, searches each against a shared alpha
that rises as better moves are found, and a barrier holds the threads on the same
iteration.

## The bench said it worked

Eight positions, best of three, 128 MB hash, Kaggle CPU with two physical cores:

| movetime | threads | nps | vs 1 thread | depthsum |
| --- | --- | --- | --- | --- |
| 100 ms | 1 | 841,314 | x1.00 | 51 |
| 100 ms | 2 | 1,298,111 | x1.54 | 55 (+4) |
| 100 ms | 4 | 1,467,179 | x1.74 | 55 (+4) |
| 300 ms | 1 | 825,779 | x1.00 | 63 |
| 300 ms | 2 | 1,258,575 | x1.52 | 67 (+4) |
| 300 ms | 4 | 1,449,899 | x1.76 | 68 (+5) |

Against Lazy SMP's +0 at 0.1 s and +3 at 0.3 s. Nodes fell from 1.82 times to
1.54 because the barrier waits for the slowest thread, and depth rose, which is
the trade the change was meant to make.

## The clock match said it did not

400 games planned, SPRT at H0 zero Elo against H1 fifteen, 0.1 s a move, both
sides two threads and the same net, so the only difference was the search
structure. The match stopped at 50 games:

| build | games | + | = | - | A score | modeled Elo for the split |
| --- | --- | --- | --- | --- | --- | --- |
| first split | 50 | 0 | 1 | 49 | 0.010 | -798 (1 sigma 247) |
| after fix 1 | 50 | 0 | 2 | 48 | 0.020 | -676 (1 sigma 176) |
| after fix 2 | 50 | 0 | 5 | 45 | 0.050 | -511 (1 sigma 113) |

Every one of those is a collapse, not a small loss. The split build is far weaker
than the build it was supposed to improve on.

## The two bugs found, and the one that was not

1. The iteration's best move was taken as the maximum of each thread's own best
   score. A thread whose root moves all failed low returns an upper bound, not a
   score, so the maximum of those bounds is not the best move and can be a move
   nobody searched to that depth. Fixed: the move used is the one that raised the
   shared alpha, recorded under a lock.
2. A time-cut iteration was adopted instead of abandoned. The single-threaded
   path discards an iteration the clock interrupted; the split path published it,
   and its alpha can have been raised by a move whose search was cut off. Fixed:
   the cut check now runs before the result is adopted.

Both fixes moved the score in the right direction, 0.010 to 0.020 to 0.050, and
neither was the whole fault. The rest is not diagnosed.

## What is known and what is not

At a fixed depth the split build returns exactly the same score and move as the
single-threaded build, checked at depths 6 and 7, so the search is correct when an
iteration runs to completion. The failure appears only under a time cut.

Two leads, neither tested:

- The split build prints an empty principal variation, so the root subset search
  never fills the main thread's PV stack or its root key list. Whether that
  reaches the aspiration window or repetition detection is not measured.
- Comparing the two builds at equal nodes rather than equal clock would separate
  a weaker search from a search that spends its nodes worse.

## State

`split_mode` is hard-disabled in `search.c` with the numbers above recorded in a
comment. Lazy SMP is the active multi-thread path, which is where the engine was
before this work, so nothing regresses. The engine still sizes its default thread
count to the physical core count, which is measured and kept.
