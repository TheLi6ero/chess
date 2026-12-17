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

## SPRT harness (tools/sprt.py)

Engine-against-engine testing with a sequential probability ratio test, built
for one core.

    ./tools/sprt.py --a ./engine --b ./engine_new \
        --book tools/book/2moves_v1.epd --nodes 150000 \
        --elo0 0 --elo1 5 --max-games 6000 --out tools/results/sprt_1.jsonl

What it does:

- Both engines are UCI, one process each per game (fresh processes, so a clean
  transposition table every game), same Hash, the hand-written evaluation, the
  network off.
- One shared opening book, shuffled with a fixed seed. Every opening is played
  twice, once with each engine as white.
- The same budget for both sides: `--nodes N` per move for reproducible runs, or
  `--tc 0.5+0.005` for a clock. With a clock the harness keeps both clocks and
  charges each engine its own reported think time, not the harness overhead.
- Results are appended to the `--out` file one JSON line per game, so a run
  killed mid-way resumes where it stopped.
- Illegal moves, engine errors and timeouts are printed loudly and recorded in
  the jsonl rather than being scored silently.
- SPRT: LLR = (e1 - e0) * (S - n*(e0+e1)/2) / var, with var the empirical
  variance of the per-game score and bounds ln((1-beta)/alpha) = +2.94 and
  ln(beta/(1-alpha)) = -2.94 at alpha = beta = 0.05. It prints the running LLR,
  the Elo estimate with an error bar, and the decision, and stops on a bound.
  `--no-sprt` plays a fixed number of games and reports score only, which is
  what the A-vs-A bias check uses.

### The book

`tools/book/2moves_v1.epd` is 40,457 openings from the official Stockfish books
repository (github.com/official-stockfish/books), which is CC0-1.0. Every line
is a position after four plies, white to move.

### Bias check before trusting any result

Run the same binary against itself and confirm the score comes out near 50%
with the LLR hovering at zero:

    ./tools/sprt.py --a ./engine --b ./engine --tc 0.5+0.005 \
        --book-limit 100 --max-games 200 --no-sprt --out tools/results/aa.jsonl

If A-vs-A is biased, the harness is wrong and no other measurement means
anything.

### Measured on this machine (1 core, Xeon, 2 GB)

- 1.46M nodes/second at 150,000 nodes per move, averaged over ten positions
  (about 73 ms per move).
- A 150k-node game averages about 52 moves, so roughly 7.8M nodes and about
  6 seconds a game: around 600 games per hour.
- At `--tc 0.5+0.005` the engine allocates clock/30 per move, so it thinks about
  21 ms a move and games take about 2.3 s: around 1,500 games per hour. That is
  a harness check, not a strength measurement.
