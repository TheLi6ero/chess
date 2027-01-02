# Where the nanoseconds in a node go

Profile only. Nothing in the engine was changed on the strength of it.

## How it was measured

Two direct measurements multiplied together, with no inference between them.

1. **Cost of one call of each primitive**, timed in isolation over the same eight
   positions the scaling bench uses, 20,000 iterations each, on the build that
   runs the trained net.
2. **Calls per node**, from counters placed inside the primitives themselves
   (`gen_moves`, `make_move`, `score_moves`, `sort_moves`, `tt_store`, `see`,
   `in_check`, `evaluate_nnue`) so every call site counts, over a real 0.3 s
   search on a middlegame, an opening and a tactical position.

One trap worth recording: `make_move` only updates the NNUE accumulator when the
evaluation is switched on, so a bench with the evaluation off measures a 9.5 ns
move while the search is making a 74.7 ns one. The bench now runs with the
evaluation on and syncs the accumulator first.

Kaggle CPU, one thread, trained net, `theli6ero/chess-profile`.

## Middlegame, 1,359 ns per node

| component | calls/node | ns per call | ns per node | share |
| --- | --- | --- | --- | --- |
| evaluation | 0.901 | 507.4 | 457.2 | 33.6% |
| make and unmake | 1.459 | 118.2 | 172.5 | 12.7% |
| in_check | 2.860 | 46.2 | 132.1 | 9.7% |
| move generation | 0.466 | 282.8 | 131.8 | 9.7% |
| move ordering | 0.167 | 183.7 | 30.7 | 2.3% |
| transposition probe | 1.000 | 8.5 | 8.5 | 0.6% |
| transposition store | 0.167 | 23.2 | 3.9 | 0.3% |
| **accounted** | | | **936.6** | **68.9%** |
| **not accounted for by any of them** | | | **422.7** | **31.1%** |

## Tactical position, 1,619 ns per node

| component | ns per node | share |
| --- | --- | --- |
| evaluation | 433.5 | 26.8% |
| make and unmake | 291.0 | 18.0% |
| in_check | 178.1 | 11.0% |
| move generation | 116.8 | 7.2% |
| move ordering | 32.0 | 2.0% |
| transposition probe | 8.5 | 0.5% |
| transposition store | 4.0 | 0.2% |
| **accounted** | **1,064.0** | **65.7%** |
| **not accounted for** | **554.7** | **34.3%** |

## What the unaccounted third is, and is not

Two things sit in it, and only one of them is the node's own logic.

- **Cache.** The isolated benches run against a warm, small working set, while a
  real search probes a 128 MB table and walks a deep stack. The same call costs
  more inside the search than inside the bench, and that difference lands in the
  residual. So the shares above are lower bounds for the primitives, and the
  residual is an upper bound on the node's own control flow.
- **The parts no primitive covers:** the repetition check, the futility and
  late-move-reduction decisions, the move loop itself, and the null-move
  bookkeeping. These were not measured separately and no split inside the
  residual is claimed.

## The two largest shares that are not the evaluation

1. **in_check, 46.2 ns a call, 2.86 calls a node, 132 ns, 9.7 percent.** It is
   computed about three times per node, and the answer at a given ply does not
   change while that ply is searched. Computing it once per node and passing it
   down would remove most of it: up to about nine percent of node time, and a
   contained change.
2. **Move generation, 282.8 ns a call**, and the quiescence search generates
   every move and then discards the quiet ones. A capture-only generator for
   quiescence cuts the cost where it is paid most, since a good part of the
   0.466 generation calls a node are quiescence nodes that keep only captures.

Make and unmake at 12.7 percent is dominated by the NNUE accumulator update and
is not cheap to move. The evaluation at 33.6 percent is the int8 target.

## One number for the int8 step

The evaluation is 33.6 percent of a node and the dense layer is 93 percent of the
evaluation, so a perfect int8 rewrite of that layer removes at most about 16
percent of node time.

## Tooling added

- `components <iters>`: ns per call for generation, make and unmake, ordering,
  table probe and store, SEE and in_check, over the eight bench positions, with
  the evaluation on.
- `profc <fen> <ms>`: one real search, then every counter and the calls per node.
- Profile counters inside the primitives, so no call site can be missed.

## The 865 ns, attributed (29 December)

The earlier split left 865 ns of a 1302 ns node unattributed. It is now
attributed, and the first thing to record is that the machine changed: the same
build and the same harness on this box read 580 ns per node over the same eight
positions (597 through utilbench, 569 through smpbench, 580 through profc), so
this machine is about 2.2 times faster than the one the 1302 came from. The
percentages below transfer; the absolute nanoseconds do not.

Hardware: AMD EPYC 9755, one core available, L2 1 MiB, L3 32 MiB, gcc -O3 with
the shipped flags and the shipped net compiled in, single thread.

### By component

