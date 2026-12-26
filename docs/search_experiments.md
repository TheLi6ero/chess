# Three search changes measured against the catalogue, and what each cost

The catalogue says the engine's decisions are coin flips at its evaluation's
resolution, so the candidate fix was a search change that buys reach at a fixed
0.1 s a move. Each was built behind a compile flag so the reference binary is
byte-identical to the one that played the games (md5 676eb0f1), and each was
measured on positions from the round-1 catalogue.

## Ordering losing captures by SEE - rejected

A capture that loses material is a bad first try. Sorting captures by SEE and
putting the losing ones below the quiet moves cut nodes at depth 8 from 150,203
to 128,959, a 14.1 percent saving. But SEE is not free: throughput fell from
1.62 to 1.11 million nodes a second, 32 percent, so at a fixed 0.1 s the engine
searched 66,234 nodes instead of 95,630 and the median depth did not move.

Restricting the SEE to the first three plies, where ordering matters most, cost
5 percent more nodes than the reference instead of saving any. Rejected.

## A one-ply check extension - rejected on cost

The catalogue's complaint is that the search does not look at the reply, so
extending the line by one ply whenever a move gives check is the direct answer.
Eighty positions at depth 8 did not finish inside two minutes, against thirteen
seconds for the reference. The tree grows by roughly an order of magnitude, which
at 0.1 s a move is not payable.

## Using the whole time budget - kept, and it is small

The iterative deepening loop stops as soon as 55 percent of the time budget is
gone, so a move at 0.1 s finished in a median 0.077 s. Raising the stop to 85
percent took the median wall time to 0.101 s and the median nodes from 102,385
to 116,616, 14 percent more work per move. The median depth did not change but
the tail moved: positions reaching depth 9 or more went from 23 in 80 to 28.

Fourteen percent more nodes is about a tenth of a ply. It is free - the search
itself is untouched - and it is shipped, but nobody should mistake it for the
fix.

## What this establishes

The engine's search is not wasting its time in a way a small change recovers. It
reaches median depth 7 to 8 at 0.1 s, the refutation in the catalogue needs
roughly depth 14 to become visible, and each ply costs two to three times the
nodes. No change in this family closes that.
