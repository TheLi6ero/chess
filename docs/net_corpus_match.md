# The gate match: corpus net against net_d5

Pre-registered before training started in `docs/net_experiment_prereg.md`. The net
itself is described in `docs/net_corpus_run.md`.

## Result

2,000 games, +928 =147 -925, score 0.5008.

- Modeled Elo +0.5, 1 sigma 7.8, 95 percent interval -14.7 to +15.8.
- Time control 0.1 s a move, one thread each, Hash 128, NNUE evaluation, no book.
- 1,000 openings from slice 2 of the catalogue book, each played twice with
  colours swapped, 2,000 games total.
- SPRT at H0 zero Elo against H1 fifteen did not stop: LLR -1.732 at the end,
  neither the plus nor the minus 2.944 bound reached.
- Draw rate 7.4 percent, so the games were decisive at this time control.

## Secondary endpoint: catalogue recovery

400 round-1 error positions, replayed at depth 10, counted as recovered when the
engine's first choice is the recorded best move.

| net | recovered | percent |
| --- | --- | --- |
| current `net_d5` | 123 / 400 | 30.75 |
| corpus net | 88 / 400 | 22.00 |

The corpus net recovers 8.75 points fewer. Treating the two samples as
independent, the standard error of that gap is about 3.1 points, so it is roughly
2.8 standard errors: a real difference, not noise.

The current net's 30.75 percent here sits close to the 32.5 percent recorded
earlier, which is a consistency check on the replay protocol.

## What the experiment says

The pre-registered reading is the one that applies: the corpus is not the
constraint. Replacing the training positions with 864,551 of our own self-play
positions, relabelled at the same teacher depth, produced no measurable change in
strength at 0.1 s a move, and it made catalogue recovery worse rather than
better.

Taken with the same-set fitting comparison in `docs/net_corpus_run.md` (corpus net
correlation 0.933 and 165.4 cp, current net 0.862 and 324.0 on the same 19,999
positions and the same depth-5 labels), the finding is sharper than a null: the
net can be brought substantially closer to this teacher on this distribution and
still play no better and recover fewer of the specific errors the catalogue
records. Closer imitation of a depth-5 Stockfish teacher is not where the
remaining strength is.

That points at the teacher or the search rather than the data. Which of those to
open next is a decision for the project owner, not a conclusion of this
experiment.

## Builds

Both engines built from `src_new` with the net header generated per net, verified
against the float pipeline on 600 positions (r 0.9995 for `net_d5`, 0.9998 for the
corpus net).

- `engine_cur` (net_d5) md5 `c3d1d04fb6d15885f3006505cae7307d`
- `engine_new` (corpus net) md5 `23d46f1ac2f5ad901151e40473cedb1f`

## Cost

Match 42.1 minutes for 2,000 games; recovery pass about 10 minutes. Kaggle kernel
`theli6ero/chess-match-corpus` version 3.