From a real search, one middlegame position, 3.1 seconds, depth 16, 4,153,383
nodes, hash 128 MB, sampled with gprof on the same build:

    eval proper (nn_layer2 + evaluate_nnue + nn_full)   35.2 %
    NNUE accumulator (nnue_push + nnue_pop)             12.6 %
    move ordering (sort_moves + score_moves)            14.1 %
    move generation (gen_moves + add_pawn_move)         12.2 %
    attack detection (square_attacked + in_check)        8.8 %
    transposition table probe                            7.9 %
    transposition table store                            1.1 %
    make and unmake, excluding the accumulator           3.3 %
    search control (quiesce + negamax frames)            4.8 %

Nothing is left over. Two corrections to the old picture follow from it. The
NNUE work in total, evaluation plus the incremental accumulator, is 47.8 percent
of the node, and the accumulator was previously invisible because it is charged
to make and unmake. And the evaluation is 35 percent because it is expensive per
call, not because it is called often.

### The table probe is a cache effect

Hit rate 34.5 percent on average across six positions, ranging 23.5 to 41.3, at
one probe per internal node. Cost per probe in a real search is 189 ns; cost per
probe in the primitive benchmark is 4.3 ns. The gap is the cache: the benchmark
probes a small hot table with sequential keys, the search probes 128 MB against
a 32 MB L3. The old accounting used the benchmark number, which is why a
component worth 8 percent of the node looked like noise.

### Evaluation calls per node, reconciled

An earlier note put the evaluation at 1.85 calls per node, from gprof's call
column divided by the info line's node count. That was wrong. A counter inside
the evaluation reads 0.885 calls per total node (range 0.883 to 0.946), and
3.66 to 3.73 per internal node, with internal nodes 24 to 27 percent of all
nodes. On the same -pg binary the internal counter reads 0.885 while gprof's
column reports 1.85, so the column over-counts by a factor of about 2.1 here and
cannot be used for ratios. The share follows: 0.885 x 226 ns = 200 ns of 580,
which is 34.5 percent, matching gprof's 35.2 percent.

The high per-internal-node figure is not duplication. Each internal node spawns
about 2.7 quiescence children, and each of those evaluates once for its
stand-pat.

A within-node evaluation cache was considered and measured rather than argued:
the same position, key for key, evaluated twice at the same ply happens on 2.1
percent of evaluations (range 0.4 to 5.5), about 4 ns of a 580 ns node. The
engine already evaluates below once per node, so a cache has nothing to remove.

### What move ordering actually does

A full insertion sort at every node, in four places, with no staging anywhere:
the main search on the complete generated list, quiescence on a capture-only
list, and the root on every iteration plus a re-sort of the previous iteration's
persisted list.

Counters over four positions at 400 ms: 0.41 sorts per total node, about 1.9 per
internal node, mean list length 17.8 moves (17.3 to 22.6), and 58 to 63 percent
of all sorts are the quiescence capture lists. Ordering is 13.5 percent of the
node: score_moves 72 ns once per internal node, sort_moves 149 ns on the 0.41
sorts.

The scores are ordered by construction: table move 1<<24, captures 1<<21 plus
MVV-LVA, promotions, killers 1<<20 and 1<<20-1, countermove 1<<20-2, quiets by
history. So both killers rank below every capture, and a top-K cut at a node
with K or more captures drops them, while the table move is safe.

A pick-best selection with the same comparator produces exactly the same move
order as the full sort, so node counts cannot change; only a K-limited list can
change the tree.

## Register blocking in the dense layer (29 December)

`nn_layer2` was already AVX2 before this change: the inner loop issued one
`vpmaddwd` per 16 int16 activations, and at 198.9 ns a call on this machine the
kernel was sitting at the two-loads-per-cycle issue limit, one weight load and
one activation load per 16 MACs. The activations were also copied to a stack
buffer at entry and re-read from it once per output column, sixteen times over.

The blocked form processes four output columns per pass, so one activation load
serves four columns: five loads per 64 MACs instead of eight. The accumulation
order per column is unchanged, which makes the result bit identical rather than
merely close.

    layer2 per call        198.9 ns  ->   91.0 ns   (2.19x)
    evaluation per call    220.0 ns  ->  102.5 ns   (2.15x)
    search, movetime 500   1,480,931 nps -> 1,764,326 nps   (+19.1 percent)

Bit identical check: 20,000 depth-14 validation positions and 20,000 depth-5
validation positions, scoring through the engine's own integer evaluation, every
value equal between the blocked build and the unblocked one. Two of the six
timing positions also reached one ply deeper in the same 500 ms.

The unblocked path is kept behind `-DNN_LAYER2_BLOCK4_OFF`. The four-column
width is a register-pressure limit rather than a tuning choice: four int32
accumulators, one activation vector and four weight vectors use nine of the
sixteen ymm registers, and the full sixteen columns do not fit.

