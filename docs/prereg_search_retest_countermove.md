# Pre-registration: countermove ordering, re-tested on Elo at the current evaluation

Written before the run. Nothing below changes after a result is seen.

## The question

Does countermove ordering gain Elo at the current evaluation, at 0.1 s a move
with two threads a side, with the LMR table on both sides?

## What the two builds are

One source tree, two binaries, from the source as of the LMR adoption.

    side A: -DCM_ENABLE   a packed-move table indexed by side to move and the
                          opponent's last move, filled on a quiet cutoff, scored
                          just below the two killers and above history
    side B: no flag       killers and history only

Both sides carry the LMR table, which is on by default from this commit, so this
tests countermove in the shipped configuration. Both sides: two threads, hash
128, NNUE, futility as shipped, no book, no tablebase.

## What the record says before the run

Measured as costing nodes rather than saving them: plus 1.3 percent at depth 10
and plus 11.0 percent at depth 11, and restricting the table to cutoffs at depth
2 and above still cost plus 6.6 and plus 7.2 percent. The recorded diagnosis is
that the key is position-independent, so the stored reply is arbitrary in most
positions, and this search is transposition-heavy. DECISIONS files countermove
under "search structure changes, not eval-dependent and not expected to move".

A local check before the run, one thread, fixed depth 7, with the LMR table on
both builds, does not reproduce the node cost: 159,484 against 160,949 and
63,048 against 64,607, so about 1 to 2 percent fewer nodes, not more. Two
positions at one depth is not evidence, but it does mean the old node figure
should not be carried into this run as a premise.

## The sample

2,000 games, fixed, no early stopping. Five shards of 400 games, 200 openings a
shard from slice 2 of `2moves_v1.epd` (indices 2500 to 3500), each played twice
with colours swapped. 0.1 s a move. Same openings as the SEE and LMR re-tests.

## The metric and the decision rule

Elo from the score, with 1 sigma and the 95 percent interval. No SPRT bound.

    adopt    if the 95 percent lower bound is above zero
    reject   if the 95 percent upper bound is below zero
    else     inconclusive, countermove stays off

Nodes per move and depth per move recorded for both sides as the signature
reading, not as the decision.
