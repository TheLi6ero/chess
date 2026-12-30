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
