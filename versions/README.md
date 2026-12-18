# Binary versions and the node limit they were measured at

A baseline measured at one node limit must never be compared against one
measured at another. Every SPRT below records the limit it was run at, and a
baseline that gets accepted at 50k becomes a 50k baseline.

| file | what it is | measured at | commit |
| --- | --- | --- | --- |
| engine_baseline_150k | hand-written evaluation, no king-safety term | 150,000 nodes/move | eaf3f98 (master) |
| engine_king_safety_stage1_150k | plus king safety stage one (open/semi-open files beside the king, enemy pawns in the 3x4 zone, tapered, weight -10) | 150,000 nodes/move | f8b02e0 (branch king-safety) |

Rebuild either with `make` after checking out the commit; the binaries here are
the exact files the matches used.

## Quick check, king safety stage one, 150,000 nodes a move

1000 games, baseline vs stage one, book 2moves_v1 first 500 openings, both
colours. 272 wins, 455 draws, 273 losses for the new build, score 49.95%,
Elo -0.3 with a 1-sigma of 11.0 and a 95% interval of [-21.9, +21.2].
Draw rate 45.5%, mean 111.4 plies. No capped games, no timeouts, no illegal
moves. Record in tools/results/kingsafety_quickcheck_1000games_150k.jsonl.
This is a 150k-node result and must not be compared with anything measured at
another node limit.

## SPRT(0,10), king safety stage one, 150,000 nodes a move: accept H0

Formal decision on the same two binaries as above, 150,000 nodes a move, alpha = beta = 0.05,
bounds -2.944 / +2.944, H0 Elo 0.0, H1 Elo +10.0, book 2moves_v1, every opening from both colours.
The 1000 quick-check games were replayed into the same record and the run continued from there.

3779 games: 1069 wins, 1637 draws, 1073 losses for the new build, score 49.95%, Elo -0.4 with a
1-sigma of 5.7 (95% about +/-11.2), draw rate 43.3%, mean 112.0 plies, 2142 decided games all
checkmates, no capped games. LLR closed at -2.96 and the SPRT accepted H0.

The stage-one king safety feature, as implemented, does not measurably improve strength at
150,000 nodes a move. That is a statement about this implementation and this node limit, not about
king safety in general.

LLR along the way, cumulative: -0.08 after 500 games, +0.19 after 1000, -1.36 after 1200,
-1.24 after 1500, -1.01 after 2000, -1.17 after 2500, -1.90 after 3000, -2.14 after 3500,
-2.96 at 3779.

Record in tools/results/kingsafety_sprt010_150k.jsonl, log beside it. Nothing is merged: master is
still the baseline at eaf3f98.

Note on the quick-check record above: its wall time was never recorded, and the log committed with
it was in fact the 184-game SPRT(0,5) run, now kept as kingsafety_sprt05_184games_150k.log. The
numbers that came from that log, 442 games an hour and 8.15 s a game, belong to the 184-game run and
not to the 1000-game record. Measured in-game speed is 1.42M nodes/s, 92.4k nodes a move on average,
0.066 s a ply.