What this does not say: nothing here measures strength. The +19.1 percent is
speed at a fixed wall clock, and whether it is worth Elo is the match's question.

## The register-blocking match (29 December)

2,000 games, 0.1 s a move, two threads a side, slice 2 openings, blocked
against unblocked, both built from the same source and the same net (md5
`874a713d95eceb3dacd93e69637635ca`) and differing only by
`-DNN_LAYER2_BLOCK4_OFF`.

    shard 0   400 games   +99 =235  -66
    shard 1   400 games   +97 =232  -71
    shard 2   400 games   +86 =253  -61
    shard 3   400 games   +96 =229  -75
    shard 4   400 games   +95 =231  -74
    total   2,000 games  +473 =1180 -347

Score 0.5315 for the blocked build. Modeled Elo +21.9, 1 sigma 7.8, 95 percent
interval +6.7 to +37.2. LLR at H0 zero against H1 ten is +2.81, short of the
2.944 bound, so the SPRT did not stop and this is the full 2,000 games rather
than a stopping point.

The draw rate is 59 percent, which is what two builds that differ only in speed
should produce at this time control: the difference shows up as a small edge in
positions that stay balanced, not as decisive wins.

**Reading it against the threshold.** The point estimate clears the +10 bar and
the interval does not: its lower bound is +6.7. So by the rule set before the
run, this is not accepted. The honest statement is that the change measures
positive and is consistent with the +15 to +17 that 19.1 percent speed models
at, but 2,000 games at a 59 percent draw rate are not enough to place the lower
bound above +10. About 4,000 games would halve the standard error and put the
lower bound near +11 if the point estimate holds.

Nodes and depth per move were not recorded per game in this run, so the fixed
clock speed measurement stands as the speed evidence: 1,480,931 to 1,764,326
nps at movetime 500, +19.1 percent, with two of six positions reaching one ply
deeper.

## Eight columns: measured, below the bar, not adopted (30 December)

Same method as the four-column reading: `go movetime 500` over six positions,
four-column build against eight-column build, both from the same source.

    pos      4-column nps   8-column nps   ratio
    0         1,967,925      2,005,622     1.019
    1         2,011,293      2,008,068     0.998
    2         2,297,984      2,404,444     1.046
    3         1,986,596      1,944,943     0.979
    4         2,378,207      2,427,287     1.021
    5         1,575,939      1,624,074     1.031
    mean      2,036,324      2,069,073     +1.61 percent

The kernel itself goes 87.5 to 84.2 ns a call, 3.8 percent, and the evaluation
100.8 to 92.9 ns, 7.8 percent, but at the node level that is 1.6 percent, well
under the 5 percent bar set before the measurement. No register spill: zero
stores of a ymm register to the stack in either build's `nn_layer2`, so the
limit is not the sixteen registers but the load issue rate, which four columns
already reaches.

One caution about the absolute numbers: the four-column build reads 2,036,324
nps here against 1,764,326 in the acceptance measurement a day earlier, on the
same build and the same positions. The machine this runs on is not stable across
sessions, so the ratio between two builds measured back to back is the evidence
and the absolute figure is not.

The eight-column path stays behind `-DNN_LAYER2_BLOCK8`, off.

## Move generation: the state of the code (30 December)

Read, not changed.

- **Representation: mailbox.** `Position` holds `int board[64]`, the two king
  squares and the Zobrist key. There are no bitboards anywhere in the engine,
  so any attack-table or magic-bitboard plan is a rewrite of move generation and
  the evaluation's feature extraction, not a local change.
- **Generation: one full list, no staging.** `gen_moves` scans all 64 squares
  and emits every pseudo-legal move into one list. Quiescence does not call a
  capture generator; it calls `gen_moves` and filters the captures out
  afterwards, which is why generation is charged to quiescence nodes as well.
- **Legality: lazy.** Generation is pseudo-legal. Legality is tested after
  `make_move`, by asking whether the mover's own king is in check, and the move
  is unmade if it is.

## The table prefetch: measured, no gain (30 December)

`tt_prefetch` asks for the child's table line right after `make_move`, so the
legality check and the recursion setup happen while the line is arriving. It is
behind `-DTT_PREFETCH` and changes nothing logically, so the tree and the
evaluation are untouched by construction.

Within-session, `go movetime` over six positions, base against prefetch:

    first run      mean ratio 1.0133   (+1.33 percent)
    repeat 1       mean ratio 0.9933
    repeat 2       mean ratio 0.9868
    repeat 3       mean ratio 0.9956

The first run was noise. Three repeats put the change between 0.4 and 1.3
percent *slower*, so the prefetch does not help: the probe is at node entry, and
the line for a child is usually already resident because a sibling search just
wrote it.

The methodological point is worth keeping: a single within-session comparison at
the ±1.5 percent scale is not a measurement, it is a draw from the noise. The
+19.1 percent of the register blocking and the +1.61 percent of the eight-column
reading were both large enough or repeated enough to be real; this one was not.

