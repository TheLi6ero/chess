# Pre-registration: piece-takes-pawn captures ordered below the killers

Written before the match ran, and not changed after a result is seen.

## The change

A capture whose victim is a pawn and whose attacker is not a pawn scores 1<<19,
which is below both killers at 1<<20. Every other capture keeps its current
score of 1<<21 plus MVV-LVA, above the killers. No SEE is used and no other
ordering term changes.

The reasoning: a queen taking a defended pawn is a losing capture that the
current ordering tries before a killer that has already caused a cutoff at this
ply. The proxy separates those cheaply, from information MVV-LVA already
computes, so it costs nothing at run time.

This is a tree change. The move order changes, so node counts change, and the
result must be read as a strength measurement rather than a speed measurement.

## What is expected

+3 to +7 Elo. Acceptance at +5. Below +3 the idea is dropped rather than paid
for with a defender check, in the user's words.

## The match

2,000 games at 0.1 s a move, two threads a side, slice 2 openings, five shards
of 400 games, against the new baseline, which is the four-column blocked build
that became the baseline on 30 December. Both binaries come from the same source
and the same net and differ only by `-DKILLER_OPTION_A`.

Secondary: nodes and depth per move, recorded per game, since this one changes
the tree.

## Sanity checks before the match

The evaluation must be bit identical to the baseline, because only the ordering
changed; a difference there means the patch touched something it should not
have. The known-answer test against a random mover must pass on both sides.

## What would make this a bad result to accept

A positive score whose interval includes zero, or a node count that rises enough
to explain the score as a search effect rather than a pruning gain.

## Result

Run on 30 December, 2,000 games, 0.1 s a move, two threads a side, slice 2
openings, against the four-column blocked baseline.

    shard 0   400 games   +86 =239 -75
    shard 1   400 games   +82 =236 -82
    shard 2   400 games   +88 =221 -91
    shard 3   400 games   +91 =239 -70
    shard 4   400 games   +90 =229 -81
    total   2,000 games  +437 =1164 -399

Score 0.5095. Modeled Elo +6.6, 1 sigma 7.8, 95 percent interval -8.6 to +21.8.
LLR at H0 zero against H1 five is +0.34, so the SPRT did not stop and the full
2,000 games were played.

**Against the pre-registered rule.** The point estimate of +6.6 is above the +5
acceptance, and the interval is not: it runs from -8.6, which is below zero and
well below the +3 drop threshold. The pre-registration named this exact case as
a bad result to accept, a positive score whose interval includes zero, so the
change is not accepted on this evidence.

**The node reading did not carry through.** The same ten positions at fixed
depth 10 showed 6,516,920 nodes for the baseline against 5,442,544 for the
killer ordering, 16.5 percent fewer, but with a per-position spread from 35
percent fewer to 21 percent more: mean ratio 0.9424, median 1.0111, standard
deviation 0.1921, five positions worse and four better. The single probe
position that first suggested a 33 percent drop was the outlier.

So 16.5 percent fewer nodes bought a point estimate of +6.6 Elo with an interval
that includes zero. That is the same lesson as the data ladder and the depth-14
teacher, in a different place: a node reduction is a description of the tree,
not a measurement of strength.
