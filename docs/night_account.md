# Six rounds, 30,000 games, and what they found

One night of measurement, 26 December. Every number below is measured on this
machine or on Kaggle, at 0.1 s a move against full-strength Stockfish, one thread
each, both colours, openings from a 40,457-position book.

## The rounds

| round | judge depth | engine | openings | games |
| --- | --- | --- | --- | --- |
| 1 | 10 | reference, md5 038767dd | slice 1 | 5,000 |
| 2 | 12 | reference | slice 2 | 5,000 |
| 3 | 12 | reference | slice 3 | 5,000 |
| 4 | 12 | after the change, md5 6c66954d | slice 2, same games as round 2 | 5,000 |
| 5 | 13 | after the change | slice 2, same games again | 5,000 |
| 6 | 13 | after the change | slice 3, same games as round 3 | 5,000 |

Rounds 2, 4 and 5 are the same 2,500 openings played twice each, so the
comparisons between them are game for game and the opening noise cancels.

## What the catalogue holds

Round 1, judge depth 10: 214,147 positions judged, 20,042 flagged above 150 cp,
7,760 confirmed at depth 14. 1.55 errors a game, 38.7 percent of flags confirmed.

Round 2, judge depth 12: 216,527 judged, 17,706 flagged, 9,002 confirmed. 1.80 a
game, 50.8 percent confirmed.

Round 3, judge depth 12: 215,345 judged, 17,811 flagged, 9,237 confirmed. 1.85 a
game, 51.9 percent confirmed.

Round 4, judge depth 12, after the change: 216,748 judged, 17,669 flagged, 9,102
confirmed. 1.82 a game, 51.5 percent confirmed.

Round 5, judge depth 13: 215,828 judged, 17,080 flagged, 10,437 confirmed. 2.09 a
game, 61.1 percent confirmed.

## The judge's depth matters more than the engine did

On identical games, 4,917 openings played in all three of rounds 2, 4 and 5:
errors a game went 1.800, then 1.820 after the engine change, then 2.087 when the
judge went from depth 12 to 13. The engine change is 0.9 sigma, which is nothing.
The judge change is fifteen percent, and it raises the share of flags that survive
confirmation from 51 to 61 percent.

So a deeper judge does not merely find more errors, it finds better ones: two
fifths of what a depth-10 judge flags are real, half of a depth-12 judge's, three
fifths of a depth-13 judge's. Any error rate quoted from this work has to name the
judge depth or it means nothing, and the 1.55 baseline understates the rate by
about a third against the deepest judge used here.

## The shape of the errors

Across rounds 1 to 3, 25,999 confirmed errors: middlegame 70 percent, opening 15,
endgame 14. By move number, 11 to 20 carries the most. By size, the bulk sits at
200 to 300 centipawns with a long tail above 900. By signature no single one
exceeds 39 percent and the top two only 58 percent between them - major or king
move 38.6, minor piece 20.1, pawn 17.2, quiet where a capture was available 11.5,
capture where quiet was better 9.2, missed check 2.0, check where quiet was
better 1.5.

## What was tested and rejected

Depth: four more plies avoids 19.3 percent of collapses.
Evaluation terms: no single term carries more than 17 percent of the attributable
gap, and the top five of twenty carry 48.5 percent.
Pruning rules: relaxing every rule at once recovers 8 percentage points of the
catalogue, and 63 percent of the errors survive a build with no futility, no
delta pruning and no late move reductions.
SEE ordering of captures: 14 percent fewer nodes at depth 8, 32 percent less
throughput, a net loss at a fixed time.
A one-ply check extension: an order of magnitude more nodes, not payable.
Spending 85 percent of the time budget instead of 55: 14 percent more nodes a
move, and a measured null on the catalogue, 1.800 to 1.820 errors a game.

## The diagnosis that survived

The engine reaches median depth 7 at 0.1 s, 96,345 nodes at 1.67 million a second.
Asked to score the position after its own move against the position after
Stockfish's preferred move, its static evaluation is indifferent - median gap 0
centipawns against a median judged drop of 281, and a correlation of -0.022 with
the size of the real mistake. Its own search sees at least half the drop in 10
percent of the catalogue at depth 2, 15 at depth 6 and 23 at depth 8, while
Stockfish sees these at depth 14.

So the two moves are indistinguishable to the evaluation, the search decides, and
the search is seven plies short of being able to decide correctly. No margin
change closes seven plies. The next move that the evidence supports is the
network, and docs/net_plan.md says what that would take.
