# Relaxing the pruning rules does not recover the catalogue

Method: take confirmed errors from round 1 (position, the move our engine played,
the move Stockfish preferred), rebuild the engine with one pruning rule compiled
out, and ask each build for its move at a fixed depth. Recovery is the share of
errors where the build plays Stockfish's move. The reference build's recovery is
the chance of getting there by accident.

Depth 10, 400 positions from the catalogue:

| build | recovered | percent | vs reference |
| --- | --- | --- | --- |
| reference | 130/400 | 32.50 | - |
| futility off | 137/400 | 34.25 | +1.75 pp |
| delta pruning off | 136/400 | 34.00 | +1.50 pp |
| late move reductions off | 52/148 | 35.14 | +2.64 pp |

Depth 8, 150 positions:

| build | recovered | percent | vs reference |
| --- | --- | --- | --- |
| reference | 43/150 | 28.67 | - |
| futility off | 49/150 | 32.67 | +4.00 pp |
| delta pruning off | 43/150 | 28.67 | +0.00 pp |
| late move reductions off | 50/150 | 33.33 | +4.67 pp |
| all three off | 55/150 | 36.67 | +8.00 pp |

So turning every pruning rule off recovers at most 8 percentage points of the
catalogue. Sixty-three percent of the errors survive a build with no futility, no
delta pruning and no late move reductions at all. This is the third scale at
which the pruning has been tested - the 481-position audit, 400 positions at
depth 10, and 150 at depth 8 with the whole complex off - and at every scale the
answer is the same: no pruning margin is the fix.

The reference recovery number carries its own information. At depth 10 the engine
plays Stockfish's move on 32.5 percent of the catalogue when it starts the
position clean, so about a third of the recorded errors are not reproducible at
that depth and two thirds are. The reproducible two thirds are the real
population.

Method limits: the sample is drawn every sixth record from the catalogue, so it
spans all five lanes; the engine searches each position with a fresh hash, which
the game did not; and depth 10 is a proxy for the roughly 0.1 s a move the games
were played at.
