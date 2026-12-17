# Chess engine (C)

A UCI chess engine written from scratch in C: legal move generation verified
against the standard perft positions, alpha-beta search, a hand-written
evaluation, an MCTS/PUCT search option, and a small neural network evaluation.

## Build

    make                # gcc -O3 -std=gnu11 -Wall -Wextra, produces ./engine

Only dependency is libm. There are no external libraries.

## Run

    ./engine                          # UCI loop on stdin/stdout
    ./engine mcts                     # same, but search type MCTS/PUCT
    ./engine nnue                     # same, but evaluate with the network
    ./engine weights FILE             # load tuned evaluation weights from FILE
    ./engine perft                    # full perft suite, all six positions
    ./engine perft kiwipete           # one position
    ./engine fenperft "<fen>" 4       # nodes and time for one FEN/depth
    ./engine divide "<fen>" 2         # per-root-move node counts
    ./engine dbg "<fen>" e2e4         # position plus legal move list after a move
    ./engine benchnnue "<fen>" 20000  # nanoseconds per evaluation, hand vs net
    ./engine dumpfeatures "<fen>"     # evaluation features and weights
    ./engine relabel / labelq / labelsearch   # data generation helpers

UCI options: Hash (MB), SearchType (alpha-beta | mcts), Eval (handcrafted |
nnue), MultiPV (1-8).

## Files

    src/chess.h     types, move encoding, prototypes
    src/board.c     FEN parsing, attack detection, make/unmake, move parsing
    src/movegen.c   pseudo-legal generation, legal filter, perft
    src/hash.c      Zobrist keys
    src/tt.c        transposition table
    src/eval.c      the hand-written evaluation (see below)
    src/search.c    alpha-beta: iterative deepening, TT, move ordering, quiescence
    src/mcts.c      MCTS/PUCT alternative search
    src/nnue.c      network inference
    src/nnue_weights.h  the shipped 768-64-64 network (53,312 parameters)
    src/main.c      UCI loop, modes above

## The hand-written evaluation (src/eval.c)

A linear model over named features, so the weights can be tuned Texel-style
without touching the feature set. Piece values are VAL = {0, 100, 320, 330,
500, 900, 0} for pawn through king. Terms: piece-square tables for every piece,
a separate endgame king table, mobility for knight, bishop, rook and queen,
passed, doubled and isolated pawns, bishop pair, rook on an open file, pawn
shield in front of the king, tempo, and a tapered midgame-to-endgame blend
normalised by the non-pawn material on the board. The loader at the end of the
file lets alternate weights be loaded at runtime.

## Verified

- Perft: all six standard positions, 30 depths, zero mismatches, about 18M
  nodes/second.
- Alpha-beta: about 1.1-1.5M nodes/second, depth 12 in one second from the
  start position.
- MCTS/PUCT: about 3.5M simulations/second.

## Matches against Stockfish 19

Conditions: one thread each, 16 MB hash, 0.5 seconds per move with no
increment, five openings played from both colours, 200-ply cap. Records are in
data/matches/ as one JSON line per game, with opening, colour, result, plies,
capped flag, our mean and max depth, material every ten plies and the final FEN.

| Opponent                        | Score            |
|---------------------------------|------------------|
| Skill 3 (limiting on)           | 16-0, 100%       |
| Skill 6                         | 10-0, 100%       |
| Skill 10                        | 10-0, 100%       |
| Skill 15                        | 9-1, 95%         |
| Skill 19                        | 10-0, 100%       |
| Full strength, limiting off     | 0-10, 0%         |

The skill levels are deliberately weakened settings: they cap search depth and
pick weaker moves on purpose, so beating them says little. Full strength is the
real opponent and we lose every game, mostly by getting mated in the middlegame.

## Data and notes

- data/README.md: label experiments and the one-ply label-alignment bug.
- data/SF_RUN_STATE.md: the Stockfish-labelled position set, its exact format
  and how to resume generating it.
- data/matches/: match records, match_runner.py is the runner used for them.
- data/sf_tools/: the position generation and scoring pipeline.
- Large data files (selfplay positions, label sets, network weight blobs) are
  not part of this package; they are regenerable with the scripts above.