## Capture-only generation for quiescence (30 December)

`gen_tactical` walks the board in exactly the order `gen_moves` does and emits
only captures and promotions, so quiescence no longer generates about thirty
quiet moves per node and throws them away. Behind `-DCAPGEN`, off by default.

**The tree is identical**, checked three ways before any timing:

- A direct comparison over 3,000 positions from the depth-14 validation set:
  the filtered `gen_moves` list and the `gen_tactical` list agree on the count
  and on every move's from, to, promotion and flags, in order. 6,228 tactical
  moves compared, zero mismatches.
- Perft 5: 4,865,609 nodes on both builds.
- Fixed depth 10 over the ten gate positions: 6,516,920 nodes on both builds,
  ratio 1.0000 on every position.

**Speed**, four alternating trials of `go movetime 400` over six positions,
base against capture-only, each trial a fresh pair:

    trial 0   ratio 1.0139
    trial 1   ratio 1.0098
    trial 2   ratio 1.0077
    trial 3   ratio 1.0239
    mean 1.0138, spread 1.0077 to 1.0239, standard deviation 0.0062

So 1.4 percent, consistently positive across all four trials, and small. The
reason it is small is the representation: the generator still scans all 64
squares and every ray for every slider, so the saving is the list writes and the
caller's loop over the quiet moves, not the traversal. A capture-only generator
over bitboards is where the rest of it lives.

## Capture-only generation is the default (30 December)

The generator is now the default path; `-DCAPGEN_OFF` restores
generate-then-filter for a comparison. The identity evidence is unchanged and
still the reason no match was run: sequence-exact over 3,000 positions, perft 5
at 4,865,609 nodes on both builds, and fixed depth 10 over the ten gate
positions at 6,516,920 on both. The speed is +1.38 percent, four alternating
trials all positive.

An identical tree cannot change strength, so there is nothing for a match to
measure. It is free speed and it ships.

## Transposition table size (30 December)

The table is 128 MB against a 32 MB L3, so the size was measured rather than
assumed. Fixed depth 11 over six positions, three sweeps with the order
alternated inside one session, because absolute nps does not carry across
sessions:

    size    nodes at depth 11   time ratio vs 128 MB
    128 MB  10,262,537          1.0000
     64 MB  10,387,832 (+1.2%)  0.9753  (0.9808, 0.9771, 0.9679, sd 0.0067)
     32 MB  10,895,254 (+6.2%)  1.0172  (1.0278, 1.0140, 1.0096, sd 0.0095)

Absolute time for the six positions at depth 11: 128 MB 4,741 / 4,769 / 4,792
ms, 64 MB 4,650 / 4,660 / 4,638 ms, 32 MB 4,873 / 4,836 / 4,838 ms.

Two things this says. The smaller table is genuinely faster per node, which
shows up as nps rising as the table shrinks, and it also loses more positions to
collisions, which shows up as the node count rising. At 64 MB the throughput
gain wins; at 32 MB the node cost is larger than the throughput gain and the
search is slower to the same depth. Reporting nps alone would have pointed at
32 MB, which is the wrong answer, so the ratio used here is time to a fixed
depth, not nodes a second.

The default is now 64 MB. The gate scripts already pinned 64, so their node
counts, including the 6,516,920 total at depth 10 over the ten positions, are
unchanged.

## Pawn structure cache (30 December)

Doubled, isolated and passed are pure functions of where the pawns are, and
pawns move far less often than pieces, so they are cached on a 64-bit key built
from the pawns alone. The key is XORed together during the 64-square scan the
evaluation already does, so it costs one XOR per pawn and no extra pass. The
cached values are integers, stored as integers and converted back on load, so a
hit returns the same bits the inline path produces. Pawn PST, the king shield,
rook-open files and mobility are deliberately not cached: the shield depends on
king squares and rook-open on rook squares, and keeping them out is what lets
the key be pawns alone.

Identity, three ways. Over 20,000 positions from random walks, every one of the
25 features printed as a hex float plus the final `evaluate()` integer compares
equal byte for byte between the cached and inline builds, and a
`-DPAWNHASH_VERIFY` build that computes both on every evaluation ran the same
20,000 without a mismatch. Perft 5 is 4,865,609 on both. Fixed depth 10 over the
ten gate positions is identical in nodes, scores and PVs, 6,516,920 on both.
Inside real searches the node counts also match exactly: depth 11 over six
positions is 7,675,054 nodes on both builds.

Speed, on the handcrafted evaluation, where these terms live:

    eval_features, 1,024 positions repeated, warm table
        inline  672.7 / 677.8 / 681.1 ns a call
        cached  474.8 / 474.9 / 476.6 ns a call

    depth 11 over six positions, six alternating trials, identical nodes
        ratios  0.9166 0.9053 0.9017 0.9079 0.9255 0.9228
        mean 0.9133, sd 0.0098

