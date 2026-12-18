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
