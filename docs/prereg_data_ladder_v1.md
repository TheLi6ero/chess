# Pre-registration: the data-size ladder (v1)

Written 24 December, before running. Its job is to decide whether the binding
constraint on this net is data volume or capacity, which is the question that
the 205,089-parameter count and 7.8 positions per parameter leave open.

## What is measured

Held-out MAE of the same architecture trained on the same teacher at five
training-set sizes, everything else identical.

    sizes      100,000   200,000   400,000   800,000   1,600,000 positions
    subsets    nested: each size is a prefix of the stride-5 sequence, so the
               smaller sets are strict subsets of the larger ones
    teacher    one teacher only, named per run (static evaluation first, then
               depth 13 once its labels are verified)
    shape      768 -> 256 -> 16 -> 1, 205,089 parameters, one bucket
    optimiser  Adam, lr 0.003, warmup TOTAL/50, identical seed, identical code

**Total optimisation steps held constant at 8,000,000, not epochs.** The trainer
computes total steps as positions times epochs, and its own comment records that
the trajectory depends on steps rather than epochs, so holding epochs fixed
would give the 100k model one sixteenth of the optimisation the 1.6M model gets
and would measure the budget instead of the data. Epochs therefore scale as
8,000,000/N: 80, 40, 20, 10, 5.

**Readout.** MAE in centipawns on the fixed validation split, teacher-labelled,
the same rows for every size. Reported with r, and with the training MAE so a
divergence between the two is visible.

## The decision rule, fixed now

Let g be the fractional MAE improvement from 400k to 1.6M:
g = (MAE(400k) - MAE(1.6M)) / MAE(400k).

- **Data still helps** if g >= 0.02 and the ladder is monotone within noise.
  Then the data axis is open and buying more positions is worth pricing.
- **Capacity binds** if g <= 0.005 and MAE(800k) - MAE(1.6M) <= 0.003 x
  MAE(800k). Then more data at this parameter count is not the lever, and the
  next move is capacity, not volume.
- **Inconclusive** in between. An inconclusive ladder is not a licence to buy
  data; it is a statement that this instrument cannot separate the two at these
  sizes.

## What this cannot decide, stated in advance

MAE is a fit measure, not strength. The only measured conversion we have from
MAE to Elo is the bucketing run: a 3.7 percent MAE improvement (101.9 to 98.1)
bought +9.6 modeled Elo with a 95 percent interval of -24.5 to +43.7, which is
indistinguishable from zero. So a falling MAE curve is necessary but not
sufficient to justify buying data, while a flat curve is sufficient to stop.
The ladder decides whether to spend on data, not what the Elo will be.

## Two ladders, not one

The teacher changes the answer, so the ladder runs twice: once on the static
teacher we already have labels for, and again on depth-13 labels once those are
verified. A flat static-teacher ladder does not settle the depth-13 question,
and neither ladder is run before the first depth-13 net is trained and matched,
because that net is the one we care about and the ladder is only a decision aid
for what to do next.

## Cost

Each run is 8,000,000 steps at about 29,000 steps per second, so about five
minutes, and the whole five-rung ladder is about 25 minutes of one core.
