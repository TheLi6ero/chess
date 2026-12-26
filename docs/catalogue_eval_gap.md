# The catalogue's decisions are coin flips at our evaluation's resolution

Two measurements over all 7,760 confirmed errors from round 1.

## Our static evaluation cannot tell the two moves apart

`evalpair` gives the engine's static network evaluation of the position after
each move: the one we played, and the one Stockfish preferred. The gap is how
much better our own evaluation thinks the preferred move is, in our centipawns.

- Median gap: 0 cp. Median judged drop: 281 cp.
- The preferred move is ranked ahead in 3,549 of 7,760 cases, 45.7 percent - a
  coin flip.
- Pearson correlation between our gap and the judged drop: -0.022. There is no
  relationship at all.
- By drop band, our gap averages 4 cp in the 150-200 band, 5 cp in 200-300, 3 cp
  in 300-500, -4 cp in 500-900 and -12 cp above 900. The bigger the real mistake,
  the less our evaluation sees it.

This is partly by construction: a static evaluation of the position after our
move cannot see a refutation that happens two plies later. What it does establish
is that the two moves look identical to the network, so the choice between them
is decided entirely by search.

## Our search does not see it either, at any depth it reaches in 0.1 s

Same question asked of the engine's own search: score the position after each of
the two moves, from our side, at a fixed depth. 150 positions sampled evenly from
the catalogue.

| depth | ranks the preferred move ahead | sees at least half the judged drop |
| --- | --- | --- |
| 2 | 33.3 percent | 10.0 percent |
| 4 | 31.3 percent | 11.3 percent |
| 6 | 49.3 percent | 15.3 percent |
| 8 | 51.3 percent | 22.7 percent |

Median judged drop 292 cp. So even at depth 8, three quarters of the catalogue
shows a refutation our own search cannot see, and the ranking is a coin flip.

Read with the horizon result - four more plies avoids 19.3 percent of collapses -
the picture is a slow convergence: the refutation is real, Stockfish sees it at
depth 14, and we would need to search much deeper than 0.1 s allows to see it
ourselves.

## What this means for the fix

No pruning margin, no evaluation term and no modest depth increase is named by
this catalogue as the fix. What it names is reach: either the search has to see
more per unit of time, or the evaluation has to rank these moves correctly without
the search. Both are larger than a margin change, and both are measurable against
this catalogue, which is why the catalogue is worth having.

Limits: the sample is every k-th record, so it spans all five lanes; depth 10 and
12 runs were abandoned when they exceeded the time budget, so the curve stops at
8; and `evalpair` evaluates after the move with the opponent to move, which is the
right question for the search and the wrong one for a static evaluation.
