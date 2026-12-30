# Pre-registration: the LMR table, re-tested on Elo at the current evaluation

Written before the run. Nothing below changes after a result is seen.

## The question

Does the logarithmic late-move-reduction table gain Elo at the current
evaluation, at 0.1 s a move with two threads a side, against the coarse rule
this engine ships?

## What the two builds are

One source tree, two binaries.

    side A: -DLMR_TABLE   r(d, m) = 0.75 + ln(d) * ln(m) / 2.25, whole plies,
                          zero below depth 3 or the fourth legal move
    side B: no flag       the coarse rule in negamax_inner, unchanged

Both sides: two threads, hash 128, NNUE, futility as shipped, no book, no
tablebase. The table is built by lmr_init at startup; the flag adds no runtime
cost per node beyond a table lookup.

## What the record says before the run

Minus 1.94 percent nodes, plus 0.050 ply, minus 0.9 Elo, measured against the
classical evaluation. DECISIONS lists the LMR table under "search efficiency
changes, scored on Elo and not on nodes" and defers it to a better evaluation.
The signature rule classifies it as a speed change: it bought depth and lost
Elo, which is the quadrant that needs Elo evidence before it is believed.

The reason it is worth re-testing at all: a late-move reduction is a bet that
the evaluation cannot tell the reduced move from the best one, and a more
accurate evaluation makes that bet safer. That is a mechanism the evaluation
change can touch, unlike the ordering changes.

## The sample

2,000 games, fixed, no early stopping. Five shards of 400 games, 200 openings a
shard from slice 2 of `2moves_v1.epd` (indices 2500 to 3500), each played twice
with colours swapped. 0.1 s a move. Same openings as the SEE re-test so the
samples are comparable.

## The metric and the decision rule

Elo from the score, with 1 sigma and the 95 percent interval. No SPRT bound.

    adopt    if the 95 percent lower bound is above zero
    reject   if the 95 percent upper bound is below zero
    else     inconclusive, the coarse rule stays as it is

Nodes per move and depth per move recorded for both sides as the signature
reading, not as the decision.

## Validity check before the run

Two builds were made and compared at a fixed depth 7 on three positions, one
thread, so the numbers are the tree size and nothing else:

    position                     base      -DLMR_TABLE   -DLMR_TABLE -DLMR_TABLE_INVARIANT
    2r3k1/1q2bppp/... (mid)      172,481   160,949       172,481
    r3k2r/p1ppqpb1/... (kiwi)    237,523   234,382       237,523
    r1bqkbnr/pppp1ppp/... (open)  75,393    64,607        75,393

The invariant build fills the same table with the coarse rule and comes out
bit-identical to the base on all three, which separates the table plumbing from
the numbers it carries: if the flag were wired wrongly, the invariant build
would differ. The real table saves 1.3 to 14.3 percent of nodes on these three
positions, which is larger than the 1.94 percent the record has for it and is
the reason the node reading is worth recording alongside the Elo.
