# The corpus net: one net on the catalogue corpus, and what it measured

Pre-registered in `docs/net_experiment_prereg.md` before training started. One
net, same architecture, same parameter count, same teacher depth as the current
`net_d5`; only the positions change. The gate is a match, not a held-out number.

## What ran

Corpus: 864,551 positions from rounds 3 to 6 of the catalogue run, 20,000 games
at 0.1 s a move. Every position relabelled at depth 5 with Stockfish 19
(md5 `bf0d994cd40282eb56308d334cbfcdd9`), because the corpus carries judge-depth
labels (12 for rounds 3-4, 13 for rounds 5-6) and the teacher has to stay fixed.

Relabel: 864,551 labels, 0.98 to 1.1 ms per position, 14.5 minutes on one core.
This was measured, not estimated; the estimate before it was 35 minutes.

Split: the first 20,000 labelled positions held out, 844,551 for training.

Training: 9 epochs, peak learning rate 0.0030, warmup TOTAL_STEPS/50, Adam, same
seed, `tools/train_nnue.c`, 205,094 values in the net file. 7,600,959 steps,
24,391 steps per second measured here, about 5 minutes of stepping.

Final train MSE 0.4181, validation MSE 0.6258.
Trainer held-out on the 20,000 held-out positions: correlation 0.848, mean
absolute error 165.2 cp.
Net md5 `02757f8938df2428a58e6644d9a86df4`, uploaded as the private dataset
`theli6ero/chess-net-corpus`.

## Same-set comparison against the current net

Both nets scored by the engine's own evaluation on the same 19,999 held-out
positions against the same depth-5 labels:

| net | correlation | mean absolute error |
| --- | --- | --- |
| current `net_d5` | 0.862 | 324.0 cp |
| corpus net | 0.933 | 165.4 cp |

The corpus net is much closer to the depth-5 teacher on this corpus's positions.
That is a statement about fitting this teacher on this distribution, not about
playing strength: `net_d5` is scored on positions from a different distribution
than the one it was trained on. The match decides strength.

Measurement note: the engine's evaluation returns white-POV. A first attempt at
this comparison applied the side-to-move flip twice and produced a correlation of
minus 0.002 for both nets; the table above is after fixing the sign convention.
The corpus net's 165.4 through the engine path agrees with the trainer's 165.2,
which cross-checks the two evaluation routes.

## Why this ran here and not on Kaggle

The first Kaggle attempt ran five hours without finishing against a 110-minute
estimate, and it was cancelled at 20:26 on the theory that 1,520 checkpoint saves
of a 2.5 MB file to Kaggle's network-backed working directory were the cause.
That theory is dead, measured by a purpose-built diagnostic kernel:

- checkpoint every 5,000 steps into `/kaggle/working`, 38 saves: 329.6 s
- checkpoint every 250,000 steps into `/kaggle/working`, 1 save: 329.4 s
- checkpoint every 5,000 steps into `/tmp`: 330.8 s

So 0.01 s per save into `/kaggle/working` and 0.04 s into `/tmp`; 1,520 saves
cost about 15 seconds, not four hours. The same kernel did 190,000 steps in
328.8 s, which is 578 steps per second. The identical trainer, source, flags and
data here did 190,000 steps in 8.6 s, which is 21,981 steps per second, with an
identical net header and identical initial weights. The Kaggle node was 38 times
slower per step than this machine, and the current net's own training implies
1,690 steps per second, so Kaggle CPU step rate has varied by at least 3x between
nodes. That spread, not checkpointing, is what a five-hour run looks like.

Consequence for the record: the cancellation was made on a wrong explanation and
may have discarded a run that was close to finishing. The training was moved here
where the rate is known and the work is visible.

## Deviations from the pre-registration, stated

1. Steps: 7,600,959, not the pre-registered 7,899,930. Nine epochs over the
   actual 844,551 training rows is 3.8 percent fewer gradient steps than the
   pre-registration's number, which was written as 9 epochs over 860,000
   positions. The recipe the pre-registration names (9 epochs) was kept rather
   than inventing a fractional tenth epoch.
2. Hardware: trained on the project machine, not on Kaggle. Same trainer source,
   same flags, same seed, same Stockfish binary, same architecture. Only the
   machine differs, which the pre-registration does not fix.

## Gate

A match against `net_d5`, pre-registered: 2,000 games at 0.1 s a move, one thread
each, 1,000 openings from slice 2 played twice with colours swapped, SPRT at H0
zero Elo against H1 fifteen, alpha and beta 0.05. Secondary endpoint: catalogue
recovery on 400 round-1 error positions at depth 10, where `net_d5` stands at
32.5 percent. Result recorded in `docs/net_corpus_match.md` when it lands.
