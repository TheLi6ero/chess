# Pre-registration: aspiration windows, re-tested on Elo at the current evaluation

Written before the run. Nothing below changes after a result is seen.

## The question

Do aspiration windows gain Elo at the current evaluation, at 0.1 s a move with
two threads a side, with the LMR table on both sides?

## What the two builds are

One source tree, two binaries, from the source as of the LMR adoption.

    side A: -DASP_ENABLE   each iteration from depth 4 is searched in a window
                           of the previous score plus or minus 50, widened on a
                           fail, instead of the full window
    side B: no flag        full window every iteration, as shipped

Both sides carry the LMR table. Both sides: two threads, hash 128, NNUE,
futility as shipped, no book, no tablebase.

## What the record says before the run

The worst of the four. A narrow window changed the score on 6 of 10 positions
and raised the node count by 5 percent at a delta of 50 and 4 percent at a delta
of 150, and it only became neutral at a delta of 400, where it saves nothing.
The recorded diagnosis is that the loss comes from the search being
window-dependent, that the LMR re-search condition tests beta, and that a narrow
window leaves bounds rather than exact scores in the transposition table. The
note in the source says the machinery is correct, because a window wide enough
never to narrow reproduces the full-window build exactly, and that the window
dependence is inherent to PVS rather than a defect here. DECISIONS files
aspiration under "search structure changes, not eval-dependent and not expected
to move".

A local check before the run, one thread, fixed depth 7, with the LMR table on
both builds, does not reproduce the node cost: 132,128 against 160,949 and
63,891 against 64,607, so 1 to 18 percent fewer nodes. That is the opposite sign
from the record. Two positions at one depth is not evidence, but the old node
figure is not carried into this run as a premise.

## The sample

2,000 games, fixed, no early stopping. Five shards of 400 games, 200 openings a
shard from slice 2 of `2moves_v1.epd` (indices 2500 to 3500), each played twice
with colours swapped. 0.1 s a move. Same openings as the other three re-tests.

## The metric and the decision rule

Elo from the score, with 1 sigma and the 95 percent interval. No SPRT bound.

    adopt    if the 95 percent lower bound is above zero
    reject   if the 95 percent upper bound is below zero
    else     inconclusive, aspiration stays off

Nodes per move and depth per move recorded for both sides as the signature
reading, not as the decision.
