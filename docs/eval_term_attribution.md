# Which eval term would have to move, and the answer is none of them

25 December. Static test on the 316 king-safety and material collapses from the
equal-resource match: for each position, the network's own evaluation of the
position after the move it played and after Stockfish's better move, from our
side, plus the handcrafted term decomposition of the same two positions.

## The network already prefers the better move in most of them

**The network preferred the collapse move in 99 of 316 positions, 31.3 percent.**
In the other 217 the static evaluation already ranks the better move higher, and
the engine played the worse one anyway - which is a search result, not an
evaluation one.

## Where it is an eval error, the size and the shape

Required evaluation move (how far the eval has to travel for the choice to
flip), over the 99 positions where the network preferred the collapse move:
median **86 cp**, 25th 32, 75th 241, 90th 375.

The term with the largest wrong-sign contribution, counted per position:

| term | positions | share | median required move | 25th | 75th |
|---|---|---|---|---|---|
| mat_p | 17 | 17.2% | 91 | 61 | 213 |
| mob_b | 14 | 14.1% | 77 | 36 | 207 |
| pst_n | 7 | 7.1% | 67 | 62 | 89 |
| pst_p | 6 | 6.1% | 109 | 52 | 243 |
| shield | 6 | 6.1% | 55 | 30 | 117 |
| mob_n | 5 | 5.1% | 14 | 6 | 233 |
| mob_q | 5 | 5.1% | 89 | 57 | 292 |
| pst_b | 5 | 5.1% | 75 | 74 | 85 |
| mat_r | 5 | 5.1% | 259 | 229 | 462 |
| passed | 4 | 4.0% | 156 | 48 | 264 |
| pst_r | 4 | 4.0% | 25 | 20 | 30 |
| mob_r | 4 | 4.0% | 59 | 57 | 61 |
| pst_q | 3 | 3.0% | 208 | 49 | 456 |
| isolated | 3 | 3.0% | 51 | 43 | 427 |
| pst_keg | 2 | 2.0% | 56 | 4 | 109 |
| pst_kmg | 2 | 2.0% | 121 | 21 | 221 |
| mat_b | 2 | 2.0% | 352 | 227 | 478 |
| doubled | 2 | 2.0% | 122 | 120 | 125 |
| mat_n | 2 | 2.0% | 371 | 241 | 501 |
| mat_q | 1 | 1.0% | 28 | 28 | 28 |

## What this says

No single term is the lever. The top term explains 17.2 percent of the eval
errors, the top five together 48.5 percent, and the distribution has a long tail
across 20 terms. The best candidate, `mat_p`, covers 17 of 316 collapses - 5.4
percent of the positions in this test - and would need a median 91 cp swing to
flip them, with the 75th percentile at 213. A term that explains one collapse in
twenty and needs 90 centipawns is not a lever; it is a rounding error in a
different place.

The larger fact is the first one: 68.7 percent of these collapses are not
evaluation errors at all. The network already ranks the better move higher and
the engine plays the worse move, so the loss is made in the search - and the
horizon test already showed that four more plies does not fix them. So the search
is not too shallow; it is cutting the lines that refute the move it plays.

The next step this points at is a pruning audit, not an eval change: for the
collapse positions, record which rule removed the refutation - late move
reductions, futility, delta pruning, SEE pruning - and count them the same way
this test counted terms. That names a rule with a number, which is what a change
needs before it is written.
