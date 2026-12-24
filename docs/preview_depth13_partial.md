# Preview: depth-13 teacher on the first 28 percent, 24 December

**This is a preview, not the result.** The four split kernels produce the full
1,599,986-row file around 20:25, and the pre-registered match runs on that. The
numbers here exist only because the user asked for a read before then.

## Data

The user stopped the fixed 1.6M run at 18:49. Its committed output held four
shard files totalling **452,442 rows** (112,913 / 112,998 / 113,396 / 113,135),
all distinct, all present in the 1,599,986-row source, covering source indices 0
to 453,582: the first 28.3 percent, not a random sample. Mate rate on the file
**5.410 percent** (13,345 at +3000, 11,133 at -3000).

That file is a mild phase skew against the whole set: fullmove mean 31.5 against
29.8, pieces mean 19.4 against 20.4, endgames 17.1 against 14.8 percent,
openings 11.5 against 14.6 percent.

## The two arms, matched

Both nets trained on the same 432,442 rows with the same 20,000 held out, same
architecture, same seed, 5 epochs, learning rate 0.003. The candidate used the
depth-13 labels, the control the static labels on exactly the same rows. Both
were validated against the **same held-out depth-13 file**, so neither had an
easier yardstick.

| arm | teacher | correlation | MAE |
| --- | --- | --- | --- |
| candidate | Stockfish depth 13 | 0.893 | 241.7 cp |
| control | Stockfish static | 0.837 | 265.3 cp |

The candidate is 8.9 percent closer to the depth-13 target. That is a fit
measure: it says the candidate learned the better teacher's function, not that
it plays better.

Quantisation verified: integer pipeline against float, r 0.999871 / MAE 8.62 cp
(candidate), r 0.999836 / MAE 5.68 cp (control).

## The match

Control is A, candidate is B, SPRT on B with H0 = 0, H1 = +15, 0.1 s per move,
hash 128, KAT enforced at 5,000 nodes, 2-move book limited to 4,000 openings,
cap 500 games, replay enabled.

The local sandbox pauses between turns, so the match only accumulates while a
call is running: about 25 games per call, not a continuous run. Whatever it
reaches is reported as preliminary with its interval, and the full-file match
supersedes it.

## Three teachers, 24 December 19:35

Same 432,442 training rows, same seed, same 5 epochs, all measured on the same
20,000 held-out rows against the **depth-13 target**:

| teacher | correlation | MAE |
| --- | --- | --- |
| Stockfish static | 0.837 | 265.3 cp |
| Stockfish depth 5 | 0.875 | 245.6 cp |
| Stockfish depth 13 | 0.893 | 241.7 cp |

Depth 5 reaches almost the depth-13 fit (245.6 against 241.7) for a fraction of
the labelling cost: 452,442 positions in about four and a half minutes at 1,700 a
second, against roughly three hours for the same rows at depth 13 on Kaggle.

## What the play test has said so far

Depth 13 against the static control, stopped at 133 games to free the cores:
131 games, W 12 D 61 L 58, score 32.4 percent, **-127 Elo, 95 percent interval
-159 to -95**, LLR -2.40 against H1 = +15, bound -2.944 not reached.

Depth 5 against the static control: started 19:36, cap 500, replay on, unfinished.

Two explanations were offered for the depth-13 loss and neither is established:
data thinness (432,000 rows) and double counting (a search result as a static
evaluation target, so the engine's own search adds depth on top of a teacher that
already contains it). The fit numbers do not separate them. Only the play test
does, and it needs a few hundred games.

## Depth 5 against the control: the SPRT decided, and it decided against the teacher

Same 432,442 training rows, same seed, same 5 epochs, same protocol as the
depth-13 match: 0.1 s a move, hash 128 MB, 2moves_v1 first 4,000 openings from
both colours, SPRT H0 0 / H1 +15, alpha = beta = 0.05, bounds -2.944 and +2.944.

221 games: W 30 D 102 L 89, score 36.7 percent, modeled -95.1 Elo with a 1 sigma
of 24.3 (95 percent about -143 to -48), LLR -2.96, no capped games. The LLR
crossed the lower bound, so the test accepts H0: no gain of plus 15 Elo was
demonstrated, and the point estimate is 95 Elo worse than the static control.

So on the 28 percent slice, in play: static best, depth 5 next, depth 13 worst,
neither search teacher an improvement. Depth 13 lost 127 Elo and depth 5 lost 95.

What this establishes: on this data, at this time control, with this
architecture, both search teachers play worse than the static teacher, and the
shallower one plays less badly. It does not establish the mechanism. The
double-counting explanation predicts both the ordering and the size ordering,
and so does "search labels are a harder regression target at this budget"; no
measurement here separates them. The full-file runs decide whether the ordering
survives at 1,599,986 rows.
