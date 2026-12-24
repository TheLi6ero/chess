# Pre-registration: distillation from Stockfish's static evaluation (v1)

Written on 24 December before any labelling or training. Nothing here changes
after a result is seen; a change is a new pre-registration with a new name.

## Teacher

Stockfish 19, binary md5 `bf0d994cd40282eb56308d334cbfcdd9`, its **static
evaluation only**, read from the `eval` command's `Final evaluation` line. No
search, no depth limit, no quiescence. Converted to side-to-move relative
centipawns and clipped to +-3000 cp, which is exactly the range of the labels the
current net was trained on (`train_nnue.c` divides the label by 400 to get the
net's output units, so the label column is centipawns).

## Student

Unchanged, so that nothing but the teacher differs: two perspectives of 768
inputs, 256, 16, 1, 205,089 parameters, one bucket, the same trainer, 5 epochs,
learning rate 0.003, the same shard size and the same seeds.

## Positions

The existing v3 training split, every fifth row: 1,599,986 positions spread
across all games, disjoint by game from the v3 validation and test splits.
Validation is the v3 validation split relabelled by the same teacher. The test
split is not touched and is used for no decision.

## The control arm, and why it is not optional

The same 1,599,986 positions, the same architecture, the same schedule, trained
on the **existing labels**: our own engine's search evaluation, in the same
units. Without the control, any difference is confounded with the reduction from
8.0M positions to 1.6M. With it, the comparison is the teacher and nothing else.

## What is being tested

Whether imitating Stockfish's static evaluation plays better than imitating our
own search evaluation, at identical positions, capacity and schedule.

## Decision rule, fixed now

- Primary measure: Elo of the distilled net against the control net, standard
  protocol (0.1 s/move, 4000 book openings, hash 128, futility on both sides,
  KAT gate at 5000 nodes, one thread each).
- Stopping rule: SPRT on side B (distilled) with H0 = 0, H1 = +15 Elo, alpha =
  beta = 0.05, LLR bounds +-2.944, cap 1,200 games. H1 is the minimum effect
  worth shipping: a teacher swap costs a labelling pass and a retrain, so it must
  buy at least 15 Elo to be worth keeping.
- The reported strength figure is the fixed sample, never the SPRT bound: at the
  cap the interval is computed from all games played.
- **Keep** if the SPRT accepts H1 and the fixed-sample point estimate is at least
  +10 Elo.
- **Revert** if the SPRT rejects, or if the cap is reached undecided. An
  undecided cap is a non-verdict on this teacher and this sample size, not a
  rejection of distillation as a method; a second look needs a new
  pre-registration with a different teacher or a larger sample.
- Nodes/move and depth/move are reported for both sides as the signature.

## Sample-size arithmetic, from measured variance

The 400-game 8.4M match measured 1 sigma 17.4 Elo, so 1,200 games gives about
10.0. A true +15 effect reaches the LLR bound at about 1,100 games on average, a
true +25 at about 450, and a true +5 never reaches it. So 1,200 games is enough
to decide an effect worth shipping and not enough to certify a small one, which
is the intent.

## Cost, measured rather than estimated

Labelling runs at 20,400 positions per second through one Stockfish process, so
1.6M training positions plus 200,038 validation positions is about 90 seconds.
Training is a 5-epoch pass over 1.6M positions, measured once it starts.

## Not in scope

Stockfish search labels at depth 14 or deeper (the expensive teacher), any change
to the student architecture, any change to the search, and any change to the book
or the tablebases.