Hit rate is 89.1 percent inside a depth-12 search (1,532,590 hits, 186,910
misses) and 73.6 percent over 20,000 one-shot positions.

**The finding that limits it.** Matches run `Eval nnue`, and the network path
never calls `eval_features`: a depth-12 search under `Eval nnue` registers zero
hits and zero misses, because the handcrafted evaluation is not called at all.
So the pawn cache is a 8.7 percent speedup of the handcrafted evaluation and
nothing at all on the path that decides match strength. The handcrafted
evaluation is the engine's UCI default and the thing the feature weights are
tuned against, which is where this gain lands. It is the default now;
`-DPAWNHASH_OFF` restores the inline path.

## Rule: measure on the shipping path

A speed measurement is taken on the path the binary plays with, which is
`Eval nnue` for every match, and a change that does not touch that path is
recorded as debug speed rather than strength, whatever the size of the number.
Four cases in two days produced this rule, all the same fault of measuring one
path and shipping another: a Stockfish mount that needed a permission fix, a
python-chess path that worked in the parent and failed in the workers, a
transposition table measured at 64 and 128 MB against a binary that shipped 16,
and this cache, which is 8.7 percent on the handcrafted evaluation and zero on
the network. The match manifests now carry the binary's own option defaults so
the gap is visible in the record.

## Slider attack detection over an occupancy bitboard (31 December)

It is the default path now; `-DOCC_BB_OFF` restores the mailbox ray walks.
`Position` carries an occupancy bitboard and
piece bitboards, maintained alongside the mailbox in `make_move` and
`unmake_move`; the mailbox stays the source of truth. `square_attacked` keeps
its pawn, knight and king checks as they were and answers the sliders with
precomputed attack tables indexed by the occupancy under a per-square mask: PEXT
when the CPU reports BMI2, and the same tables indexed by a portable
bit-compress when it does not, so the answer never depends on the CPU.

`-DOCC_VERIFY` rebuilds both bitboards from `mailbox` after every make and every
unmake and aborts on the first disagreement. That is the point of the phase
rather than an extra: a wrong occupancy does not crash, it changes the tree.

Identity, checked four ways:
- `square_attacked` compared against the mailbox version over 20,000 positions,
  all 64 squares, both colours: 2.56 million comparisons, identical.
- perft 5 at 4,865,609 on the plain, the `-DOCC_BB` and the `-DOCC_VERIFY`
  builds, with no occupancy mismatch reported across 4.9 million make and unmake
  pairs, and none during real depth-12 searches.
- fixed depth 10 over the ten gate positions: nodes, scores and PVs identical,
  6,516,920 on both.
- the evaluation over 20,000 positions: all 25 features and the final score
  bit-identical.

Speed, on the network path, which is the shipping path:

    square_attacked, 3,948 positions, all 64 squares, 10.1 million calls
        mailbox   38.08 / 38.02 / 38.22 ns a call
        occupancy 11.99 / 11.94 / 12.06 ns a call
        leapers only (sliders deleted)  6.02 / 5.96 / 6.06 ns a call

    fixed depth 11 over six positions, six alternating trials, nodes identical
    at 10,387,832:  0.9283 0.9356 0.9416 0.9344 0.9362 0.9405
                    mean 0.9361, sd 0.0048

    fixed depth 12 over six positions, three alternating pairs, nodes identical
    at 22,139,299:  0.9423 0.9308 0.9390

The portable path is tested rather than assumed: `-DOCC_NO_BMI2` forces it on a
machine that has BMI2, and it gives the same 2.56 million comparisons, the same
perft 5 and the same gate results, at 29.2 ns a call against the mailbox 38.1 and
PEXT 12.3. So the fallback is still faster than the mailbox version on a CPU
without BMI2, just much less so.

So 6.4 percent at fixed depth with the tree unmoved, against the 3 percent
acceptance line. The leaper checks are 6 ns of the remaining 12, which is why
the earlier leaper-only tables were rejected: they were 16 percent of the
function and the sliders were 84 percent.

**Correction to the pre-implementation estimate.** The ceiling estimate that
preceded this work read 28.6 ns for the full function and 5.3 ns for the
leapers. Those figures came from a bench compiled against a stale copy of
`chess.h` left in the scratch directory, which shadowed the real header and gave
that program a different `Position` layout from the engine's. The corrected
figures are 38.1 and 6.0. The ratios were close enough that the conclusion held,
but the absolute numbers were about a quarter low, and the identity checks were
never affected because they compare one build against another built the same
way.

## Re-profile after register blocking, the 64 MB table, the pawn cache and sliders (31 December)

The map had not been redrawn since attack detection was 26 percent of a node
together with move generation, so it was measured again on the network path, in
one session, with the current default build.

