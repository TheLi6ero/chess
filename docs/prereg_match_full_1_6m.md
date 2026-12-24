# Pre-registration: depth-13 teacher against the static control, full 1,599,986 positions

Written before the run starts, on 24 December 2026. Nothing below may change
after the first game is played.

## Question

Does a network trained on depth-13 search labels play better than a network
trained on the Stockfish static evaluation, when both are trained on the same
positions and played against each other?

This is the full-file version of the preview run, which the depth-13 candidate
lost at 133 games: 32.4 percent, modeled -127 Elo, 95 percent interval -159 to
-95, LLR -2.40. The preview was 28 percent of the rows; this is all of them.

## Data

Both networks are trained on the same 1,599,986 positions.

- candidate labels: depth-13 search, mate-aware labeller (a mate is stored as
  plus or minus 3000, never as 0 or a stale centipawn value), assembled from the
  four shard kernels and verified: 1,599,986 rows, 1,599,986 distinct FENs, union
  identical to the position file, mate rate 4.973 percent,
  sha256 f823e7b86576e9b5955eaf9a86abe75e7e3f5cfde09279cb328f9a252f7ad4f9
- control labels: the Stockfish static evaluation on the same rows, the file
  already used for every earlier control, sha256 ee5c7d7a5396c0543339339be9145a4d64fd1c261e7f5a329103d207145efb3c

## Training

Same architecture and budget for both, as in the preview: 768-256-16-1, one
bucket, 205,089 parameters, 5 epochs, learning rate 0.003 with warmup, the same
seed, the same total optimisation steps. 20,000 rows are held out and are not
trained on; they exist only to report the fit, which is not the measurement.

## Match

- 0.1 s per move, hash 128 MB, one thread per engine
- opening book 2moves_v1, first 4,000 openings, every opening played from both
  colours; the book is the source of starting positions only and is not a
  playing aid for either engine
- KAT gate at 5,000 nodes before the match, so a net that cannot mate a random
  mover cannot pass silently
- four games at a time, each game on its own pair of processes

## Decision rule, unchanged from the earlier pre-registration

SPRT with H0 at 0 Elo and H1 at plus 15 Elo, alpha = beta = 0.05, bounds -2.944
and +2.944.

- LLR at or above +2.944: accept H1. Report it as at least plus 15 modeled Elo,
  never as the true value.
- LLR at or below -2.944: accept H0. Report that no gain of plus 15 was
  demonstrated.
- 1,200 games reached with the LLR inside the bounds: undecided. Report the
  score with its 1 sigma and 95 percent interval and say so.

An SPRT stopping point is a decision, not a strength figure. Every Elo quoted
from this run is modeled, carries its uncertainty, and is stated with the time
control.

## What this run can and cannot establish

It compares two teachers on one dataset, at one time control, with one
architecture. A loss does not show the depth-13 labels are wrong; it shows this
network, trained this way and searched this way, plays worse. It cannot separate
"search labels double-count the engine's own search" from "the labels are
harder to fit in this budget" or from any other explanation on its own.

## Prediction, recorded before the run

From the preview, the expectation is that the depth-13 candidate also loses to
the static control on the full file. If it instead wins clearly, the preview's
result was a property of the small slice and not of the teacher, and that would
be the more important finding.
