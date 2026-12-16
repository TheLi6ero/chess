# Baseline chess engine (C)

Milestone 1: legal move generation verified against the standard perft
positions, plus a UCI-playable binary. No search, no evaluation.

## Build
    make            # gcc -O2, produces ./engine

## Run
    ./engine                     # UCI loop on stdin/stdout
    ./engine perft               # full perft suite (all six positions)
    ./engine perft kiwipete      # one position
    ./engine fenperft "<fen>" 4  # nodes and time for one FEN/depth
    ./engine divide "<fen>" 2    # per-root-move node counts
    ./engine dbg "<fen>" e2e4    # position + pseudo-legal move list after a move

## Files
    src/chess.h     types, move encoding, prototypes
    src/board.c     FEN parsing, attack detection, make/unmake, move parsing
    src/movegen.c   pseudo-legal generation, legal filter, perft
    src/main.c      perft suite driver and UCI loop

## UCI
Supported: uci, isready, ucinewgame, position (startpos|fen, with moves),
go (depth ignored; returns the first legal move), perft N, d, quit.