Cost of one call of each primitive, eight positions, 200,000 iterations, two
runs (the second within a tenth of a nanosecond except where shown):

    gen_moves        131.3 / 131.4 ns      was 137.3 / 139.9
    make + unmake     87.6 /  88.0 ns      was  84.5 /  86.4
    order + sort      75.4 /  75.3 ns      was  85.9 /  88.0
    tt probe           4.9 /   5.0 ns
    tt store           7.5 /   7.7 ns
    see                391 /   404 ns      (not reached in these searches: 0.000 a node)
    in_check          11.4 /  11.4 ns      was  24.2 /  25.2
    nnue evaluation  137.0 ns              handcrafted 233.1 ns

Calls per node and the share of the node they account for, middlegame position
`r2q1rk1/ppp2ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPP2PPP/R1BQR1K1 w - - 0 8` at
0.4 s, 561.4 ns a node:

    make + unmake   1.519 a node x  87.6 = 133.1 ns   23.7 %
    nnue evaluation 0.894 a node x 137.0 = 122.5 ns   21.8 %
    gen_moves       0.471 a node x 131.3 =  61.8 ns   11.0 %
    in_check        2.905 a node x  11.4 =  33.1 ns    5.9 %
    order + sort    0.170 a node x  75.4 =  12.8 ns    2.3 %
    tt store        0.170 a node x   7.5 =   1.3 ns    0.2 %
    tt probe        about one a node x 4.9 =  4.9 ns    0.9 %
    attributed                                    369.5 ns   65.8 %
    not attributed to a primitive                 191.9 ns   34.2 %

Across four positions the node costs 547.7, 561.4, 690.5 and 492.0 ns against
588.5, 609.4, 747.0 and 516.6 for the mailbox build, so 4.8 to 7.9 percent, and
the call counts per node are the same to three decimals on both builds.

What moved: attack detection is 33.1 ns a node where it was 70.2 (2.900 x 24.2),
move generation is 7 ns a call cheaper because the castling legality test goes
through the same tables, and ordering is 12 ns a call cheaper. Nothing else in
the map changed.

What the numbers say the next target is, rather than the old ordering:

- The largest single item is the 34.2 percent that is not a primitive. It is the
  search's own control flow, and it has never been broken down, so the next
  useful step is a finer profile of it rather than another micro-optimization.
- Of the primitives, make and unmake is the largest at 23.7 percent, and it
  carries the NNUE accumulator push and pop.
- The network evaluation is 21.8 percent.
- Move generation is 11.0 percent, and it is the last place the mailbox board
  costs real time; a bitboard generator is the change that would move it.
- Attack detection, the bucket that started this week, is down to 5.9 percent and
  is no longer a target.

## Where the unaccounted third actually goes (31 December)

The components-times-calls arithmetic left 34.2 percent of the node unattributed.
That was a bookkeeping artefact, not a hidden cost. Two measurements settle it.

A sampled profile (`-pg`, four-second search, 2.97 s of samples, about 5.5
million nodes) gives, as a share of samples:

    nn_layer2            19.87 %     the network forward pass
    nnue_push            18.86 %     the accumulator update inside make_move
    sort_moves           12.46 %     ordering (see the caveat below)
    gen_tactical         11.11 %
    gen_moves             8.42 %
    evaluate_nnue         3.70 %
    score_moves           3.37 %
    nn_full               3.37 %     the full rebuild, 5.3 percent of evaluations
    square_attacked       3.03 %
    make_move             2.69 %
    unmake_move           2.69 %
    quiesce               2.69 %
    tt_probe              2.36 %
    bb_slider_bmi2        2.02 %
    add_pawn_move         1.01 %
    in_check              0.67 %
    negamax_inner         0.67 %

Grouped: network evaluation 27 percent, the accumulator 19, move generation 20.5,
ordering 15.8, attack detection 5.7, make and unmake proper 5.4, search control
5.7. Attack detection agrees with the 5.9 percent the components method gave,
which is what makes the rest of the profile credible.

Caveat on the symbol attribution: `-O3` inlines the static functions, so a
symbol can carry work that is not its own. `sort_moves` is the clear case. In
this build it is only called at the root, because the two other call sites are
compiled out by `PB_MAIN` and `PB_Q`, both of which are defined to 1; the profile
nonetheless credits it with 2.56 million calls. Read that 12.46 percent as
"ordering", not as "the root sort".

Counters per node, from an instrumented build over four positions:

    time check      0.0014      one per 724 nodes, already throttled by the
                                `nodes & 1023` test, so the classic per-node
                                clock read is not present
    repetition      0.611 to 0.667
    move iterations 1.34 to 1.38
    null-move tries 0.013 to 0.014
    in_check        3.15 to 5.01

