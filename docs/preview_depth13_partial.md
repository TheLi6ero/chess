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
