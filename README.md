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

## Search (milestone 2)
Two searches behind one UCI front end, selected with `setoption name SearchType value <alpha-beta|mcts>`,
or start the binary as `./engine mcts`.

  src/search.c   alpha-beta: iterative deepening, PVS, TT, move ordering (TT move, MVV-LVA,
                 killers, history), quiescence, null-move pruning, LMR, draw detection.
  src/eval.c     hand-written evaluation (material, PSTs, mobility, pawn structure, king safety).
  src/tt.c       16-byte entries, 16 MB default, UCI option Hash.
  src/mcts.c     PUCT with a pluggable evaluator hook (value in [-1,1] + move priors).

Limits: `go nodes N` is primary; `go movetime` / `go wtime btime winc binc` secondary;
`go depth`, `go infinite` (capped) also accepted.

## Measurement
  tools/match.py   <nodes> <maxply> <out.json> [openLo openHi]   ours vs Stockfish
  tools/abmcts.py  <nodes> <maxply> <out.json>                   alpha-beta vs mcts
Both need python-chess and use the same opening set, colours swapped.

## Measured on this 1-core container
  alpha-beta: 1.0-1.1M nodes/sec, depth 12 in 1 s from startpos (seldepth 24)
  mcts:       3.6M simulations/sec, tree depth 7 in 1 s
  vs Stockfish 19 full strength, 30k nodes/move, 16 games: 0 wins, 15 losses, 1 unfinished
  alpha-beta vs mcts, 20k nodes: 16-0; at 0.05 s/move: 16-0
