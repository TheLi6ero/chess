# Pre-registration: depth-5 teacher against the static control, full 1,599,986 positions

Written before the run starts, on 24 December 2026. Nothing below may change
after the first position is labelled.

## Question

Does a network trained on shallow search labels, depth 5, play better than a
network trained on the Stockfish static evaluation, on the full 1,599,986
positions?

The preview ordering was static best, depth 5 next, depth 13 worst: in fit, depth
13 was closest to the depth-13 target (r 0.893, MAE 241.7) and lost to the static
control anyway; depth 5 reached r 0.875 and MAE 245.6 at a fraction of the cost.
That ordering is monotone in teacher depth and is consistent with the
double-counting hypothesis, which is a hypothesis and not a result.

## Labelling

Depth 5, the mate-aware labeller (a mate stored as plus or minus 3000), the same
code that produced the depth-13 file, run over the full 1,599,986 positions in
two sessions of four shards each. Each shard writes one slug and one file; the
merge is refused unless the count equals the range.

## Training and match

Identical to the depth-13 run in docs/prereg_match_full_1_6m.md: same rows, same
architecture, same seed, same budget, same protocol, same decision rule (SPRT
H0 0, H1 +15, alpha = beta = 0.05, bounds plus or minus 2.944, cap 1,200 games,
0.1 s per move, hash 128 MB, one thread each, 2moves_v1 first 4,000 openings
from both colours, KAT gate at 5,000 nodes, four games at a time).

## The control is shared, and that is a check rather than an assumption

The static control net here is the same data, seed and budget as the control in
the depth-13 run. The two kernels train it independently, so the two control
binaries should be bit-identical. If they are not, that is a fault in the
training setup and it is reported before either match is read, not averaged over.

## What the outcomes would mean

- depth 5 beats the static control: shallow search labels are worth something at
  this time control, and the depth-13 loss is then about depth rather than about
  search labels in general. It would still not show why.
- depth 5 also loses to the static control: the static teacher wins against both
  search teachers on this data, which points at the data or the training budget
  rather than at teacher depth.
- depth 5 is level with the control, LLR inside the bounds at the cap: nothing
  demonstrated, and the ordering seen in the preview is not reproduced in play.

None of these three outcomes is a strength claim about the engine. All three are
statements about which teacher is worth training on next.

## Prediction, recorded before the run

From the preview, the expectation is that depth 5 also loses to the static
control, though by less than depth 13 did. If it wins, the teacher-depth lever is
real and the next experiment is a sweep of shallower depths, not deeper ones.
