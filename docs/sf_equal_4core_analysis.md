# Our engine against full-strength Stockfish at equal resources, 25 December

Engine: the depth-5 net, our strongest measured (net md5
874a713d95eceb3dacd93e69637635ca, engine md5 f61bdbee4c7d4dcfdbdf5e83e29bccd5).
Stockfish 19, full strength (Skill Level 20, no strength limiting).

Protocol, identical for both engines: 0.1 s a move, 128 MB hash, 1 thread,
100 games over 50 openings from both colours, four games at a time on the four
vCPU a Kaggle CPU session has. Every position judged separately by Stockfish at
depth 14, never by the playing engines' own output: 8,471 positions in match A.

## Result

| match | games | W-D-L | score | score 95 percent | modeled Elo for us | Elo 95 percent |
|---|---|---|---|---|---|---|
| A, equal, 1 thread each | 100 | 0-2-98 | 1.00% | 0.18 to 5.45% | -798 | -1101 to -496 |
| B, Stockfish 4 threads vs our 1 | 100 | 0-1-99 | 0.50% | 0.05 to 4.61% | -920 | -1313 to -526 |

Both Elo figures are modeled from the score, not measured, and both carry the
time control above. At 1.00 percent with no wins in 100 games, the interval is
the honest statement: anything from 0.2 to 5.5 percent is consistent with this
result.

## There is no 4v4 to run

Our engine has no Threads option and no threading code: its UCI options are
Hash, SearchType, Eval, MultiPV, OwnBook and BookFile, and src has no pthread or
std::thread. Stockfish on 4 threads against our 1 is therefore a diagnostic,
not an equal match, and it is labelled that way above. Equal-and-maximal today
is 1 thread each, which is match A. A 4v4 comparison needs an SMP search in our
engine first.

## Collapses, ranked for action (match A)

481 collapses in 100 games: 4.8 per game, every game, median drop 305 cp.

| cause | count | share | opening | middlegame | endgame |
|---|---|---|---|---|---|
| king safety | 161 | 33.5% | 3 | 63 | 95 |
| material | 155 | 32.2% | 29 | 85 | 41 |
| unclassified | 89 | 18.5% | 14 | 33 | 42 |
| tactical miss | 68 | 14.1% | 11 | 35 | 22 |
| piece trapped | 4 | 0.8% | 3 | 1 | 0 |
| pawn structure break | 4 | 0.8% | 1 | 2 | 1 |

| cause | 1-10 | 11-20 | 21-30 | 31-40 | 41-60 | 61+ |
|---|---|---|---|---|---|---|
| king safety | 2 | 14 | 25 | 50 | 68 | 2 |
| material | 17 | 33 | 33 | 37 | 34 | 1 |
| unclassified | 10 | 18 | 10 | 16 | 34 | 1 |
| tactical miss | 6 | 22 | 4 | 19 | 16 | 1 |

The detailed rule that fired most often, across all causes, is worth reading on
its own:

| detail | count | share of all collapses |
|---|---|---|
| the reply brings an attacker next to the king | 113 | 23.5% |
| no rule matched | 89 | 18.5% |
| the piece just moved was captured | 57 | 11.9% |
| the reply gives check | 48 | 10.0% |
| lost 1 point of material | 43 | 8.9% |
| 1 undefended piece attacked after the reply | 37 | 7.7% |
| lost 3 points of material | 33 | 6.9% |
| lost 5 points of material | 16 | 3.3% |

Read together, the two largest blocks are one shape: our move does not answer
what the opponent does next to our king or to the piece we just moved. 113 king
safety collapses are a reply that puts an attacker beside our king, and 57
material collapses are the piece we just moved being captured, with 92 more
being small-to-large material losses (1, 3 and 5 points). The tactical misses
are concentrated early, at moves 11-20, and king safety peaks at moves 31-60.

The action this points at, in order: first, that our search does not see the
immediate reply that wins material or reaches the king, which is a search and
quiescence problem rather than an eval-term problem; second, king safety in the
middle game, where 113 of 481 collapses live; third, the 18.5 percent the
classifier cannot name, which is a gap in the measurement, not in the engine.

## What the extra Stockfish threads changed (B against A)

- score 1.00 percent to 0.50 percent, modeled -798 to -920 Elo
- games shorter: mean 84.7 plies to 80.3
- collapses per game essentially unchanged: 4.81 to 4.75
- median drop smaller: 305 cp to 279 cp
- failures move earlier: collapses at moves 41-60 fall from 152 to 91, at 31-40
  they rise from 123 to 144, at 21-30 from 73 to 98, at 1-10 from 38 to 49
- cause mix barely moves: king safety 161 to 153, material 155 to 153, tactical
  miss 68 to 67, unclassified 89 to 93

So more Stockfish threads do not change what goes wrong. They change how fast
it is punished: the same failures, slightly earlier and slightly smaller, in
shorter games. That is what "Stockfish scales with cores and we do not" looks
like at this granularity.

## Against the 20:40 baseline, and the confound

The 20:40 baseline ran the same protocol with a different net
(net_plain84, engine md5 798d18f4b602320b8e102ffd8a040f5f): 0-2-98, 1.00
percent, 467 collapses, median drop 353 cp, king safety 177, material 148,
tactical miss 53, opening-phase 45.

The score is identical and cannot separate the two nets: 100 games against full
Stockfish sits on the floor for both, so an engine-to-engine difference of the
size we measured between these nets (about +80 modeled Elo, from the depth-5
match) is invisible here. What did move: the depth-5 net's collapses come
earlier (moves 31-40: 123 against 87), are smaller (median 305 against 353), and
carry more tactical misses (68 against 53) and more opening-phase collapses
(61 against 45). That is consistent with a better evaluation that still loses
contact with tactics, but this run cannot separate that from noise in a
classifier whose rules are ours.

## What this cannot establish

The score is at the floor of what 100 games can measure, so it ranks nothing
between our own nets and says nothing about the size of the gap beyond "very
large". The collapse categories come from our own rules; 18.5 percent of
collapses fit none of them. Every Elo here is modeled from a match score at one
time control and one thread count.

Record: tools/results/sf_equal_d5_100_* and sf_equal_d5_vs_sf4_100_*, plus
sf_equal_d5_blunders_train.txt (481 labelled positions, the format the trainer
reads) and sf_equal_d5_vs_sf4_blunders_train.txt (475).
Kernel: theli6ero/chess-sf-equal-4core-analysis.
