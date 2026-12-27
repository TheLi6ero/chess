# Pre-registration: SEE ordering, re-tested on Elo at the current evaluation

Written before the run. Nothing below changes after a result is seen.

## The question

Does ordering losing captures by SEE gain Elo at the current evaluation, at 0.1 s
a move with two threads a side?

This discharges a recorded deferral. DECISIONS, "Deferred, with the reason each
is deferred", puts SEE among the pruning changes rejected against the classical
evaluation and says they are conditional results that wait on a better
evaluation. The rejection itself was on cost, not on Elo: 14.1 percent fewer
nodes to reach depth 8, against a 32 percent throughput loss, which at a fixed
clock searched fewer nodes and reached the same depth. No Elo match was ever
played on SEE. This is that match.

## The builds

One source tree, two binaries, differing only in the compile flag.

    side A: -DSEE_ORDER   (losing captures below the quiet moves, plies 1 and 2)
    side B: no flag       (the shipped ordering)

Both sides: two threads, hash 128, NNUE, futility as shipped, no book, no
tablebase, standard protocol. Flags verified from the binaries before the match
starts, and the two md5s recorded.

## The sample

2,000 games, fixed, no early stopping. Five shards of 400 games, 200 openings a
shard from slice 2 of `2moves_v1.epd` (indices 2500 to 3500), each played twice
with colours swapped. 0.1 s a move. The same openings as the two thread matches
of 27 December so the samples are comparable.

## The metric and the decision rule

The metric is Elo from the score, reported with 1 sigma and the 95 percent
interval. There is no SPRT bound on this run: the sample is fixed and the
interval is the measurement.

    adopt    if the 95 percent lower bound is above zero
    reject   if the 95 percent upper bound is below zero
    else     inconclusive, SEE stays off as it is today

Inconclusive is not a licence to switch it on. It stays off, and the obligation
is to say what would resolve it and at what game count.

## Secondary readings, recorded but not the decision

Nodes per move and depth per move for both sides, because the signature rule
says which claim has to be defended: a change that moves depth is a speed change
and needs Elo evidence, and SEE is expected to be exactly that shape. If SEE
reaches more depth and scores flat, that is a speed change that did not pay and
it is reported as such.

## What would make this result unusable

A side whose binary does not carry the flag it is supposed to carry; a shard
that drops games without saying so; fewer than 2,000 games pooled.