The accumulator is inside make and unmake, not beside it: `nnue_push` is the last
call in `make_move` and `nnue_pop` the first in `unmake_move`, and the components
bench sets `g_use_nnue = 1` so the pair it times carries them. Stubbing both
calls measures the split directly: make and unmake costs 88.8 ns a pair with the
accumulator and 14.7 ns without it, so 74.1 ns of the 88.8, 83 percent, is the
accumulator. At 1.5 pairs a node that is about 111 ns of a 561.4 ns node.

`nnue_push` does that work per perspective: a 512-byte copy of the 256-entry
hidden layer into the next ply, then three to six vector passes of the same size
for the moved piece, the captured piece and any promotion or castling rook, times
two perspectives. Nothing there is wasteful; there is just a lot of it.

## The NNUE accumulator, measured three ways (31 December)

Before changing it, three questions, each answered by measurement rather than by
reading the design notes.

**Copy against delta.** `nnue_push` copies the 256-entry hidden layer into the
next ply (512 bytes) and then applies the delta. Building a variant that skips
one half at a time separates them, timing a make/unmake pair over the eight bench
positions, 100,000 iterations:

    full accumulator        87.5 ns a pair
    copy skipped            41.0
    delta skipped           46.4
    push skipped entirely   14.8

So the accumulator is 72.7 ns of the 87.5. The copy is about 31.6 ns of it
(46.4 - 14.8) and the delta about 26.2 (41.0 - 14.8), with 14.9 ns of bookkeeping
around them. The two halves are close, and an in-place update trades the copy for
an equal-sized inverse delta on pop: it saves roughly 31.6 - 26.2 = 5.4 ns a pair,
about 0.6 percent of a node. Not worth the change on its own.

**Vectorisation.** It is already vectorised. `nnue_push` in the shipped network
build contains 80 `vpaddw`/`vpsubw`, 80 `vpmovsxbw` and no scalar `addw` or
`subw` at all, with `nn_add` inlined so there is no call inside the loop. There is
nothing to gain here.

**The king-move rebuild.** The code does rebuild. `nnue_push` marks the moving
side's next accumulator invalid whenever the moving piece is a king, and
`nn_ensure` then calls `nn_full` at the next evaluation. Counted over two
depth-12 searches:

    middlegame position   pushes 2,194,237  king moves 121,302 (5.53 %)  rebuilds 106,881
    castling position     pushes 10,718,481 king moves 798,678 (7.45 %)  rebuilds 536,872
    bucket changes        0 in both

Zero, because `NN_BUCKETS` is 1: the bucket is masked to zero, so the feature row
index does not depend on the king square and the encoding is the plain 768-feature
piece-only net. A king move is remove-one, add-one, exactly like a quiet piece
move, and the rebuild is unnecessary work. From the sampled profile, `nn_full` is
3.37 percent of runtime at 417,232 calls, about 240 ns each; rebuilds run at about
0.073 a node, so the rebuild is roughly 17.5 ns of a 561.4 ns node, about 3.1
percent, and replacing it with two delta passes costs about 0.9 ns of that back.

The same guard is the correct one if king buckets are ever turned on: rebuild only
when the bucket actually changes, which is what the counter above measures.

## Skipping the king-move accumulator rebuild (31 December, default since 1 January)

`nnue_push` used to invalidate the moving side's accumulator on every king move,
and `nn_ensure` then rebuilt it from scratch. With `NN_BUCKETS` at 1 the bucket is
always zero and the feature row index never depends on the king square, so a king
move is remove-one, add-one like any other move. The delta path is the
default now; `-DNO_KING_REBUILD` restores the rebuild. The guard compares
`nn_bucket(persp, m->to)` against the bucket the accumulator was built with, so it
keeps doing the right thing the day king buckets are turned on.

Mechanism, counted over two depth-12 searches with `NNUE_STATS`:

    middlegame   pushes 2,194,237   king moves 121,302   rebuilds 106,881 -> 0
    castling     pushes 10,718,481  king moves 798,678   rebuilds 536,872 -> 0

Identity, four ways:
- `NNUE_CHECK`, which recomputes the accumulator from scratch and compares it
  against the incremental one at every evaluation: 7,419,397 evaluations over
  three depth-13 searches, zero mismatches, zero not-ready.
- the network evaluation over 20,000 positions: identical scores.
- perft 5: 4,865,609 on both builds.
- fixed depth 10 over the ten gate positions: nodes, scores and PVs identical,
  6,516,920 on both.

Speed on the network path, alternating trials in one session, node counts
identical on every run:

    depth 11, six trials   0.9835 0.9887 0.9706 0.9846 0.9898 0.9744
                           mean 0.9819, sd 0.0078
    depth 12, three pairs  0.9875 0.9844 0.9812, mean 0.9844

So 1.8 percent at depth 11 and 1.6 at depth 12, against the 3.1 percent the
profile predicted. The prediction took `nn_full` at about 240 ns a call from the
sampled profile and rebuilds at 0.073 a node; the measured gain of about 10 ns a
node implies the rebuild is closer to 140 ns, or that fewer rebuilds land on the
measured positions than on the profiled one. The direction and the mechanism are
both confirmed; the size was overstated.

