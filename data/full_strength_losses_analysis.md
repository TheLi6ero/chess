# What actually goes wrong against full-strength Stockfish

Ten games, baseline engine (`tools/engine_baseline`, master eaf3f98) against Stockfish with
`UCI_LimitStrength` off and Skill 20, Threads 1, Hash 16, 0.4 s a move, five openings played with
both colours. The original match records held no move lists, so the games were replayed under the
same conditions and all ten were lost again (0-10), reproducing the match. PGNs in `data/pgn/`.

## Method

Every one of our 365 moves was scored: the position before it with Stockfish MultiPV 3 at depth 28
or 5 million nodes, whichever came first, and the position after our move with the same limit.
239 positions got the full treatment; 126 were already worse than -1.5 at depth 14 and are recorded
as already lost, outside the distribution.

Definitions used, as specified: a blunder is a move where the position before it was at least -1.0
and the move drops it by at least 2.0; anything already worse than -2.0 before the move is excluded;
a blunder counts as converted only if the opponent actually played Stockfish's punishing move; the
class comes from the principal variation, with king safety taking precedence over tactical.

## Result: one converted blunder, none missed

Across the ten games there is exactly 1 converted blunder and 0 missed ones.

**Game 1, our colour white, move 6.** Position `r1bqkb1r/p4ppp/2p5/n2np1N1/8/3B4/PPPP1PPP/RNBQK2R w KQkq - 2 9`.
We played **Nxh7**; Stockfish's choice was **Nf3**.
Eval +0.32 -> -3.78, a drop of 4.10. Phase: opening, material balance +1.
Stockfish answered **Nf4** and converted.
Punishing line after our move: Nf4 Be4 Rxh7 d4 f5 Bxf4 exf4 Bd3.
Class from the punishing line: **tactical**, {'checks': 0, 'kingzone': 0, 'kingmoved': 0, 'material_loss': 2}.
Class from the better-move line (Nf3 Bd6 O-O Nf4 Re1 Nxd3 cxd3 O-O): **king safety**.

## The losses are not sudden collapses: they are drift from the opening

| game | our colour | first eval <= -2.0 | phase there | material then | eval at move 10 | eval at move 15 | plies |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | white | move 8 | opening | +0 | -5.35 | -6.06 | 54 |
| 0 | black | move 9 | opening | +0 | -7.06 | -9.49 | 49 |
| 1 | white | move 7 | opening | +2 | -9.18 | -9.59 | 57 |
| 1 | black | move 13 | opening | +0 | -0.88 | -2.94 | 118 |
| 2 | white | move 16 | middlegame | +1 | -0.01 | -1.70 | 98 |
| 2 | black | move 9 | opening | +2 | -5.17 | -99.70 | 35 |
| 3 | white | move 14 | opening | +0 | -1.73 | -3.52 | 78 |
| 3 | black | move 9 | opening | +0 | -2.52 | -6.49 | 81 |
| 4 | white | move 12 | opening | +5 | -0.39 | -3.90 | 84 |
| 4 | black | move 11 | opening | +0 | -1.99 | -5.23 | 81 |

Median eval at move 10 is -2.25, at move 15 -5.23. All ten games are already worse than -2.0 by move 16,
and nine of the ten cross -2.0 while the position is still in the opening phase by remaining material.

## Drift episodes (merged, per game)

- Game 0 black: moves 9-17 -5.71 -> -12.00 (6.29)
- Game 0 white: moves 1-6 +0.26 -> -2.57 (2.83)
- Game 1 black: moves 1-14 -0.36 -> -2.93 (2.57); moves 16-44 -3.60 -> -8.26 (4.66)
- Game 1 white: no drift episode
- Game 2 black: no drift episode
- Game 2 white: moves 1-18 +0.84 -> -4.81 (5.65)
- Game 3 black: moves 1-9 -0.03 -> -2.62 (2.59); moves 14-28 -6.31 -> -14.34 (8.03)
- Game 3 white: moves 1-15 +0.36 -> -4.42 (4.78)
- Game 4 black: moves 1-18 -0.02 -> -6.78 (6.76); moves 20-28 -9.83 -> -14.25 (4.42); moves 31-35 -20.59 -> -99.30 (78.71)
- Game 4 white: moves 1-15 +0.18 -> -4.59 (4.77)

## What this points at

One blunder in ten games means the losses are not a blunder problem. The engine is outplayed
gradually from the opening: median about -2.3 by move 10 and -5.2 by move 15 without a single
two-pawn collapse. Ten games is hypothesis generation, not proof, and what this distribution points
at is baseline positional quality in the opening, not another king-safety term. The confirmation
would be a 500-game quick check of whatever single change that suggests.

Caveats: 126 of the 365 positions are recorded from the depth-14 scan because they were already
lost, so the drift trace mixes depth-14 and depth-28 evals; the crossing move numbers come from the
deep evals where they exist. A single blunder cannot be a distribution, so the class distribution is
one data point and nothing more.
