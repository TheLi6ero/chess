# Pre-registration: pick-best move selection instead of the full sort

Written before Gate 1 ran, and not changed after a result is seen.

## The change

The search currently sorts the whole move list with an insertion sort at every
internal node and sorts the capture-only list at every quiescence node. Both
become a selection on demand: when the move loop asks for its next move, the
highest remaining score is swapped into that position. The comparator does not
change, and the root keeps its full sort because the root list is persisted
across iterations and re-ordered deliberately.

Because the comparator and the order are the same, the move order is identical
by construction, so the tree cannot change. The saving is that moves the search
never reaches are never ordered.

## What is expected

Ordering is 13.5 percent of the node, measured: score_moves 72 ns once per
internal node and sort_moves 149 ns on 0.41 sorts per node. Removing the sorting
of moves that are never tried should return 7 to 9 percent speed.

## The gates, in this order

**Gate 1, node count at fixed depth.** Ten positions, `go depth 10`, the full
sort against pick-best. PASS if the node ratio (pick-best over full sort) is at
most 1.03. Borderline between 1.03 and 1.05. FAIL above 1.05. The reasoning is
the user's: a 5 percent node increase turns an 8 percent speedup into about 5
percent effective, and a 10 percent increase eats it entirely.

The ten positions, fixed here:

    r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4
    r2q1rk1/ppp2ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPP2PPP/R1BQR1K1 w - - 0 8
    2r3k1/1q2bppp/p2pbn2/1p2p3/4P3/1BN2N2/PPPQ1PPP/2R2RK1 w - - 0 14
    rnbq1rk1/pp3ppp/2pb1n2/3p4/3P4/2NBPN2/PP3PPP/R1BQ1RK1 w - - 0 9
    4rrk1/pp1n1ppp/2pb4/8/2B1P3/2N2P2/PP3P1P/R2R2K1 w - - 0 16
    r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1
    8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1
    6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1
    r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10
    2r2rk1/1b1nbppp/pq1ppn2/1p6/3NP3/P1N1B3/1PPQBPPP/2RR2K1 w - - 0 15

**Gate 2, SPRT.** 2,000 games, 0.1 s a move, two threads a side, the same slice
as the earlier search re-tests, pick-best against the full sort.

**Gate 3, real search.** `go movetime 100` on the same ten positions, comparing
total nodes and depth reached, as the ground truth after the fixed-depth check
passes.

## Fallbacks if Gate 1 fails

In order: a larger K, forcing the killer and the table move into the top 3, or a
hybrid that keeps the full sort at the root and only selects below it.

## What is not being tuned

Nothing else changes in the same step. Same build flags otherwise, same net,
same everything.

## Gate 1 result

Run on 29 December, before Gate 2, on the ten positions above at depth 10.

    position       full sort      pick-best      ratio
    0                 529,717        529,717     1.0000
    1                 440,260        440,260     1.0000
    2               2,205,489      2,205,489     1.0000
    3                 188,172        188,172     1.0000
    4                 437,820        437,820     1.0000
    5               1,349,422      1,349,422     1.0000
    6                  90,537         90,537     1.0000
    7                      15             15     1.0000
    8                 799,149        799,149     1.0000
    9                 476,339        476,339     1.0000
    total           6,516,920      6,516,920     1.0000

PASS on the node bar, at exactly 1.0000, which is what a change that preserves
the move order should produce.

**Speed: FAIL.** `go movetime 500` on six positions, same depth reached in every
case, mean nps 1,454,596 for the full sort against 1,425,049 for pick-best, which
is 2.0 percent slower rather than 7 to 9 percent faster. The expectation was
wrong about where the cost is: an insertion sort over 17.8 moves is cheap, and
selecting the maximum on demand at every iteration replaces one sort with an
equivalent amount of scanning, plus a second comparison for the stable
tie-break.

**A finding worth keeping.** The first implementation selected the maximum with
`>` alone, which is not stable: among the many moves that tie on score 0, the
swap at each step reorders the tail, so the tie-break differed from the stable
insertion sort and the tree changed. On one position that moved the node count
from 440,260 to 182,040 at depth 10 while the principal variation and the score
stayed identical. Carrying the generation index as a second key restored the
order exactly and the node counts became identical on every position. So a
partial sort that is not stable is not a pure speed change, whatever the score
comparison says.

**Decision: stop here, do not run Gate 2.** The change is implemented behind
`-DPB_MAIN -DPB_Q` and is off by default. A partial sort that only orders the
first K moves eagerly is a different change, since it does alter the tree, and it
needs its own pre-registration before it is measured.
