# Pre-registration: distillation from Stockfish's search at depth 13 (v2)

Written before any labelling of the training split. Supersedes v1, which was
void because its teacher turned out to be the teacher the net already had.

## Teacher

Stockfish 19, binary md5 `bf0d994cd40282eb56308d334cbfcdd9`, search evaluation
at **depth 13**: `go depth 13`, the `score cp` from the last info line before
`bestmove`. UCI reports that score from the side to move, so it is negated for
black to give white-relative centipawns, which is the convention the data files
use (`train_nnue.c` flips to side-to-move relative itself). Clipped to +-3000 cp,
the range of the existing labels.

**Verified to differ from the current teacher before spending the labelling
time.** On 200 positions from the training split, depth-13 search scores against
the labels the net was trained on: r 0.9233, mean absolute difference 130.3 cp,
and zero positions identical. The v1 failure was that nobody had checked this;
this time it was checked first.

## Student

Unchanged: two perspectives of 768 inputs, 256, 16, 1, 205,089 parameters, one
bucket, the same trainer, 5 epochs, learning rate 0.003, the same shard size and
the same init seed.

## Positions

The v3 training split, every fifth row, 1,599,986 positions, disjoint by game
from validation and test. Validation is the v3 validation split relabelled by the
same teacher. The test split is not touched and decides nothing.

## Control arm

Reused, and already trained: the same 1,599,986 positions, the same architecture
and schedule, with the existing labels (Stockfish static evaluation). Train mse
0.11573, validation 0.12186. It is the same net that is in the engine now at
reduced data, so the comparison is the teacher and nothing else.

## Decision rule, unchanged from v1

- Primary measure: Elo of the depth-13 net against the control net, standard
  protocol (0.1 s/move, 4000 book openings, hash 128, futility on both sides, KAT
  gate at 5000 nodes, one thread each).
- SPRT on side B (distilled) with H0 = 0, H1 = +15 Elo, alpha = beta = 0.05, LLR
  bounds +-2.944, cap 1,200 games. H1 is the minimum effect worth shipping.
- The reported strength figure is the fixed sample, never the SPRT bound.
- **Keep** if the SPRT accepts H1 and the fixed-sample point estimate is at least
  +10 Elo.
- **Revert** on rejection, or on an undecided cap. An undecided cap is a
  non-verdict on this teacher and sample size, not on distillation as a method.

## Cost, measured

Depth 13 costs 11.3 ms per position, 89 positions per second on one core, so
1,599,986 training positions is about 5.0 hours of labelling and the validation
split about 37 minutes. Training is 5 epochs over 1.6M positions, about 5 minutes.

## Not in scope

Any depth other than 13, any change to the student, any change to the search, and
any change to the book or the tablebases.

## Amendment 1 (24 December, after 282,734 local labels were analysed, before any net was trained)

**Mate scores are stored as +-3000.** The original labeller read only `score cp`
lines. A position whose depth-13 score is a forced mate therefore stored either 0
(the mate was found at every depth) or the last centipawn score from a shallower
depth. Measured on 2,000 random rows of the local file: **127 rows, 6.350 percent
(95 percent interval 5.28 to 7.42)**, are mate positions at depth 13, and all 127
change value under the fix. The examples are compressed rather than wrong-signed:
a position where black mates in 2 stored -1485, one where white mates in 9 stored
+872, one where black mates in 1 stored 0.

Mate rows are **kept**, not dropped: they are the positions where the score
matters most, and dropping 6 percent of them would bias the set. The mate rate is
measured on the whole file by counting rows at exactly +3000 and -3000 and
printed in the run summary, so the fix is measured rather than assumed.

**Consequence for the teacher comparison.** 6.35 percent of the labels move by
hundreds of centipawns, all of them in the decisive region, so any MAE figure
against the static teacher is now a mixture of the teacher difference and this
correction.

## Amendment 2 (24 December): verification is a tolerance, not exact agreement

The original said the labels would be spot-checked against local labels for exact
agreement. That check can never pass, and the promise was wrong. Stockfish's
depth-13 score depends on the transposition table, so it depends on which
positions were searched before it in the same process: on 6 test positions,
labelled cold and then warm after 500 unrelated positions, all 6 changed, by up
to 67 centipawns. Two runs over the same rows in different orders disagree by a
mean absolute difference of about 40 centipawns on a 50-row sample.

The check is therefore: same 200 rows, **mean absolute difference under 100
centipawns and correlation above 0.99**. Rows where one file is a mate score and
the other is not are expected to differ by the full clip and are counted
separately, not treated as failures.

This is a property of fixed-depth search, not an error to fix.
