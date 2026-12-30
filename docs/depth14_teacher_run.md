# The depth-14 teacher run

Pre-registered before the labelling started: the same 844,551 positions, the same
nine epochs, the same 7,600,959 steps and the same recipe as the depth-5 corpus
net, with the teacher's depth as the only variable. The question was whether a
depth-14 teacher produces a better net than a depth-5 teacher when everything
else is held fixed.

## Labelling

844,551 positions relabelled at Stockfish depth 14 on Kaggle CPU, in five
shards. Per shard 168,910 rows in 142 to 165 minutes, which is 17.65 to 19.77
rows a second, so the whole set cost about 2.6 hours of wall clock on five
sessions. The shards were reassembled in source row order with zero order
mismatches, and uploaded as the dataset `theli6ero/chess-corpus-844k-depth14`
together with both 20,000-row validation files.

## Training

844,551 rows, nine epochs, 7,600,959 steps, peak learning rate 0.0030, warmup
TOTAL_STEPS/50, Adam, the shipped trainer. Wall clock 5.96 hours, against an
estimate of 3.7 to 4.4 hours and 4.6 to 5.5 with headroom, so the estimate was
optimistic by about a third: the measured ladder rate of 6 to 7 hours per 8
million steps was the better predictor and should have been the one used.

## Result

    trainer held-out (20,000 rows)   corr 0.733   MAE 598.5 cp
    output range                     min -5359  max 4493  mean -406
    engine readout on val20k_d14     MAE 598.6 cp   r 0.531

The expected band was 95 to 105 cp. The net lands six times outside it.

The depth-5 control on the same rows, same recipe, same epochs and steps, is
train 0.4181 against validation 0.6258, held-out correlation 0.848 and MAE
165.2 cp.

## The three diagnostics, in the order the user set

1. **The loss curve.** Train descended throughout: 1.176, 0.911, 0.798, 0.709,
   0.631, 0.564, 0.510, 0.474, 0.457. Validation did not follow: 5.15, 5.43,
   4.91, 4.88, 4.61, 4.28, 4.13, 4.26, 4.19. It flattened near 4.2 by epoch 6
   and stayed there while training loss kept falling.
2. **The learning-rate schedule.** Peak 0.0030 after a 152,019-step warmup, and
   the logged rate decays to 0.000000 by the last epoch. The schedule ran as
   configured.
3. **The val/train gap.** Train MSE 0.457 against validation 4.19, a factor of
   9.2. The depth-5 control's factor is 1.5.

The weights themselves were not suspected, because none of the three looks
normal.

## What was ruled out

**The labels.** The depth-14 and depth-5 label files cover the same 844,551 rows
in the same order, so they can be compared directly. Correlation 0.9372
overall and 0.9359 to 0.9388 in each of the eight 100,000-row blocks, so no
shard is inverted or misaligned. Block means agree (7.2 against 7.4, then 11.1
against 12.9, and so on). Only 347 rows, 0.04 percent, have the two teachers
disagreeing on the sign by more than 100 cp. The labels are sound; they are
sharper, with a standard deviation of 1105 cp against 882, both clamped at 3000.

**A constant offset.** On the 20,000 depth-14 validation rows the mean
prediction is 14.0 cp against a label mean of 36.7, so the offset is trivial,
and removing it leaves the error at 598.5 with r 0.531. The failure is in the
ordering.

**The packaging.** The manifest hash, the build check and the KAT gate all ran
in the match kernel before any game, and the sanity readout stopped the match
before it started, which is what those checks are for.

## The finding

The shipped net, trained only on depth-5 labels, ranks these depth-14 rows at
r 0.889. The net trained on the depth-14 labels ranks them at r 0.531. Training
on the target produced a worse ranking of that target than training on a
different target did.

The reading, as a hypothesis rather than an established mechanism: the
depth-14 target carries position detail this feature set cannot generalise
from 844,551 positions, so nine passes over each position memorise it instead.
The depth-5 control with the same nine passes does not overfit at all, so the
recipe and the corpus alone are not the cause.

## Decision

Parked. The user chose to spend the next block on the node profiler instead,
on the reasoning that the shipped net already ranks depth-14 rows at r 0.889
having never seen that target, so any depth-14 net has to clear that bar to be
worth anything, while speed is orthogonal to the teacher and buys depth
regardless.

The trained net is kept on disk, md5 `eee3c1769036d12ca1c1ceec2c648c00`. The
retrain at five epochs instead of nine is recorded as the optional next step if
the depth-14 line is reopened: five passes per position is the shipped recipe's
rate, and the control shows five passes on this corpus does not overfit.

Neither strength match was run. Nothing here measures play.