## Breaking down move generation (1 January)

The sampled profile puts move generation at about 20.5 percent of a node, the
largest remaining bucket. Broken into its parts, with the instrument named for
each number, because they do not all agree.

**Counts, fixed depth 12, three positions** (instrumented build, so the tree is
identical and the counts are exact):

    middlegame   gen_moves 0.206 a node, gen_tactical 0.270, moves emitted 8.40,
                 illegal moves 0.321 main + 0.171 quiescence = 0.492,
                 moves tried 1.427, make_move calls 2.335
    castling     gen_moves 0.221, gen_tactical 0.217, emitted 10.55,
                 illegal 0.927 + 0.518 = 1.445, tried 2.033, makes 4.316
    queenless    gen_moves 0.170, gen_tactical 0.190, emitted 7.58,
                 illegal 0.184 + 0.061 = 0.245, tried 1.471, makes 2.497

**Cost of one call, two instruments.** Repeating one position 200,000 times, so
everything is hot: `gen_moves` 131.3 / 130.5 / 129.9 ns and `gen_tactical`
108.9 / 109.2 / 110.2. Over 3,948 different positions, so the working set is real:
`gen_moves` 348.5 / 347.5 / 346.6 and `gen_tactical` 314.8 / 319.0 / 314.9. The
sampled profile taken inside a real search implies about 230 and 220 ns a call.
The hot figure is a cache artefact and should not be used for a share; the sampled
profile is the one measured on the workload, which is the rule above.

**The split, using the sampled profile for the share and the hot bench for
within-call proportions:**

    generation, scan and per-piece control   18 to 19 % of a node
    encoding, the 16-byte move writes         1.5 to 2.5 %  (15.5 ns of a 131 ns
                                              gen_moves call, 6.0 of a 109 ns
                                              gen_tactical call, hot)
    legality, moves made then rejected        8.7 %         (0.492 rejects a node
                                              at about 99 ns each: make, unmake and
                                              the in_check test, with the NNUE
                                              accumulator inside the make)
    legality, the in_check test itself        2.9 %         (1.427 tried moves a
                                              node at 11.4 ns)

So generation is roughly 20 percent and legality is roughly 11.6 percent of the
node on top of it, and about 21 percent of all make_move calls are spent on moves
that are immediately rejected as illegal. That last number is the one worth
acting on: a fifth of the make and unmake work, including the accumulator work
inside it, is thrown away.

Two targets follow, and they are different work. The scan is the bitboard
question. Legality is cheaper than that: most rejected moves are not king moves
and most pieces are not pinned, so a pin and check pre-test before the make would
skip most of the 0.492.


## Legality pre-test

Where the legality cost actually is, from the pre-test's own counters (depth 12,
three positions, network path):

    nodes whose side to move is in check   2.3 - 8.3 percent
    moves the pre-test proves legal        0.808 - 0.950 a node
    moves it rejects as illegal            0.004 - 0.012 a node
    moves it leaves to make-and-test       0.228 - 1.608 a node

The reference build's own illegal rejections are 0.163 - 0.927 (main) and
0.032 - 0.518 (quiescence) a node. The two sets are consistent only if nearly all
of those rejections happen at the 2.3 to 8.3 percent of nodes that are in check,
where a node has many moves and most of them are illegal. A pre-test that leaves
in-check nodes alone therefore cannot reach them.

Cost of the pin scan: pins without the in_check exemption measure 1.0093 of the
reference time, and the exemption alone measures 0.9840 to 0.9898, so the scan
costs roughly what the 0.8 to 0.95 in_check calls a node cost.


## Evasion generation

The in-check node share, measured rather than assumed, from `g_c_inchk_node` at
depth 12 on three positions: 8.3, 5.4 and 2.3 percent of nodes. Those nodes carried
0.163 to 0.927 illegal rejections a node in the main search and 0.032 to 0.518 in
quiescence, which is the cost the legality pre-test could not reach because it
leaves in-check nodes to make-and-test.

After the filter, the pre-test's undecided count at those positions falls from
1.608, 0.576 and 0.228 a node to 0.235, 0.100 and 0.041: most in-check moves no
longer reach the test at all. Moves dropped by the filter, from the differential
walk: 3,024,561 over 107,941 in-check nodes, about 28 a node.


## Generation, bitboards against the mailbox scan

Generation was 18 to 19 percent of a node. Replacing the 64-square scan with a
pass over the side's own piece bitboard, and the slider ray walks with the attack
tables the attack test already uses, is worth 3.0 percent of the node with the
tree unchanged. The rest of the bucket is the per-piece work, which both
generators do.

A type-grouped generator (all pawns, then all knights, and so on) would be faster
but emits a different order, which changes the tie-breaking in move ordering and
therefore the tree. That is a match question, not an identity question.
