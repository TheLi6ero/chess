# Binary versions and the node limit they were measured at

A baseline measured at one node limit must never be compared against one
measured at another. Every SPRT below records the limit it was run at, and a
baseline that gets accepted at 50k becomes a 50k baseline.

| file | what it is | measured at | commit |
| --- | --- | --- | --- |
| engine_baseline_150k | hand-written evaluation, no king-safety term | 150,000 nodes/move | eaf3f98 (master) |
| engine_king_safety_stage1_150k | plus king safety stage one (open/semi-open files beside the king, enemy pawns in the 3x4 zone, tapered, weight -10) | 150,000 nodes/move | f8b02e0 (branch king-safety) |
| engine_block4_100ms | king safety stage one plus the four-column blocked dense layer, the shipped evaluation | 0.1 s a move | 7e7f1ac (branch king-safety) |
| engine_capgen_100ms | the blocked build plus capture-only generation in quiescence, the current default | 0.1 s a move | 4f45290 (branch king-safety) |

Rebuild either with `make engine_nnue` after checking out the commit; the binaries
here are the exact files the matches used.

`engine_capgen_100ms` is the baseline for every match from 30 December 19:30 onward.
It differs from `engine_block4_100ms` only in that quiescence generates captures and
promotions instead of generating everything and filtering. The tree is identical:
the move lists agree sequence for sequence over 3,000 positions, perft 5 is the
same 4,865,609 nodes, and fixed depth 10 over the ten gate positions is the same
6,516,920 nodes on both builds. It measures +1.38 percent over four alternating
trials, and no match was run for it because an identical tree cannot change
strength.

`engine_block4_100ms` differs from `engine_king_safety_stage1_150k` only in how
`nn_layer2` is compiled: four
output columns per pass instead of one, which made the kernel 2.19 times faster
with a bit-identical evaluation over 40,000 positions. Its acceptance match
measured 2,000 games at 0.1 s, +473 =1180 -347, score 0.5315, modelled +21.9
Elo with a 95 percent interval of +6.7 to +37.2, and it was accepted on the
point estimate under the user's decision rather than on the interval's lower
bound, which is recorded in DECISIONS.md.

## Transposition table default, 30 December

The engine's built-in `Hash` default is now 64 MB, up from 16. No new binary is
added, because every harness pins `Hash` explicitly: `engine_capgen_100ms` is
still the exact file the matches ran, and this only changes what the engine does
when nothing is set. The gate scripts already pinned 64, so every recorded gate
node count is unchanged and stays comparable.

Measured at fixed depth 11 over six positions, three sweeps with the order
alternated: 64 MB reached the same depth in 0.9753 of the 128 MB time (0.9808,
0.9771, 0.9679, sd 0.0067) while searching 1.2 percent more nodes, and 32 MB
took 1.0172 of the 128 MB time (1.0278, 1.0140, 1.0096, sd 0.0095) while
searching 6.2 percent more. No match was run; the reasoning and the review flag
are in DECISIONS.md.

## Pawn-structure cache, 30 December

The handcrafted evaluation caches doubled, isolated and passed on a pawn-only
64-bit key. The tree is identical, proven three ways: 20,000 positions
bit-identical across all 25 features and the final score, perft 5 at 4,865,609
on both, and fixed depth 10 over the ten gate positions identical in nodes,
scores and PVs at 6,516,920. It is 8.7 percent faster at fixed depth on the
handcrafted evaluation (mean ratio 0.9133, sd 0.0098, six alternating trials)
and inert on the network path: `Eval nnue` never calls the handcrafted
evaluation, and a depth-12 search registers zero cache hits and zero misses. It
is therefore handcrafted-path speed, not a strength change, and carries no
review flag. No new binary is added for the same reason as the table default:
the harnesses pin `Eval nnue`, so the binary the matches ran is unchanged.

Every manifest written from here records the binary's own option defaults
(`DEFAULTS_A`, `DEFAULTS_B`) beside its build flags. A measurement pinned to a
value the binary does not ship is the same fault as a missing flag, and it has
now cost four investigations in two days.

## Slider attack detection over occupancy bitboards, 31 December

`square_attacked` answers the slider part from precomputed attack tables indexed
by the occupancy under a per-square mask: PEXT where the CPU has BMI2, the same
tables through a portable bit-compress where it does not. The occupancy and piece
bitboards are maintained beside the mailbox in `make_move` and `unmake_move`, and
`-DOCC_VERIFY` rebuilds them from the mailbox after every make and unmake and
aborts on a mismatch.

Tree-identical, proven four ways: 2,560,000 `square_attacked` comparisons over
20,000 positions agree with the mailbox version, perft 5 is 4,865,609 on the
plain, the default and the verify builds with no occupancy mismatch across 4.9
million make and unmake pairs, fixed depth 10 over the ten gate positions is
identical in nodes, scores and PVs at 6,516,920, and the evaluation over 20,000
positions is bit-identical. The portable path is proven the same way by forcing
it with `-DOCC_NO_BMI2`.

Speed on the network path: 6.4 percent at fixed depth 11 (mean ratio 0.9361, sd
0.0048, six alternating trials, nodes identical at 10,387,832), 0.9349 at depth
12 with nodes identical at 22,139,299, and `square_attacked` itself from 38.1 to
12.0 ns a call. No match was run because an identical tree cannot change
strength. `-DOCC_BB_OFF` restores the previous path.

## Measurement inputs, 31 December

Every manifest now records the inputs a measurement was verified against, not
only its flags and defaults: `IDENT_A` and `IDENT_B` carry the source stamp the
binary reports in its `uci` reply, `BINARY_A sha256` and `BINARY_B sha256` carry
the hash of the file that actually ran, and `tools/sprt.py` refuses to start when
a binary's stamp does not match the source tree. `tools/build_guard.py --check`
asks the compiler which headers each source includes and refuses any that resolve
outside `src/`, and it flags copies of a project header sitting in a directory
that also holds a `.c` file. That last arrangement is what made one round of
numbers wrong: a bench in the scratch directory included the stale `chess.h` next
to it instead of the real one.

## King-move accumulator rebuild skipped, 1 January

`nnue_push` no longer invalidates the moving side's accumulator on a king move
unless the bucket changes, which at `NN_BUCKETS` 1 is never, so a king move is
remove-one add-one like any other and the rebuild was wasted. `-DNO_KING_REBUILD`
restores it.

Tree-identical four ways: NNUE_CHECK compared the incremental accumulator against
a from-scratch rebuild at 7,419,397 evaluations with zero mismatches, the network
evaluation over 20,000 positions is identical, perft 5 is 4,865,609 on both, and
fixed depth 10 over the ten gate positions is identical at 6,516,920. Rebuilds
fall from 106,881 and 536,872 to zero. Speed on the network path with identical
nodes: 1.8 percent at depth 11 (mean 0.9819, sd 0.0078) and 1.6 at depth 12. No
match was run, because an identical tree cannot change strength.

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

## Correction: the SPRT decision line above is void, the data is not

The match harness scored every game from white's point of view and recorded it as
engine A's. With each opening played from both colours, the mean of that mixture is
0.5 + (A_as_white - A_as_black)/2, the colour asymmetry between the two paired games,
not A against B. Fixed in tools/sprt.py and tools/depthgate.py at e38f1e7, with a
regression test in tools/test_scoring.py.

So the "accept H0, LLR -2.96" line is not evidence: its LLR was computed on the
white-POV score, whose mean was 49.95%, 0.06 sigma from 50%, and it drifted on noise.

Recomputed from the same 3779 games, scoring from the baseline's side: the baseline
scored 50.34% against king safety stage one, which is +2.4 Elo in the baseline's
favour with a 1-sigma of 5.7, draw rate 43.3%. The substantive conclusion holds and
is if anything slightly stronger: stage one does not measurably improve strength at
150,000 nodes, and on this data it is about 2 Elo worse. The 1000-game quick-check
sample, recomputed the same way, has the baseline at 52.25%, +15.6 +/- 11.0.

Corrected W/D/L, scored from our engine's own side rather than white's, from the same
3779 games (tools/results/kingsafety_sprt010_150k.jsonl):

| side | W | D | L | score |
| --- | --- | --- | --- | --- |
| baseline (master eaf3f98) | 1084 | 1637 | 1058 | 50.34% |
| king safety stage one (f8b02e0) | 1058 | 1637 | 1084 | 49.66% |

So the stage-one build lost 1084 and won 1058 of the 2142 decisive games, 49.4% of
the decisive ones. In the 1000-game quick check the same correction gives the
baseline 295 wins, 455 draws, 250 losses, 52.25%, i.e. stage one 250-455-295.

## Depth value: 150,000 nodes against 40,000 nodes a move

The baseline against itself, node limits on both sides, book 2moves_v1, every opening
from both colours. This measures what depth is worth to this engine, not a feature.

511 games: the deeper side scored 78.67%, which is +227 Elo with a 1-sigma of 19 and a
95% interval of +190 to +263. Draw rate 27.4%. In the 371 decisive games the deeper
side won 332, 89.5%. No capped games, no time losses.

The estimate was stable well before 511: +230 after 100 games, +241 after 200, +232
after 300, +220 after 400, +227 at 511, so the run was stopped there rather than
extended to 1000.

3.75x the nodes is 1.9 doublings, so this engine converts a doubling into about 120
Elo, above the 70-90 a simple engine usually gets. Record in
tools/results/depthgate_150k_vs_40k.jsonl. This is a node-limited result and must not
be compared with anything measured at a different limit or on a clock.

## SEE pruning in quiescence: node-limited SPRT and clock confirmation

Two builds, one change apart. A is the baseline (master eaf3f98, tools/engine_baseline).
B is master plus SEE pruning in quiescence behind -DSEE_PRUNE: a delta guard first, then
a prune when the static exchange evaluation of the capture is below zero, gated by an
MVV-LVA check that skips the SEE call entirely when MVV-LVA is already below the
threshold. B is the optimized SEE build (make/unmake instead of copying the board, early
termination in the swap sequence, MVV-LVA gate), verified value-for-value identical to
the board-copy implementation on the nine unit tests and 956 random captures.

### Node-limited SPRT, 150,000 nodes a move

SPRT(0,10) in the direction "the SEE build is at least +10 Elo" (A's score fed with
elo1 = -10), alpha = beta = 0.05, book 2moves_v1, every opening from both colours.

926 games, decision accept-H1, LLR +2.97 against an upper bound of +2.944.

| side | score | Elo | 1 sigma | 95% |
| --- | --- | --- | --- | --- |
| baseline | 46.17% | - | - | - |
| SEE prune | 53.83% | +26.7 | 11.4 | +4.3 to +49.1 |

Draw rate 43.5%, mean game length 110.6 plies, no capped games. Record in
tools/results/see_sprt010_150k.jsonl. This is a node-limited result.

### Clock confirmation, 0.1 s a move

Same two builds, same book, 250 openings from both colours, chess.engine.Limit(time=0.1)
per move for both sides, 300-ply cap.

500 games: baseline 52.50%, SEE prune 47.50%, which is -17.4 Elo for the SEE build with a
1-sigma of 15.6 and a 95% interval of -47.9 to +13.1. Draw rate 49.8%, mean game length
111.1 plies, no capped games. Record in tools/results/see_clock_500_100ms.jsonl.

### Reading the two together

The pruning gains 26.7 Elo at equal nodes and loses 17.4 at equal time. The 95% interval
of the clock result includes zero, so 500 games do not prove a loss either, but the point
estimate sits on the negative side and the direction matches the measured cost: the SEE
build runs at 1,337,606 nodes a second against 1,791,385 for the baseline, 25.3% slower,
which at this engine's own node scaling is worth roughly 20 to 25 Elo. The pruning is
sound; the implementation is too slow to keep the node-limited gain on a clock. A faster
SEE is the next step, not dropping the idea, and it has not been started.

## Fast SEE, second attempt: attack tables, then attack tables with a legality test

SEE pruning was closed here, unmerged. The code stays on the branch as a record.

Three implementations of the same function were built and measured against each other, all
keeping the same conventions (first capture forced, later captures declinable, a promoting
pawn worth the piece it promotes to, a king capture ends the sequence, a square with no
piece on it returns 0 so en passant evaluates to 0).

| implementation | how it finds attackers | agreement with the reference | cost per SEE call | search cost |
| --- | --- | --- | --- | --- |
| see_slow | board copy, real moves | reference | 890 ns | - |
| see_replay | move generator, legality test per candidate | 9/9 tests, 937/937 captures | 860 ns | -23.0% |
| see_approx | attack tables, no legality test | 8/9 tests, 936/937 captures, 0.39% of pruning decisions flip | 140 ns | -9.5% |
| see (exact) | attack tables, legality test per candidate | 9/9 tests, 1540/1540 captures | 225 ns | -15.4% |

Costs are wall-clock at a fixed 1,000,000-node search, three positions and three repeats,
all builds interleaved, with the baseline binary run twice as a control; the control came
back at +0.9%, so the noise floor is about one point. Per-call cost is a direct
microbenchmark over the captures of four positions.

What each measured, at 150,000 nodes a move, book 2moves_v1, both colours:

- see_replay: SPRT(0,10) 926 games, accept-H1, +26.7 Elo (1 sigma 11.4, 95% +4.3 to +49.1),
  draw 43.5%. On the clock at 0.1 s a move: 500 games, -17.4 Elo (1 sigma 15.6, 95% -47.9 to
  +13.1), draw 49.8%.
- see_approx: SPRT(0,10) stopped at 703 games for the record, -2.5 Elo (1 sigma 13.1, 95%
  -28.2 to +23.2), draw 47.5%, LLR -0.83 and heading to accept-H0. Its 0.39% of flipped
  pruning decisions all prune what the reference keeps, because it counts an illegal
  recapture, so it cuts sound captures and gives back the node gain.
- see (exact): not taken to a match. It is value-for-value identical to see_replay, so its
  node-level gain would be the same +26.7, and its measured 15.4% throughput cost is 0.206
  doublings at this engine's 119 Elo per doubling, about 24.5 Elo. Predicted clock result
  about +2, with an interval of about +/-15 even over 2000 games.

Conclusion, recorded so it is not attempted again: SEE pruning does not pay for this engine.
The pruning itself is real - at a fixed node count it is worth about +26.7 Elo - but any
per-node cost is too expensive at 119 Elo per doubling. Even the exact version, at 15.4%,
hands back 24.5 Elo of its 26.7, and the cheap approximate version gives up the node gain
instead. The next work is pruning that costs almost nothing per node: aspiration windows,
countermove ordering, futility and razoring, internal iterative deepening, and a proper LMR
table.

Records: tools/results/see_sprt010_150k.jsonl, see_clock_500_100ms.jsonl,
see_approx_sprt010_150k.jsonl, see_approx_vs_replay_500pos.txt, see_signflips_300pos.txt,
see_exact_vs_replay_300pos.txt. Scripts: tools/test_see.py, tools/compare_see.py,
tools/see_signflips.py.

## Aspiration windows: implemented, measured, not kept

Implemented at the root: each iteration after depth 3 is searched in a band around
the previous score, widened and re-searched when the result falls outside. Both parts are
in src/search.c and both are off by default.

Verification. The machinery is correct: with a window wide enough that it never narrows,
the build reproduces the no-aspiration build exactly, on all ten test positions, with node
counts within 0.3%. The differences below therefore come from the search, not from the
window handling.

Measured on ten fixed positions at depth 10, against the same tree with aspiration off:

| window | positions whose score or best move changed | nodes |
| --- | --- | --- |
| +/-50 cp | 6 of 10 | +5.0% |
| +/-150 cp | 3 of 10 | +4.1% |
| +/-400 cp | 0 of 10 | +0.4% |
| never narrows | 0 of 10 | +0.3% |

Keeping the root move order across iterations, which is the part that is supposed to make
a narrow window pay, made it worse: 7 of 10 positions changed score and nodes rose 14.5%.

Why a narrow window loses here rather than winning: this search is window-dependent. The
LMR re-search condition tests beta, so a tight beta skips full re-searches and the tree
changes shape; and a narrow window makes the transposition table store bounds instead of
exact scores, so later iterations get fewer exact cutoffs. Both effects cost more nodes
than the narrow window saves.

Because the score at a fixed depth legitimately moves when the window narrows, the
verification test as originally specified - identical score and best move on every
position - can only pass with a window wide enough to be useless. It is reported that way
rather than papered over. No SPRT was run: a change that raises the node count by 4-5% at
a fixed depth has nothing to measure.

Build with -DASP_ENABLE to turn it back on, and -DROOT_PERSIST for the root ordering.

## King safety reverted

The stage-one king-safety evaluation term (commit f8b02e0, a tapered open-file and pawn-storm
feature beside the king) was rejected by its own SPRT: the baseline scored 50.34% over 3779
games, about -2.4 Elo for the feature. It stayed in the tree afterwards, which means both SEE
SPRTs ran with it on the B side and master on the A side: they measured master against
master-plus-king-safety-plus-SEE, not master against master-plus-SEE.

Correcting for it, SEE alone is about +29 Elo at node level rather than the +26.7 recorded
above, since the -2.4 of king safety was carried inside the +26.7. The SEE conclusions do not
change: the pruning is real, the per-node cost eats it, and the exact version is predicted
near +2 on the clock either way.

The term is now reverted (this commit) so that every future A/B comparison is master plus
exactly one change. After the revert the branch build is bit-identical in behaviour to the
master baseline: ten positions at depth 10, same scores, same best moves, identical node
counts.

## Aspiration windows and the LMR re-search condition

Aspiration windows are a dead end here for the reason given above, and the LMR code was
checked as the suspected cause. It is not a bug. The reduction block is:

    sc = -negamax(p, depth - 1 - red, -alpha - 1, -alpha, ply + 1);
    if (sc > alpha && red > 0) sc = -negamax(p, depth - 1, -alpha - 1, -alpha, ply + 1);
    if (sc > alpha && sc < beta) sc = -negamax(p, depth - 1, -beta, -alpha, ply + 1);

The first re-search is the safety condition: a reduced search that beats alpha is redone at
full depth, and it does not test beta. The third line is the ordinary PVS full-window
re-search, and the `sc < beta` guard on it is the conventional form, the same one Stockfish
uses: when the null-window result already fails high, the full-window re-search would fail
high again and only cost nodes. So the condition is deliberate and correct, and removing it
would add nodes without changing any bound a caller relies on. The window dependence that
makes aspiration lose is inherent to PVS rather than a defect in this condition.

## Countermove ordering: implemented, measured, off by default

A packed-move table indexed by the side to move and the opponent's last move, filled when a
quiet move causes a cutoff, and scored just below the two killers and above history. That is
the standard scheme. It is in src/search.c behind -DCM_ENABLE and off by default, because it
costs nodes here rather than saving them.

Ten fixed positions, nodes to reach the same depth, same tree with the feature off:

| depth | countermove off | countermove on | change |
| --- | --- | --- | --- |
| 10 | 11,787,592 | 11,941,228 | +1.3% |
| 11 | 20,249,597 | 22,483,806 | +11.0% |

Storing only cutoffs from depth 2 and above did not help: +6.6% at depth 10 and +7.2% at
depth 11. The likely reason is that the table key is position-independent - the same opponent
move occurs in thousands of unrelated positions, so the stored reply is arbitrary in most of
them, and this search is transposition-heavy at these depths. It is recorded as a measured
negative, not as a dead end: the table costs one lookup, so if the ordering noise can be
reduced the idea is still cheap.

## Futility pruning and razoring in the main search

Both are in src/search.c behind -DFUTILITY: razoring at depth 1-2 (a static score more than
300 + 200*depth below alpha is confirmed with a quiescence search and returned if that also
fails low), and futility for individual quiet moves at depth 1-3 (a quiet move is not searched
when the static score plus 100 + 120*depth cannot reach alpha). Neither fires when the side to
move is in check, and neither fires when alpha is a mate score; both need a static score,
which is only computed at depth 3 and below.

Nodes to reach the same depth on the ten fixed positions:

| depth | off | on | change |
| --- | --- | --- | --- |
| 10 | 11,787,592 | 8,655,907 | -26.6% |
| 11 | 20,249,597 | 14,398,546 | -28.9% |

This is a pruning change, so the score at a fixed depth is expected to move: 4 of 10 positions
differ at depth 10, by 4, 15, 7 and 2 centipawns, with one best-move change (the 15cp case).

One implementation bug was caught before any measurement and is worth recording: the futility
test was first written after the move was made, so skipping a move with `continue` left the
board modified. The symptom was a false mate score at depth 3. It now sits before the move is
made and only fires once a legal move has already been searched.

That is a named class of error, not a one-off. The test itself was wrong, not the engine: a
condition was evaluated in the wrong place in the move cycle, so the action taken on it
(`continue`) left state behind. It was caught before any measurement, by the fixed-depth check
that compares scores and best moves rather than by any match result. The SEE comparisons that
were void earlier in this file failed the same way - the measuring code was wrong while the
engine was right - which is why every candidate is now checked at a fixed depth, and the
harness is scored from engine A's result in both colours, before a match is spent on it.

### SPRT(0,5) result: accepted

150,000 nodes per move, 4,000-position book, each opening played with colours swapped, every
game replayed so the LLR is cumulative (a per-chunk LLR is meaningless).

| build | games | score | Elo (1 sigma) | 95% interval | draw rate | mean plies |
| --- | --- | --- | --- | --- | --- | --- |
| futility + razoring vs. off | 1,178 | 55.1% | +35.5 (10.2) | +15.6 to +55.5 | 44.7% | 112.2 |

The old build scored 44.9% (266 wins, 526 draws, 386 losses). LLR +2.95 against the +2.944
upper bound (alpha = beta = 0.05, H0 0 Elo, H1 +5 Elo in favour of the new build): accept.

This is a node-limited checkpoint, not a rating. The 26.6% and 28.9% node savings convert at a
fixed node count, which is what the mechanism predicts. It has not been measured on a clock,
and the change does add a static evaluation at depth 3 and below, which a node-limited test
does not price. A clock measurement is owed before this is called a gain in playing strength.

Read the next section before quoting the +35.5. The clock measurement that followed it is
+11.0, and +11.0 is the number for playing strength; +35.5 is what the same change is worth
when a node limit is what stops the search.

### Clock measurement: 0.1 s a move, 1,200 games

A fixed node limit hides throughput costs, so the accepted node result was re-run on the clock:
0.1 s per move, both colours, the same book, 1,200 games, no capped games.

| build | games | score | Elo (1 sigma) | 95% interval | draw rate | mean plies |
| --- | --- | --- | --- | --- | --- | --- |
| futility + razoring vs. off | 1,200 | 51.6% | +11.0 (10.0) | -8.7 to +30.7 | 46.7% | 112.0 |

A scored 48.4% (301 wins, 560 draws, 339 losses). Nodes per move: 129,114 for the old build and
114,204 for the new one, so the new build searches 11.5% fewer nodes in the same 0.1 s. That is
the cost of the change showing up: the static evaluation it now does at depth 3 and below lowers
its nodes per second, and at a fixed clock part of the 27% node saving goes into paying for that
rather than into extra depth.

Comparison with the node-limited result: +35.5 at 150,000 nodes against +11.0 on the clock, so
about 31% of the node-limited gain converts at this time control. The clock interval includes
zero, so at 1,200 games this is a small gain that is not separated from noise. The two figures
are not in contradiction: a fixed node limit rewards pruning by construction, and a clock does
not.

Decision: the flag stays off by default. `-DFUTILITY` is not in the Makefile; it has to be
passed explicitly, and it was not flipped after this measurement. A default flip is Main's call,
not a measurement step.

## Margin sweep on futility pruning: measurements, no decision yet

The accepted futility margin is `100 + 120 * depth` in src/search.c. This sweep makes both
terms compile-time settable (`-DFUT_BASE`, `-DFUT_SLOPE`) and measures the three axes
separately: node saving, nodes per second, and pruning accuracy. Ten fixed positions, depths 10
and 11, plain build as the baseline. Defaults are unchanged: the parameterised source builds a
plain binary byte-identical to `./engine` and a futility binary byte-identical to the previous
one, and both were confirmed behaviourally identical at fixed depth before the sweep ran.

Node saving against the plain build, razoring compiled out of every row (`-DNO_RAZOR`):

| margin | depth 10 | depth 11 | nps vs plain |
| --- | --- | --- | --- |
| 25 + 0*depth | -54.5% | -48.2% | -15.8% / -15.4% |
| 50 + 0*depth | -47.1% | -40.9% | -14.6% / -14.4% |
| 75 + 0*depth | -47.3% | -44.5% | -14.3% / -14.7% |
| 100 + 0*depth | -46.6% | -42.0% | -14.1% / -12.3% |
| 150 + 0*depth | -39.1% | -38.4% | -12.8% / -13.2% |
| 200 + 0*depth | -38.2% | -35.0% | -14.3% / -14.8% |
| 100 + 30*depth | -40.8% | -37.9% | -12.2% / -13.0% |
| 100 + 60*depth | -34.1% | -33.6% | -12.2% / -13.9% |
| 100 + 120*depth (current) | -26.8% | -28.0% | -13.7% / -12.4% |
| 200 + 120*depth | -28.7% | -22.3% | -12.5% / -12.9% |

The slope is the lever, not the constant: dropping b from 120 to 0 is worth about 20 points of
node saving at a=100, while moving a from 50 to 200 at b=0 is worth 9. Nodes per second sit 12
to 16% below the plain build for every margin, which is the cost of the static evaluation call
itself rather than of the pruning decisions.

Pruning accuracy, measured with a `-DFUT_PROBE` build that searches each skipped subtree instead
of pruning it and records whether the true score would have reached alpha. Ten positions, full
search to depth 10, per-depth cutoff counts:

| margin (razoring off) | depth 1 | depth 2 | depth 3 |
| --- | --- | --- | --- |
| 100 + 120*depth | 2,685,393 cutoffs, 0.0024% wrong | 284,913, 0.0446% | 77,530, 0.0206% |
| 75 + 0*depth | 3,017,439, 0.0039% | 490,676, 0.1826% | 193,349, 0.1422% |
| 100 + 0*depth | 2,972,430, 0.0034% | 479,145, 0.1703% | 188,674, 0.1373% |
| 25 + 0*depth | 3,227,711, 0.0077% | 530,010, 0.2479% | 216,227, 0.2072% |

The error is concentrated where the slope acts: depth 1 is right to within 0.008% everywhere,
while removing the slope multiplies the depth-2 error by 3.8 and the depth-3 error by 6.7. Even
so, every configuration is right more than 99.7% of the time at the cutoff itself, so this test
does not by itself explain the score drift at fixed depth - a 0.2% per-node error compounds over
a tree that is 46% smaller, and the probe cannot see that compounding.

Razoring, measured the same way on the current build: 55,124 cutoffs at depth 1 with 328 wrong
(0.595%) and 3,725 at depth 2 with 38 wrong (1.020%). It is wrong 15 to 25 times more often than
futility at the same depth, and it contributes 0.3% of the node saving at depth 10 and 0.9% at
depth 11. Measured, it is close to pure cost.

Raw data: tools/results/margin_sweep_fixed_depth_razoring_off.jsonl,
margin_sweep_fixed_depth_razoring_on.jsonl, margin_sweep_probe.txt. No default changed and no
candidate accepted; the choice of margin is still open.

## Margin candidate on the clock: rejected at 604 games

A = the build as it stood (futility `100 + 120*depth` with razoring), B = `100 + 0*depth` with
razoring compiled out. 0.1 s a move, both colours, same book, 604 games, no capped games. The
decision rule was fixed before the match: accept at 54% or above for B, reject below 52.5%,
continue to 1,800 only in the grey zone between them, and at the 600-game checkpoint continue
only at 54% or better.

| build | games | score | modeled Elo (1 sigma) | 95% interval | draw rate | mean plies |
| --- | --- | --- | --- | --- | --- | --- |
| B vs A | 604 | 49.75% | -1.7 (14.1) | -29.4 to +26.0 | 43.9% | 110.4 |

A scored 50.25% (171 wins, 265 draws, 168 losses). B is below 51%, so the match stops and the
candidate is rejected under the rule. The modeled Elo is a model, not a measurement: it was
calibrated on the current build and B has roughly twice that build's node potential, so it is an
extrapolation in the direction of the candidate.

Nodes and depth per move, over the 397 games where the harness recorded depth:

| | nodes per move | mean depth per move |
| --- | --- | --- |
| A (100 + 120*depth, razoring) | 114,630 | 9.80 |
| B (100 + 0*depth, no razoring) | 111,321 | 10.29 |

B searches 2.9% fewer nodes and reaches 0.49 plies deeper on average, and is not stronger. That
is the observation worth keeping: depth bought by over-pruning is not the same thing as depth
bought by efficiency. The same change that is worth -46.6% nodes at depth 10 and -42.0% at depth
11 at a fixed node count is worth zero at a fixed clock, and the half-ply it buys does not carry
the score. Node saving is a screen, not a predictor; only depth-at-fixed-time measured on the
clock, and then the score itself, say anything about strength.

Attribution note: this match compared the margin change and the razoring removal together.
Razoring removal is its own commit (feffa4e) and stands on the accuracy evidence independently.
The margin stays at `100 + 120*depth`, unchanged, and no default was flipped.

## Where the static evaluation is least informative

Static eval against the engine's own search score at depths 2, 3 and 4, on positions taken from
games the engine actually played: 25,190 positions harvested from 232 self-play games at 20,000
nodes a move, sampled to 1,500 per phase (4,335 after dropping mate scores), plus 688 positions
from the ten games against full-strength Stockfish. Same build as the branch, futility on,
razoring off.

Correlation, mean absolute error and bias of static eval against the search score:

| phase | depth 2 | depth 3 | depth 4 | sign wrong at depth 4 |
| --- | --- | --- | --- | --- |
| opening | r 0.346, mae 38.7, bias +23.3 | r 0.298, mae 43.4, bias +21.4 | r 0.297, mae 44.4, bias +22.5 | 19.5% |
| middlegame | r 0.906, mae 87.1, bias +35.4 | r 0.902, mae 97.6, bias +27.6 | r 0.898, mae 104.4, bias +30.5 | 9.8% |
| endgame | r 0.972, mae 111.5, bias +34.5 | r 0.967, mae 146.8, bias +12.0 | r 0.965, mae 168.8, bias +22.3 | 2.5% |

By ply, which is where the shape of the problem shows:

| plies | depth-4 correlation | sign wrong |
| --- | --- | --- |
| 1-12 | 0.257 | 18.2% |
| 13-24 | 0.329 | 19.8% |
| 25-40 | 0.525 | 13.9% |
| 41-70 | 0.859 | 8.3% |

The ten Stockfish games show the same shape on their own: opening r 0.44 to 0.51 with 11 to 18%
sign errors, middlegame r 0.87 to 0.89, endgame r 0.98 with none. Their bias is larger, +51
overall and +61 in the middlegame.

Two findings. First, the evaluation is least informative exactly where the losses happen: the
opening and the early middlegame, correlation near 0.3 and about one position in five with the
wrong sign, against 0.97 and 2.5% by the endgame. Second, the bias is positive everywhere,
+22 to +45 cp, and largest in the early middlegame, which says the search finds something the
static evaluation does not value at all - the side to move's initiative.

Sub-slices worth noting: positions with an isolated queen pawn are worse than without one in the
middlegame (r 0.728 against 0.893 at depth 4), though the detector is loose and matches 79% of
middlegame positions, so treat it as a lead rather than a result. Positions where the side to
move is in check are not worth reading: the static eval is meaningless there by construction.

Raw data: tools/results/eval_phase_selfplay_4364pos.jsonl and eval_phase_stockfish_698pos.jsonl.
No code changed; this is a diagnostic.

### Addendum: sign convention and scale

bias in the table above is mean(search - static), in centipawns, side-to-move perspective, so a
positive number means the search score sits above the static evaluation. Raw means:

| phase | static mean (sd) | search mean d2 / d3 / d4 | mean(search - static) |
| --- | --- | --- | --- |
| opening | -17.4 (97.7) | +5.9 / +4.0 / +5.1 | +23.3 / +21.4 / +22.5 |
| middlegame | -27.2 (378.3) | +8.2 / +0.4 / +3.4 | +35.4 / +27.6 / +30.5 |
| endgame | -23.3 (697.7) | +11.2 / -11.3 / -1.0 | +34.5 / +12.0 / +22.3 |

Regression of search score on static eval, slope and intercept, with the standard deviations:

| phase | slope d2 / d3 / d4 | intercept | sd search / sd static |
| --- | --- | --- | --- |
| opening | 0.198 / 0.182 / 0.186 | +9.3 / +7.1 / +8.3 | 0.57 / 0.61 / 0.63 |
| middlegame | 0.955 / 0.994 / 1.019 | +34.1 / +27.4 / +31.1 | 1.05 / 1.10 / 1.14 |
| endgame | 1.146 / 1.212 / 1.247 | +37.9 / +17.0 / +28.1 | 1.18 / 1.25 / 1.29 |

Three different problems, one per phase. The endgame is a scale problem: the static eval orders
positions well (r 0.965) but understates an advantage by about a quarter, so the fix is a scaling
term. The middlegame has no scale problem at all, slope 1.0 within noise and matching spread; its
only defect is the constant +30cp offset, which is tempo. The opening is neither: slope 0.186 and
a static eval nearly twice as dispersed as the search score, so it is producing large confident
numbers that the search then pulls back toward zero. That is a missing-term problem, not a
calibration one.

### Variance decomposition of the static evaluation by term

Same 3,800 unique positions (1,299 opening, 1,408 middlegame, 1,093 endgame), measured with a
diagnostic-only `terms` command that prints each feature's contribution `f[i] * w[i]` in the same
side-to-move perspective as `evaluate()`. The build is behaviourally identical to the branch build
(0 of 10 positions differ, identical node totals), so this is instrumentation and not a change.

Opening, ranked by variance share of the static evaluation:

| term | sd | variance share | r against depth-4 search |
| --- | --- | --- | --- |
| mat_b | 109.6 | 30.7% | +0.082 |
| mat_n | 112.7 | 23.3% | +0.016 |
| mat_q | 43.2 | 15.3% | +0.011 |
| mat_p | 29.8 | 4.4% | +0.305 |
| mat_r | 36.7 | 2.9% | +0.102 |
| shield | 21.5 | -2.9% | -0.004 |
| pst_p | 15.1 | -2.6% | +0.142 |
| pst_n | 16.5 | -1.1% | +0.041 |
| mob_b | 13.7 | -1.1% | +0.043 |
| everything else | below 10 | below 1% each | below 0.3 in magnitude |

The material terms carry 77% of the opening's variance and are almost uncorrelated with what the
search concludes. Bishop and knight material alone carry 54% at correlations of +0.08 and +0.02.

Removal test on the opening (static sd 101.0, search sd 61.7, slope 0.184, r 0.301):

| terms removed | sd | r against depth 4 | slope |
| --- | --- | --- | --- |
| none | 101.0 | 0.301 | 0.184 |
| mat_b | 125.2 | 0.172 | 0.085 |
| mat_n | 133.7 | 0.214 | 0.099 |
| mat_b and mat_n | 68.5 | 0.288 | 0.259 |
| all material | 29.9 | 0.216 | 0.446 |

Removing either material term alone *raises* the dispersion, because bishop and knight material
offset each other in imbalanced positions; removing both drops the opening's static sd from 101.0
to 68.5, which is close to the search's own 61.7. So the opening's over-dispersion is a material
scaling problem and it is separable from the discrimination problem: the correlation barely moves
(0.301 to 0.288) when the scale is fixed, so scaling material alone would not make the opening
eval informative. Pawn material is the exception among material terms, correlating +0.305 in the
opening where bishop and knight material correlate near zero.

Middlegame and endgame for reference: middlegame is dominated by mat_q (48.0% share, r +0.464) and
mat_b (14.8%, +0.201); endgame by mat_q (37.4%, +0.520), mat_r (21.0%, +0.357) and mat_p (14.4%,
+0.386), with passed pawns at 4.6% and r +0.358. Nothing in those phases is both large and
uninformative the way bishop and knight material is in the opening.

Raw data: tools/results/eval_terms_by_phase_3800pos.jsonl.

### Check: is the near-zero correlation on bishop material a bug?

No. The term is computed correctly; the low correlation is a mechanical consequence of how the
material terms pair up, not a mis-scoring.

Evidence, from the 100 opening positions with the largest |mat_b| and the 100 with the largest
|mat_n| (full listing in tools/results/eval_material_check_200pos.txt):

- Sign and magnitude: 0 mismatches between each material term and the actual piece count from the
  side to move, across all 1,299 opening positions, not just the 200 extremes.
- Piece counts: 0 positions with an impossible count (no promotion artefacts, no missing pieces).
- Pairing: 151 of the 200 extremes are bishop-for-knight trades, where mat_b and mat_n carry
  opposite signs and cancel. 135 of the 200 have a net material sum within 50cp of zero while
  carrying a +/-330 term. The individual terms are large precisely because they are two halves of
  one trade.
- Information: correlation with the depth-4 search score in the opening is +0.082 for mat_b and
  +0.016 for mat_n, but +0.256 for the material sum. The signal is in the sum, and the sum is
  small.
- Compensation: of the 71 opening positions with a genuine material imbalance of 300cp or more, 27
  (38%) have the search score on the opposite side of zero. A bishop down with the search saying
  better is the search finding real compensation, which is what a shallow static eval cannot see.

So the opening's weak correlation is not a scoring bug. What remains true is the earlier finding:
the material sum's dispersion (sd 93.5) is still wider than the search score's (61.7) and its
correlation is only +0.256, so the opening needs both a material scale adjustment and the missing
terms. Neither is a bug fix.

## The same phases against Stockfish instead of our own search

Every number above used our own depth-4 search as the reference, which risks calibrating the
evaluation against our own shallow mistakes. Same 3,292 positions (mate scores excluded), now with
Stockfish as the reference: Stockfish's score at fixed depth 14, and Stockfish's own static
evaluation. bias is mean(reference - ours), side-to-move perspective.

| phase | pairing | r | mae | bias | slope | sign wrong |
| --- | --- | --- | --- | --- | --- | --- |
| opening | our static vs SF d14 | 0.241 | 112.1 | +40.7 | 0.44 | 38.7% |
| opening | our static vs SF static | 0.465 | 82.0 | +7.3 | 0.72 | 32.3% |
| opening | our d4 vs SF d14 | 0.693 | 88.4 | +20.3 | 1.88 | 23.8% |
| middlegame | our static vs SF d14 | 0.763 | 263.1 | +62.8 | 1.20 | 16.4% |
| middlegame | our static vs SF static | 0.801 | 201.3 | +30.6 | 1.04 | 13.6% |
| middlegame | our d4 vs SF d14 | 0.875 | 209.0 | +23.8 | 1.25 | 7.9% |
| endgame | our static vs SF d14 | 0.829 | 325.7 | +56.2 | 1.38 | 4.4% |
| endgame | our static vs SF static | 0.913 | 169.9 | +19.2 | 0.85 | 2.8% |
| endgame | our d4 vs SF d14 | 0.884 | 241.9 | +15.3 | 1.21 | 0.7% |
| all | our static vs SF d14 | 0.787 | 219.3 | +52.7 | 1.28 | 20.2% |
| all | our d4 vs SF d14 | 0.874 | 170.0 | +20.5 | 1.22 | 11.0% |

Standard deviations, which explain most of the slopes: opening our static 92, our d4 62, SF d14
168, SF static 141. Middlegame 331, 364, 518, 428. Endgame 546, 664, 906, 507.

Three conclusions. First, our depth-4 search agrees with Stockfish's depth-14 well enough that the
earlier phase conclusions stand: r 0.874 and 11.0% sign disagreement overall. It is not measuring
our own noise. Second, in the opening that agreement is much weaker - r 0.693 and 23.8% sign
disagreement - so opening conclusions drawn against our own search were partly measuring our
search, and the honest opening figure against a strong reference is worse, not better: r 0.241 and
38.7% sign disagreement. Third, our scores are compressed relative to Stockfish's at every phase
(sd 62 against 168 in the opening), which is a scale difference in the output rather than an error,
and it is why the regression slopes sit between 1.2 and 1.9.

The 55 opening positions with a genuine material imbalance of 300cp or more, checked against the
strong reference: our depth-4 puts the materially weaker side ahead in 21 (38%), Stockfish at depth
14 does so in 20 (36%). The compensation is real, not a depth-4 artefact.

Raw data: tools/results/eval_stockfish_reference_3495pos.jsonl.

### Correction: the static evaluation is compressed, not over-dispersed

The phase analysis earlier in this file called the opening eval "over-dispersed" because its
standard deviation (101) exceeded that of our own depth-4 search score (62). That reading is an
artefact of the reference. Our own search compresses the range it reports, so comparing the eval
to it inverts the direction of the scale fix.

Against Stockfish the picture is the opposite. Static evaluation standard deviations: opening ours
92 against Stockfish's own static eval at 141; middlegame 331 against 428; endgame 546 against 507.
And the reference that matters for a scale fix is Stockfish's static eval, since that is the same
kind of object.

So the static evaluation is compressed, not over-dispersed, in the opening and the middlegame: it
understates the size of an advantage rather than exaggerating it. The earlier table in this file
should be read with that correction; anyone reading it alone would draw the opposite conclusion
about which way the scale needs to move.

### Prepared, not run: development term

src/eval.c carries a development feature, `F_DEVELOP`, counting minors still on their home squares
and scoring the difference (opponent minus own) at `DEVELOP_W` centipawns each, with `DEVELOP_W` a
compile-time define and default 8. No other eval change is in this commit.

Verified inert at zero before anything else: with `-DDEVELOP_W=0` the build is behaviourally
identical to the branch build, 0 of 10 positions differing at depth 10 and node totals identical at
8,628,155. The feature value itself was checked directly: starting position 0, after 1.Nf3 +8.

Fixed-depth cost, ten positions, depths 10 and 11, term at 0, 4, 8, 12, 16:

| value | nodes d10 | nps d10 | nodes d11 | nps d11 | score/move diffs |
| --- | --- | --- | --- | --- | --- |
| 0 | baseline | baseline | baseline | baseline | 0/10 |
| 4 | -9.4% | +0.3% | +6.4% | -0.7% | 6/10 and 5/10, up to 34cp |
| 8 | +2.4% | +0.6% | +25.4% | +0.3% | 6/10, up to 34cp |
| 12 | -6.7% | +0.7% | +5.4% | -0.8% | 5/10, up to 34cp |
| 16 | -1.4% | -0.1% | +6.4% | +0.7% | 6/10, up to 34cp |

The cost axis is what this term was chosen for and it holds: nodes per second move by less than 1%
at every value, against the 12 to 16% that the futility family cost. The node column is not a
screen here and should not be read as one - an eval change reshapes the tree, so fixed-depth node
counts bounce between -9% and +25% with no trend in the value. For eval changes only the NPS cost
and a match result mean anything.

### Eval screening protocol

For evaluation changes there are two gates, not three: nodes per second, which is cheap and
reliable, then a clock match. Node count at fixed depth is not a screening metric for an eval
change. The evidence is in the table above: the same term at 4, 8, 12 and 16 gives -9.4%, +2.4%,
-6.7% and -1.4% at depth 10 and +6.4%, +25.4%, +5.4% and +6.4% at depth 11, with no trend in the
value. An eval change reshapes the tree, so that column is noise, and screening on it would pick
nonsense. This applies to eval changes only; for search changes node count at fixed depth is still
the right screen.

Sweep range for the development term stays 4, 8, 12 and 16, with 10 as the chosen candidate for
the first match (A = DEVELOP_W 0, B = DEVELOP_W 10, 0.1 s a move, both colours, same book).

## Gate 0: the development term fails before any match

Gate 0 is the cheap pre-match check: correlation of our static eval against Stockfish's static
eval, per phase, on the same 3,495 sampled positions. Thirty seconds of work against hours of
match time. Baseline and the phase-tapered development term, which is `DEVELOP_W * undeveloped
minors * (phase / 256)` and therefore full strength in the opening and zero in the endgame:

| DEVELOP_W | opening r | middlegame r | endgame r | opening r against SF depth 14 |
| --- | --- | --- | --- | --- |
| 0 (baseline) | 0.465 | 0.806 | 0.918 | 0.241 |
| 15 | 0.464 | 0.808 | 0.918 | 0.241 |
| 30 | 0.456 | 0.809 | 0.918 | 0.238 |
| 60 | 0.424 | 0.812 | 0.918 | 0.222 |
| 120 | 0.344 | 0.814 | 0.918 | 0.181 |

The term moves the opening correlation by -0.001 at its design value of 15, against a +0.01
threshold, so the match is skipped under the rule. It is not that the term is inert: it is active
in half the opening positions with a mean absolute contribution of 7.9cp, which is small against
the eval's opening sd of 92. What is decisive is the direction - every weight above 15 makes the
agreement worse, and at 120 it is 0.12 worse. Counting minors on their home squares is
anti-correlated with what Stockfish's static evaluation rewards in the opening, so the term would
have to be wrong in the same direction as the reference to help, and it is not.

Default is therefore 0: the term is inert, and it is kept behind the define so the measurement can
be repeated. The build is behaviourally identical to the branch build, 0 of 10 positions differing
at depth 10 with identical node totals.

## Two corrections and one hypothesis

**The "35% accuracy loss" was never a measured error rate.** What was measured is a conversion
curve: 65% of the futility node saving converts under a node limit and 31% converts on the clock.
The false-cutoff rates, measured directly, were 0.0024% at depth 1 and at worst 0.17%. The 35%
figure should not be read as a decision-error rate anywhere in this file.

**Reweighting the mobility constants costs no nodes per second.** The mobility function already
runs, so changing its weights is free at the per-node level, unlike adding a new term. That puts it
anywhere in the queue rather than last, and the queue order depends on it.

**Hypothesis, not a finding:** the search rungs (futility and the rest) should be re-tested once
the static evaluation is less compressed, on the theory that a sharper eval gives the pruning a
better signal to work with. Nothing has been measured on this; it is recorded so it is not lost.

## Gate 0 grid: mobility reweighting

Same 1,272 opening positions, r of our static eval against Stockfish's static eval, with the mean
absolute contribution of the mobility terms in the opening so it is clear the term is firing. The
current constants are 3, 3, 2, 1 cp per square for knight, bishop, rook, queen. There is no pawn
mobility term in this evaluation, so "pawn mobility excluded" is the baseline, not a variant.

| variant | opening r | vs SF d14 | middlegame r | endgame r | mean abs mobility |
| --- | --- | --- | --- | --- | --- |
| mobility removed | 0.453 | 0.232 | 0.805 | 0.918 | 0.0 |
| current (x1) | 0.465 | 0.241 | 0.806 | 0.918 | 10.95 |
| uniform x1.25 | 0.466 | 0.243 | 0.806 | 0.918 | 13.7 |
| uniform x1.5 | 0.467 | 0.244 | 0.807 | 0.918 | 16.4 |
| uniform x2.0 | 0.466 | 0.245 | 0.808 | 0.918 | 21.9 |
| N/B x1.5, R/Q x0.75 | 0.468 | 0.244 | 0.807 | 0.918 | 15.35 |
| N/B x2.0, R/Q x1.0 | 0.468 | 0.245 | 0.808 | 0.918 | 20.46 |
| uniform x3.0 | 0.460 | 0.244 | 0.809 | 0.918 | 32.9 |
| uniform x4.0 | 0.450 | 0.240 | 0.810 | 0.918 | 43.8 |

Ranking: N/B x1.5 with R/Q x0.75 and N/B x2.0 with R/Q x1.0 tie at 0.468, then uniform x1.5 at
0.467, then x1.25 and x2.0 at 0.466. Against Stockfish depth 14 the order is the same, best 0.245
against the baseline 0.241, so this is not an artefact of the static proxy.

None of them reaches the +0.01 gate. The reason is visible in the table and is a calibration issue
with the gate rather than with the term: removing mobility entirely costs 0.012 of opening
correlation, so the whole dynamic range of this term is about 0.015, and a +0.01 threshold asks a
reweighting to recover two thirds of the entire range. A new term can clear that bar; a
reweighting of an existing term structurally cannot, because the term is already in the sum and its
contribution is already partly represented.

What the grid does say, within its resolution: the current constants sit about 0.003 below the
best point, the optimum is a mild increase concentrated in knights and bishops, and the curve is
flat between x1.25 and x2.0 and falls away beyond x3. That is a real but small improvement, and it
is the kind of thing only a match can price.

Defaults are unchanged at 3, 3, 2, 1 until a variant is chosen. Compile-time defines MOB_N, MOB_B,
MOB_R, MOB_Q are in place for the grid and reproduce the current build exactly at their defaults
(0 of 10 positions differ at depth 10, identical node totals).

Development term, for the record: rejected by Gate 0 at every weight, opening r 0.465 at 0, 0.464
at 15, 0.456 at 30, 0.424 at 60, 0.344 at 120, the reason being that Stockfish captures development
through mobility and space rather than through a home-square count, so an explicit count pushes
against it. DEVELOP_W stays at 0 and the term stays behind the define so the measurement can be
repeated.

### Mobility reweighting adopted, unproven

Constants moved from 3, 3, 2, 1 to 4.5, 4.5, 1.5, 0.75 for knight, bishop, rook and queen: the
N/B x1.5 with R/Q x0.75 variant, which tied for the best Gate 0 correlation on both references
(0.468 against 0.465 baseline against Stockfish's static eval, 0.244 against 0.241 against
Stockfish depth 14). It redistributes rather than scales, so the overall eval spread stays near
where the pruning thresholds are calibrated.

This is an unproven, directionally supported change and not a measured gain. No match has been run
on it and Gate 0 cannot validate a reweighting: the whole mobility term accounts for only 0.012 of
the opening correlation (0.465 with mobility, 0.453 without), so the entire dynamic range of the
term is about 0.015 and a +0.01 gate is unreachable by construction for a change to its weights.

### What the gate taught us about the evaluation's vocabulary

Three results from the same 1,272 opening positions, against Stockfish's static eval:

| change | opening r |
| --- | --- |
| mobility removed entirely | 0.453 |
| current constants | 0.465 |
| best reweighting (N/B x1.5-2.0) | 0.468 |
| development term at its best weight | 0.464 at 15, falling to 0.344 at 120 |

Removing mobility costs 0.012, a new term moved it by zero, and reweighting moved it 0.003. The
non-material terms collectively explain almost nothing of what Stockfish's evaluation measures.
That is the missing-vocabulary conclusion reached from a second direction, and it says reweighting
is not the lever: the lever is adding terms that measure something the current set does not
measure at all.

Gate 0 compares deltas, not absolute levels, because Stockfish's static eval is itself a neural
network and a handcrafted evaluation has a ceiling on how close it can get. The number that matters
is how much a change moves the correlation, never what the correlation is.

## King safety: implemented, fails both gates, not taken to a match

Implemented inside the existing mobility loop as specified: the mobility function counts how many
of a piece's attacked squares fall in the 3x3 zone around the enemy king, the main scan accumulates
a weighted attacker count per side (queen 4, rook 3, minor 2), and the difference is scored at
`KINGSAFE_W` with a `phase / 256` taper. No second pass over the board and no separate attack
table. The king squares are found in a short pre-scan because a piece can be reached before the
king in the main scan.

Inert at zero as required: 0 of 10 positions differ at depth 10 with identical node totals.

Gate 0, opening r against Stockfish's static eval, baseline 0.468 (the reweighted mobility build):

| KINGSAFE_W | opening r | vs SF d14 | middlegame r |
| --- | --- | --- | --- |
| 0 | 0.468 | 0.244 | 0.809 |
| +4 | 0.460 | 0.235 | 0.809 |
| +8 | 0.451 | 0.227 | 0.810 |
| +15 | 0.433 | 0.210 | 0.811 |
| +25 | 0.404 | 0.187 | 0.811 |
| +40 | 0.359 | 0.153 | 0.808 |
| -8 | 0.479 | 0.258 | 0.810 |
| -15 | 0.483 | 0.268 | 0.811 |
| -25 | 0.479 | 0.276 | 0.809 |

Positive weights make the agreement monotonically worse. Negative weights improve it, up to +0.015
in the opening and +0.024 against Stockfish depth 14, which would clear the gate - but a negative
weight means the evaluation is rewarding the side whose king is under attack, which contradicts
what the term is supposed to measure. The raw feature correlates -0.093 with Stockfish's static
eval in the opening and +0.102 with ours, so the negative weight is fitting a real but inverted
signal rather than a bug in the sign handling.

The cost gate fails too, and independently: nodes per second fall 8.3% at depth 10 and 7.1% at
depth 11 with the term inert, purely from the pre-scan and the extra branches in the mobility loop,
and 15.7% at weight 15 where the 3x3 zone test runs inside the ray loop. That is in the same range
as the static evaluation call that the futility family pays for.

So it is not ready for a match on either gate, and adopting the negative sign would be adopting a
term whose meaning contradicts its name on the strength of a -0.09 correlation. The formulation is
what needs fixing: attacker count with no defender count, no open-line test and no king-exposure
test is close to a count of how many pieces a side has pushed forward, which in the opening
correlates with overextension rather than with danger. The cost also needs fixing before it is
worth measuring - a bitmask for the king zone instead of four comparisons per attacked square.

Default stays 0. The term is behind the define and the build is unchanged in behaviour.

## Regressing Stockfish's static eval on all our terms at once

The valid version of the decomposition: one linear model per phase, Stockfish's static eval as the
response, all 24 term contributions as regressors, on the same 3,495 positions. R squared is the
ceiling for any linear reweighting of the terms we already have; the implied correlation is what
such a reweighting could reach against that reference.

| phase | R2 in-sample | implied correlation | current correlation | held-out correlation |
| --- | --- | --- | --- | --- |
| opening | 0.357 | 0.598 | 0.468 | 0.578 against 0.475 |
| middlegame | 0.723 | 0.850 | 0.806 | 0.850 against 0.823 |
| endgame | 0.874 | 0.935 | 0.918 | 0.925 against 0.918 |

Held-out figures are a split-half fit: weights fitted on half the positions and scored on the other
half, with the current weights scored on the same half. They hold, so this is not in-sample
overfitting.

The answer to the question is that our weights are wrong, and the opening is where they are most
wrong: 0.468 against a reachable 0.578 held-out, a gap of about 0.10, against 0.027 in the
middlegame and 0.007 in the endgame. The term set is not the binding constraint in the opening.
It is near its own optimum in the endgame.

Fitted weights against current, opening, with each term's squared semi-partial correlation (its
unique contribution, which is the correct version of the earlier decomposition attempt):

| term | fitted | current | unique R2 |
| --- | --- | --- | --- |
| mat_n | 209.9 | 320 | 0.0625 |
| mat_p | 140.4 | 100 | 0.0570 |
| mat_r | 424.4 | 500 | 0.0379 |
| pst_kmg | 8.8 | 1.0 | 0.0251 |
| shield | -0.84 | 1.0 | 0.0114 |
| pst_r | -12.7 | 1.0 | 0.0099 |
| passed | 2.5 | 1.0 | 0.0091 |
| mat_b | 253.9 | 330 | 0.0078 |
| doubled | -36.0 | -12 | 0.0077 |
| mat_q | 237.6 | 900 | 0.0043 |

Middlegame and endgame, where the same exercise says something different: middlegame wants mat_q
699 (not 900), mat_r 329 (not 500), mob_r 14.3 (not 1.5), mob_q 9.3 (not 0.75) and bishoppair 124
(not 30); endgame wants doubled +104 (not -12), isolated -64 (not -15) and passed 2.6 (not 1.0).

Read with care, and these are the reasons it is a candidate and not an answer. The fit is
unconstrained, so several terms move together and the individual values are not identified
separately; a single global weight cannot express what the per-phase fits ask for, so a fitted set
would have to be phase-tapered to use this; and agreeing with Stockfish's static eval is not the
same as playing better, which only a match can settle. The fitted weights are not applied and no
default was changed.

## King safety, second formulation

Rebuilt as ordered: defender count in the king zone, the attacker count now being attackers minus
defenders so that overextension is penalised rather than rewarded; an intact pawn shield divides
the result, so a king behind three pawns is not scored as if naked; and the open-line test is
inherent in the ray traversal, since a zone square reached by a slider is always reached along an
unblocked line. Cost work: the zone is a bitmask built once per evaluation and tested with one shift
and one and per attacked square, the pre-scan is gone (the king squares are already cached on the
position), and the whole zone path compiles out at weight zero.

Gate 0, opening r against Stockfish's static eval, baseline 0.468:

| KINGSAFE_W | opening r | vs SF d14 |
| --- | --- | --- |
| 0 | 0.468 | 0.244 |
| 4 | 0.473 | 0.248 |
| 8 | 0.475 | 0.251 |
| 15 | 0.472 | 0.252 |
| 25 | 0.455 | 0.247 |
| 40 | 0.417 | 0.230 |

The feature now correlates positively with the reference: the best weight is 8, worth +0.007 in the
opening and +0.007 against Stockfish depth 14, which is the 0.005 to 0.01 tier rather than the
0.01 tier. Nodes per second: +2.5% at depth 10 and +2.1% at depth 11 with the term inert (the
bitmask path is cheaper than the old comparison path it replaced), and -10.0% / -9.0% at weight 8
where the zone test runs in the ray loop.

Default stays 0. It is not applied and no match has been run.

## Gate tiers

Three tiers, because the cost is the match and not the measurement: a delta of 0.01 or more gets a
full match, 0.005 to 0.01 gets a short 400 to 600 game match that continues only if clearly
positive, and below 0.005 is skipped.

## Constrained weight fit

The unconstrained fit is unusable: it returns a queen value of 238 against a rook of 424, a
negative shield weight, and minors at 210 and 254. Those are multicollinearity artefacts, not
findings, and applying them would have the engine trading its queen for a rook. Recorded here
because it is exactly the kind of result that looks like a win and destroys the engine.

The constrained version holds material fixed at its current values, where the collinearity bites and
where we already know the numbers are approximately right, and fits the seventeen non-material terms
with explicit bounds: each weight is confined to between a quarter and four times its current value,
with its sign preserved. Held-out figures are a split-half fit, with the current weights scored on
the same half.

| phase | current, held out | constrained fit | unconstrained ceiling |
| --- | --- | --- | --- |
| opening | 0.448 | 0.514 | 0.578 |
| middlegame | 0.817 | 0.844 | 0.850 |
| endgame | 0.924 | 0.925 | 0.935 |

About two thirds of the opening gap survives the constraint, all of the middlegame gap, and none of
the endgame gap. The opening is worth +0.066 of held-out correlation and costs zero nodes per
second, because it is constants only.

Fitted non-material weights, opening, ranked by movement, with several terms sitting on a bound
which is itself informative:

| term | fitted | current |
| --- | --- | --- |
| pst_kmg | 4.00 (bound) | 1.00 |
| passed | 3.84 | 1.00 |
| doubled | -32.4 | -12.0 |
| pst_p | 1.79 | 1.00 |
| shield | 0.25 (bound) | 1.00 |
| pst_r, pst_q, pst_keg | 0.25 (bound) | 1.00 |
| mob_q | 0.19 (bound) | 0.75 |
| mob_n | 1.13 (bound) | 4.50 |
| tempo | 15.03 | 10.0 |
| bishoppair | 40.5 | 30.0 |
| mob_b | 3.13 | 4.50 |
| pst_n | 1.27 | 1.00 |
| isolated | -16.2 | -15.0 |
| pst_b | 0.94 | 1.00 |
| mob_r | 1.57 | 1.50 |

The middlegame and endgame fits ask for different things again - middlegame wants tempo 40, mob_r
6.0, bishoppair 110 and pst_q 4.0, endgame wants isolated -60 and pst_keg 3.66 - so a single global
set cannot serve all three and any adopted set needs a phase taper to be usable.

Three reasons this is a candidate and not an answer: it is fitted against Stockfish's static eval,
which is not the same as playing better; many terms sit on their bounds, so the fit wants to move
further than the bounds allow and the numbers are bound-limited rather than converged; and the
per-phase disagreement means the taper is a design decision, not a fitted quantity.

Nothing is applied. Defaults are unchanged.

King safety is shelved rather than rejected: the second formulation fixed the sign and the feature
now correlates positively with the reference, but it costs 10% nodes per second at weight 8 for
+0.007 of correlation, which is the futility family's cost order, and the whole lesson of this work
is that per-node cost eats the conversion. It stays in the tree at weight 0 and we return to it if
the weight set does not pay.

Correction, 21 December: the cost figure in the paragraph above is inflated and the shelving
decision was made on it. It used 119 Elo per doubling, which is this engine's own early measured
scaling, and 10% of nodes per second is 0.152 doublings, so it produced about -18. A doubling of
search speed is worth roughly 50 to 70 Elo, not 119, and on that figure 10% of NPS is about -5 to
-7 Elo, or -7.6 to -10.6 if the 10% is converted exactly to 0.152 doublings. The corrected range is
therefore -5 to -11 depending on which conversion is used, and what matters for the decision is that
attack maps cost well under 11 Elo at weight 8 rather than 18. Attack maps come back as the next
feature after the attribution match.

## Bound sensitivity

Same split-half held-out setup, three bound regimes on the seventeen non-material terms, material
still held fixed:

| bounds | opening | middlegame | endgame |
| --- | --- | --- | --- |
| current weights | 0.448 | 0.817 | 0.924 |
| 0.25 to 4x, sign kept | 0.514 | 0.844 | 0.925 |
| 0 to 8x, sign kept | 0.528 | 0.845 | 0.926 |
| -8 to 8x, sign free | 0.543 | 0.845 | 0.930 |
| unconstrained ceiling | 0.578 | 0.850 | 0.935 |

The bounds cost about 0.029 of opening correlation, and freeing the sign buys another 0.015 on top.
So the earlier set was bound-limited rather than converged. Middlegame and endgame are insensitive
to all of it. The sign-free variant is not adopted even though it scores best, for the same reason
the unconstrained fit was rejected: it can invert terms, and a term whose sign contradicts its
meaning cannot be maintained by anyone reading the code later.

## Phase-tapered weight set, built and measured as a binary

One commit, three fitted weight sets (the 0 to 8x sign-kept variant, since it keeps every term's
meaning), blended by fullmove number: the opening set at full strength to move 8, blended into the
middlegame set by move 16, then into the endgame set between moves 40 and 60. Material is unchanged
in all three sets, as in the fit. Behind `-DTAPER_WEIGHTS`, off by default.

Gate 0 run on the build itself, on the held-out half, which is the number that matters because a
taper is not the same thing as three separate fits:

| phase | current | tapered build | per-phase fit in isolation |
| --- | --- | --- | --- |
| opening | 0.448 | 0.517 | 0.528 |
| middlegame | 0.817 | 0.850 | 0.845 |
| endgame | 0.924 | 0.928 | 0.926 |
| all | 0.851 | 0.873 | - |

The taper keeps essentially all of the per-phase gain: +0.069 in the opening, +0.033 in the
middlegame, +0.004 in the endgame, +0.022 overall. Cost: nodes per second fall 2.3% at depth 10 and
1.9% at depth 11, which is the blended weight vector costing two extra multiplies per feature; nodes
to reach the same depth fall 9.4% and 10.8%, which is not a screening signal for an eval change and
is recorded only for completeness.

The weight findings, stated plainly because they are the first actionable eval result here: the king
middlegame PST wants four times its current weight and sat on the bound even at 4x, passed pawns
want 3.8 times, doubled pawns want -32 against -12, and the rook, queen and king-endgame PSTs want
to be near zero, which suggests they carry little useful signal and may be harmful.

The caveat, next to the candidate and not in a footnote: this is correlation with Stockfish's static
eval, not playing strength. Texel tuning to game outcomes already returned nothing in this project,
so a match is the only thing that settles whether any of it converts.

## Clock match at 600 games: the gain is not depth

A is the current build, B is the same source with `-DTAPER_WEIGHTS`, 0.1 s a move, both colours,
same book, one row per game.

| metric | A | B |
| --- | --- | --- |
| games | 603 | 603 |
| score | 48.7% (158 W, 271 D, 174 L) | 51.3% |
| modeled Elo | -9.2 | +9.2, 1 sigma 10.5, 95% -11.4 to +29.8 |
| LLR | +0.31 | |
| draw rate | 44.9% | |
| mean game length | 106.7 plies | |
| nodes per move | 107,795 | 106,563 |
| depth per move | 9.61 | 9.32 |

A as white scored 49.2%, as black 48.2%, so there is no colour asymmetry in it.

The mechanism, which is the part worth keeping: the paired per-game depth difference B - A is
-0.304 plies with a 1 sigma of 0.018. B is a third of a ply shallower at the same time control, and
consistently so, not by scatter. B is ahead on score anyway, so whatever the taper buys it buys by
better move selection at equal depth, not by searching further. That contradicts what we expected:
the reason to buy opening correlation was to arrive at the middlegame in better shape, and a
tapered eval that searched less should have lost ground, not gained it.

The ply-24 split points the same way. Mean eval at ply 24 from A's side is +23 cp in games A was
white and +4 cp in games A was black, so A is about 13 cp ahead at ply 24 on its own eval. Of the
602 games that carry a ply-24 eval, 301 were level there (|eval| <= 50 cp), and in those A scored
48.2%, a modeled +12.7 for B. The gain sits in the games that were level at ply 24, meaning after
the opening, while the opening was where correlation moved most (+0.069 held-out). Opening
correlation did not produce an opening gain. Stated plainly rather than smoothed over, because the
next candidate should be judged on the phase it actually changes, not on the phase that looks best
in the correlation table.

No decision is taken here: the rule was to checkpoint at 600 and decide at 1200.

## Prepared, unbuilt: hoist the taper blend out of the feature loop

The current code blends per feature, inside the loop:

```c
for (int i = 0; i < NFEAT; i++)
    s += f[i] * (wo * w_open[i] + wmi * w_mid[i] + we * w_end[i]);
```

That is two extra loads and three extra multiplies per feature, 24 features, on every eval call, and
it is where the 2.3% NPS and the 0.30 plies go.

The change: blend once per fullmove number instead of once per eval. Build a static table at init,
`taper_w[NTAPER][NFEAT]` with NTAPER 201 and the fullmove number clamped into it, from the same
three weight sets and the same ramps, then read plain constants:

```c
const double *w = taper_w[fm > NTAPER - 1 ? NTAPER - 1 : fm];
for (int i = 0; i < NFEAT; i++) s += f[i] * w[i];
```

The inner loop becomes the default path exactly. The table is 201 x 24 doubles, 38.6 KB of
read-only data, of which one 192-byte row is touched per eval, the same 192 bytes the current
version reads from the three tables.

Expected cost: nothing measurable. One indexed load and one clamp per eval call, and the loop body
is the baseline loop body. Predicted recovery is the full 2.3% NPS, about 0.30 plies, which at this
engine's measured rate (a doubling of nodes is worth about 119 Elo) is 3 to 4 Elo of modeled cost,
so the refactored build should land 3 to 7 modeled Elo above the current taper build with no eval
change at all.

Verification before any match, in this order: eval output over 1,000 positions must be bit-identical
to the current `-DTAPER_WEIGHTS` build, which is what proves it is a pure refactor; fixed-depth node
counts must then match that build exactly; only then a clock match of refactored against current
taper, which should return the recovered cost and nothing else. The default path does not change
either way, and the taper stays behind the define.

Left unbuilt until the 1200-game decision so the machine stays clean for the match.

## Clock match at 1200 games: stop and report

The rule set before the match was: at 1200 games, B at 54% or better continues, 52.5 to 54% extends
to 1800, 51 to 52% stops and reports, below 51% stops and reports rejected. B finished at 51.8%,
so the match stops here and this is the report. Nothing was run alongside it and no variant was
tried.

| metric | A | B |
| --- | --- | --- |
| games | 1200 | 1200 |
| score | 48.2% (319 W, 518 D, 363 L) | 51.8% |
| modeled Elo | -12.7 | +12.7, 1 sigma 7.6, 95% -2.1 to +27.6 |
| LLR | +0.90 | |
| draw rate | 43.2% | |
| mean game length | 106.8 plies | |
| nodes per move | 108,504 | 107,555 |
| depth per move | 9.56 | 9.27 |

Colour split: A scored 48.7% as white and 47.7% as black, so the result is not a colour artefact.
The 1 sigma of 7.6 is computed from the observed game-score variance, which accounts for the 43%
draw rate; the plain binomial approximation that ignores draws gives 10.0, and either way the
interval contains zero.

The mechanism holds at 1200 games and is the part worth carrying forward. B searches 0.29 plies
shallower per move, measured per game as -0.300 with a 1 sigma of 0.012, at 0.9% fewer nodes per
move, and still scores above even. So the taper's gain is better move selection at equal depth, not
more search, and the 2.3% NPS cost has been paid out of search depth and not yet given back.

The ply-24 split sharpens it:

| | value |
| --- | --- |
| mean eval at ply 24, A's side, A white | +23 cp |
| mean eval at ply 24, A's side, A black | +11 cp |
| games level at ply 24 (n = 600) | A 46.5% (147 W, 264 D, 189 L), modeled +24.4 for B |

A is about 17 cp ahead at ply 24 on its own eval, on average, and B's whole edge lives in the 600
games that were level there: 53.5% for B in those, against 48.2% overall for A. The opening was where
held-out correlation moved most (+0.069) and it did not produce an opening gain; the gain shows up in
the games that survive the opening level.

What this does and does not establish. It does not establish that the taper is worth its cost: the
interval spans -2.1 to +27.6 modeled Elo, so the honest reading is "positive, unresolved". It does
establish where the effect is, and it makes the cost the obvious next thing to remove, because the
refactor described above returns about 0.30 plies with no eval change, which is 3 to 4 modeled Elo
at this engine's measured rate.

The taper stays behind `-DTAPER_WEIGHTS` and off by default. No default is changed and nothing is
merged. Rows and log are in `tools/results/taper_clock_1200.jsonl` and `.log`; the 600-game
checkpoint rows are the first 603 rows of the same file.

## The hoist: built, verified identical, and slower, so not committed

The change was a static table `taper_w[201][NFEAT]` built once at init from the same three weight
sets and the same ramps, with `evaluate()` reading one row and running the baseline loop. Same
define, default path untouched.

Verification first, because a refactor has to be identical before its speed means anything:

- Eval output is bit-identical to the blend-in-loop build on all 3,800 positions of the phase
  sample, in both the taper and the default configuration, zero differing strings. It is also
  identical across a fullmove sweep of 21 values from 1 to 300 on four base positions, which is the
  range the table has to cover.
- Search is identical too. In the configuration the match ran, the hoisted build reproduces the
  match binary node for node, score for score and best move for best move on the first six positions,
  and a fresh rebuild of the pre-hoist source gives exactly the same numbers again. So nothing but
  the weight lookup moved.

It is slower anyway. Interleaved measurements, median of the reps:

| depth | default, no taper | taper blended in loop | taper hoisted table | hoist vs blend |
| --- | --- | --- | --- | --- |
| 10, 12 positions, 4 reps | 1,763,755 nps | 1,720,753 (-2.44%) | 1,707,509 (-3.19%) | -0.77% |
| 11, 12 positions, 4 reps | 1,621,135 nps | 1,629,790 (+0.53%) | 1,598,866 (-1.37%) | -1.90% |

The reason is cache, not arithmetic. The three weight arrays are 576 bytes and stay in L1 for the
whole search. The table is 38.6 KB, and the search walks through a different 192-byte row for every
fullmove number it visits, so the rows it wants are usually not resident. Two loads and three
multiplies per feature are cheaper than the misses. The assumption behind the plan, that a table
lookup is cheaper than a blend, was wrong, and it is written down here because it is the kind of
thing that gets tried twice. Not committed.

## The taper's nodes per second cost, measured properly

Three interleaved measurements, all on the futility configuration the match ran, ratio of taper to
default:

| measurement | taper cost | 1 sem | 95% interval |
| --- | --- | --- | --- |
| fixed 200,000 nodes, 24 positions, 10 reps | 0.44% | 0.30% | -1.03% to +0.14% |
| depth 10, 20 positions, 4 reps | 0.09% | 1.75% | -3.51% to +3.34% |
| depth 11, 20 positions, 4 reps | 0.99% | 1.27% | -3.47% to +1.50% |

The taper costs about half a percent of nodes per second. The 2.3% at depth 10 and 1.9% at depth 11
recorded at match time were single fixed-depth runs and do not reproduce on a larger position set
with repetitions, so those two numbers are withdrawn.

## Correction: the 0.30 plies are behavioural, not a speed cost

A ply of depth costs roughly 1.5 to 2 times the nodes here. At half a percent fewer nodes per move,
a speed explanation accounts for about 0.005 to 0.01 plies, not 0.30: to lose a third of a ply to
speed the taper would have to cost 15% or more. So the depth difference is the new eval steering the
search into different, more expensive trees. It is part of the change rather than a toll paid for
it.

There is therefore no 0.30 plies to recover. The hoist would not have returned them even if it had
been faster, and the expected net for the taper is the measured +12.7 modeled Elo, not +16.

Two more things worth stating plainly rather than leaving implicit. The match binaries were built
with `-DFUTILITY`: building this source with `-DFUTILITY` reproduces both of them exactly on node
counts, scores and best moves, while a default build differs by about 25% nodes at fixed depth. So
the match ran on the futility configuration, not on the repo default, which remains futility off;
the A/B comparison is unaffected because both arms share the search, but the match's absolute numbers
describe the futility build. And in the fitted weight table, the term that wants four times its
weight is `pst_kmg`, the king middlegame PST, which sat on the bound even at 4x; `tempo` is a
different term and moved from 10 to 15.03.

Nothing is committed tonight beyond this record. The hoist is reverted, the taper stays behind
`-DTAPER_WEIGHTS` and off by default, no default is changed and nothing is merged.

## Confirming match at 400 games: the endgame regression and the two-set candidate

The confirming match is the default build against the same source with `-DTAPER_WEIGHTS`, futility
off on both, 0.1 s a move, 1600 games fixed length. At 400 games B is at 52.75%, modeled +19.1 with a
1 sigma of 13.3 and a 95% interval of -7.0 to +45.2, and the match continues. The splits matter more
than that number.

| split | games | A's score | modeled for B |
| --- | --- | --- | --- |
| reached non-pawn material at or below 13 | 203 (51%) | 56.9% | -48.2 |
| 100 plies or longer | 222 | 57.4% | -52.0 |
| under 60 plies | 34 | 22.1% | +219.3 |

So B wins short games and loses long endgames, and the overall +19 is the residue of the two.

The endgame regression is ours, not the fit's fault: the fitted endgame set zeroes mobility for
knights and bishops, the pawn and piece PSTs and isolated, so B plays endgames with almost no
positional terms. And we already had the number that said the endgame set was pointless. Endgame
held-out correlation against Stockfish's static eval: 0.924 at the current weights, 0.925 at 0.25 to
4x, 0.926 at 0 to 8x (the set actually used), 0.928 for the tapered build. That is +0.001 to +0.004,
against +0.033 in the middlegame and +0.069 in the opening. We fitted it because we could, not
because it was buying anything.

Candidate change, not built and not measured until this match finishes: the taper becomes two sets,
not three. Opening and middlegame fitted as they are now, endgame left at the original weights, with
the endgame blend simply not applied, so the middlegame set holds from move 16 on and `w_end` is
never used. Zero correlation cost against the measured data and it removes the regression entirely.

Two behavioural findings, both things a weight change should not normally produce, recorded next to
the numbers because anyone reading them later needs to see them:

- Queenside castling: A in 19 games (4.8%), B in 61 (15.2%). The taper more than triples it. That is
  the `pst_kmg` four-times weight showing up as a change of style.
- Game length: B wins short games at +219 modeled and loses long ones at -52 modeled.

If the final number comes out positive it is positive for the wrong reason.

## The queenside castling shift is a style change, not a defect

Split by whether the side castled queenside, from the confirming match. At 400 games and again at
587, which is all the games played when the question came up:

| sample | subset | games | score for that side | modeled |
| --- | --- | --- | --- | --- |
| 400 | B castled queenside | 61 | B 57.4% | +51.6 (1 sigma 35.1) |
| 400 | B did not | 339 | B 51.9% | +13.3 (1 sigma 14.4) |
| 400 | A castled queenside | 19 | A 55.3% | +36.7 (1 sigma 59.4) |
| 400 | A did not | 381 | A 46.9% | -21.9 (1 sigma 13.7) |
| 587 | B castled queenside | 88 | B 58.0% | +55.7 (1 sigma 29.3) |
| 587 | B did not | 499 | B 51.5% | +10.4 (1 sigma 11.7) |
| 587 | A castled queenside | 30 | A 48.3% | -11.6 (1 sigma 48.6) |
| 587 | A did not | 557 | A 47.5% | -17.5 (1 sigma 11.1) |

The control is the one that decides it: when A was the side castling queenside, B still scored 51.7%
over 30 games, against 52.5% over 557 games when A did not. A's queenside castling costs A nothing.

So the shift tracks B's good positions rather than causing bad ones, and `pst_kmg` at four times its
weight is not amplifying a defect. The claim recorded here is the narrow one: there is no evidence of
harm. This is association and not causation, and B may be castling queenside because it has already
found a better position, which is exactly why the narrow claim is the one worth keeping. Symmetrizing
`pst_kmg` and any refit are dropped on this evidence.

One limitation: the rows up to this point record queenside castling only, so "did not" above means
kingside castling and no castling together. Kingside tracking was added to the harness at this point
(6e14bd5), so the 800-game checkpoint can separate the three.

v2 is therefore one change and not two: the two-set taper, opening and middlegame fitted as they are
now, endgame rolled back to the original weights with the endgame blend not applied, nothing else
touched. That keeps the v2 match interpretable as a single change.

## Phase tapering: the phase factor enters once, and what the dilution actually is

The question raised was whether the taper applies the phase factor twice to features that already
carry it, so that at phase 128 the contribution would be `pst * 0.5 * 2.5` rather than the
`pst * 0.5 * 4` the fit intended. It does not, and the reason is in the code rather than in the
weights.

`eval_features` puts the phase factor in the feature: `f[F_PST_KMG] = pst[KING][rel] * (phase/256)`
and `f[F_PST_KEG] = pst_king_eg[rel] * ((256 - phase)/256)`. The taper blends the weights on the
fullmove number, with `g1 = clamp((fullmove - 8)/8)` and `e = clamp((fullmove - 40)/20)`, and phase
does not appear in the blend at all. So the contribution is `pst * (phase/256) * w_blend(fullmove)`:
the phase factor enters once, through the feature.

Effective multiplier on the raw PST, `(phase/256) * w_blend`, with the fitted weights `w_open`
8.0000, `w_mid` 3.6848, `w_end` 0.0000 for `pst_kmg` and 0.0000, 0.6398, 3.6882 for `pst_keg`:

| phase | pst_kmg, opening set | pst_kmg, middlegame set | pst_kmg, endgame set | pst_keg, middlegame set | pst_keg, endgame set |
| --- | --- | --- | --- | --- | --- |
| 128 | 4.00 | 1.84 | 0 | 0.32 | 1.84 |
| 200 | 6.25 | 2.88 | 0 | 0.14 | 0.81 |

The figure that prompted the question, `pst_kmg` at phase 128, is 1.84 in the middlegame set, not
1.25 and not 2.0. The 1.84 rather than 2.0 is not a lost factor: the fitted middlegame weight is
3.6848, not 4.0. The 4.0 in the earlier table is the bounded 0.25-to-4x fit; the set the build
carries is the 0-to-8x fit, where the opening weight went to the 8x bound and the middlegame weight
came out at 3.6848.

The honest dilution, recorded because it applies to every number this project has collected from the
taper: a weight equals a fitted set's value only when the blend sits fully on that set. At fullmove
20 the pst_kmg weight is exactly the middlegame value; at fullmove 50, halfway through the endgame
ramp, it is 1.84 and the effective multiplier at phase 128 is 0.92. Between moves 8 and 16, and again
between 40 and 60, every weight is a linear mixture of two fitted sets. So the +12.7 and the current
numbers describe a blend of the fits rather than any single fitted vector. That is a property of
tapering, not an error.

Consequence for the fix that was proposed: giving the already-phase-tapered features a constant
weight per set would not restore a lost factor of two, because there is none to restore. It would
replace the linear blend with a step and make the build disagree with the fit in a new way. Not
adopted.

## v3, named as a fallback and not built

v2 rolls `pst_keg` back from 3.6882 to 1.0, so the endgame loses the king activity the endgame fit
wanted, and it asks restoring mobility, the PSTs and isolated to compensate for more than it gives
up. If v2's endgames are still weak, v3 is: the original endgame weights for mobility, the PSTs and
isolated, with the fitted `pst_keg` of 3.6882 kept. Named here so it is a fallback rather than a
loose idea. Not built now and not folded into v2, because v2 has to stay a single change to be
interpretable.

## Confirming match at 800 games: the middle band converts, the long endgames do not

Default build against the same source with `-DTAPER_WEIGHTS`, futility off, 0.1 s a move, stopped at
800 games as instructed. 801 rows, checkpoint on the first 800.

| band | games | A's score | modeled for B |
| --- | --- | --- | --- |
| under 60 plies | 60 | 28.3% | +161.2 |
| 60 to 99 plies | 294 | 39.8% | +71.9 |
| 100 plies or longer | 446 | 55.2% | -36.0 |
| reached non-pawn material at or below 13 | 404 (50%) | 55.3% | -37.1 |

The 60 to 99 ply band is the one that answers the question the match was run to ask, because the
fitted weights are in force there at full strength: 294 games, A 39.8%, modeled +71.9 for B. In the
range where the fitted weights actually apply, they convert. Above 100 plies the sign flips, and that
band is 446 games, more than half the sample, which is where the endgame regression sits: draw rate
32% in the low-material games and A scoring 55.3% in them.

Overall: A 47.50% (207 W, 346 D, 247 L), B 52.50%, draw rate 43.2%, mean length 107.3 plies. Modeled
Elo for B +17.4, 1 sigma 9.3, 95% interval -0.8 to +35.5. A scored 46.4% as white and 48.6% as black.

| metric | A | B |
| --- | --- | --- |
| nodes per move | 123,875 | 123,467 |
| depth per move | 9.11 | 8.77 |

Paired per-game depth difference B - A is -0.351 plies at 1 sigma 0.014, so the third-of-a-ply gap
holds at 800 games on the default build. Ply-24: A is +11 cp ahead when white and +6 cp when black,
and the 378 games level at ply 24 went 49.1% to A, modeled +6.4 for B, so the level subset still
carries none of the gain here.

Queenside castling: A in 38 games (4.8%), B in 117 (14.6%).

Three-way castling split, with its sample size in front of it because it changes the reading. Kingside
data exists only from game 598 on, so this is 213 games and not 800:

| subset | games | score for that side | modeled |
| --- | --- | --- | --- |
| B castled queenside | 29 | B 46.6% | -24.0 (1 sigma 51.8) |
| B castled kingside | 103 | B 54.9% | +33.8 (1 sigma 25.8) |
| B never castled | 81 | B 51.9% | +12.9 (1 sigma 28.3) |
| A castled queenside | 8 | A 37.5% | - |
| A castled kingside | 49 | A 62.2% | - |
| A never castled | 156 | A 43.3% | - |

At 29 games B's queenside subset is below even in this window, where the 88-game sample at 587 games
had it at 58%. The two disagree and the three-way split is underpowered, so it does not overturn the
earlier conclusion, which rested on 88 queenside games and on the control that A's queenside castling
cost A nothing. What it does mean is that "no evidence of harm" was a statement about a larger sample
than this one, and no stronger claim than that is recorded.

Rows and log are in `tools/results/confirm_clock_800.jsonl` and `.log`.

## v2, the two-set taper: built, verified, and its Gate 0

`TAPER_TWO_SET`, inside `-DTAPER_WEIGHTS`, stops the taper at the middlegame: the endgame ramp is not
applied, so the middlegame set holds from move 16 onward and `w_end` is unused. Opening and
middlegame sets are untouched, nothing else in the eval changed.

Verification, in the order it was asked for:

- v2 against v1 at fixed fullmove numbers: 0 of 900 evaluations differ over fullmove 10 to 39, so
  the opening and middlegame are bit-identical, and 1160 of 1200 differ over fullmove 61 to 100, so
  the endgame is the only thing that moved.
- Hand check at fullmove 20, where the blend sits fully on the middlegame set: sum of feature times
  `w_mid` is +18.78 against a reported eval of +19, which is the integer rounding of the same number,
  and v1 reports +19 there too.
- Default path: the same source built with no defines is byte-identical to the default build
  (md5 b5935637aedb9ad3859e13f0e848ed32), so nothing outside the define moved.

Gate 0 against Stockfish's static eval, same 3,495 positions for all three builds:

| phase | default | v1 three-set | v2 two-set |
| --- | --- | --- | --- |
| opening | 0.468 | 0.540 | 0.540 |
| middlegame | 0.808 | 0.839 | 0.836 |
| endgame | 0.918 | 0.923 | 0.920 |
| all | 0.848 | 0.869 | 0.864 |

Against the SF depth-14 column, middlegame goes 0.633 for v1 to 0.639 for v2, and endgame 0.768 to
0.779.

The opening is identical, as it must be. The middlegame moves by 0.003 even though v2 does not touch
that set, and the reason is the phase and fullmove mismatch already recorded above: the phase label
is material-based and the blend is move-based, so middlegame-labelled positions with a fullmove past
40 were getting a partial endgame blend in v1 and now keep the middlegame set. The bit-identical
check at fixed fullmove 10 to 39 is the stronger evidence that the middlegame weights themselves are
unchanged. The endgame drops 0.003, which is the size of the endgame fit it gives up, and the overall
figure drops 0.005.

## Projection refinement: the endgame ramp was only partly applied

The endgame ramp reaches full application only at fullmove 60, and games of 100 plies or more sit
largely in the 50 to 60 window, so the -36 modeled for B in that band is a partial-application figure
and the true endgame damage is larger than it looks. That cuts both ways for v2: the rollback could
lift the long band above zero rather than merely to zero. The projection is therefore +35 to +40 if
the long band returns to zero and +40 to +45 if it returns to +5 to +10.

## Gate lesson: for a ramp change, identity at fixed fullmove beats a phase-band correlation

The v2 gate moved the middlegame correlation by 0.003 in a band v2 does not touch, which by the
letter of the rule was a failure. It is not one, and the rule needs restating rather than abandoning.
Phase is material-based and the blend is move-based, so the two do not line up: middlegame-labelled
positions with a fullmove past 40 were getting a partial endgame blend in v1 and now keep the
middlegame set, which is precisely the change v2 exists to make.

So for any change that touches the blend ramps, the real verification is eval identity at fixed
fullmove, not the correlation figure inside a phase-labelled band. v2 is bit-identical to v1 at every
fixed fullmove from 10 to 39 across 900 evaluations; that is the check that proves the opening and
middlegame weights are untouched. Giving up 0.003 of endgame correlation to remove a -36 modeled
regression is worth it, and the SF depth-14 column is better for v2 on both middlegame and endgame.

v2 goes to a 1600-game match on that basis: A the default baseline, B v2, 0.1 s a move, both colours,
one row per game, resumable, kingside castling recorded from game 1.

## v2 stopped at 400 games: a specification error, not a design finding

v2 was specified as "the endgame rolled back to the original weights with the endgame blend not
applied, so the middlegame set holds from move 16 onward". Those two clauses contradict each other.
The second is the clearer instruction, it was the one implemented, and it extended the middlegame fit
across the endgame rather than restoring the original endgame weights. That is a specification error,
not a design finding, and the numbers below measure the error.

| split | games | A's score | modeled for B |
| --- | --- | --- | --- |
| 60 to 99 plies | 148 | 38.2% | +83.7 |
| 100 plies or longer | 226 | 60.0% | -70.1 |
| under 60 plies | 26 | 36.5% | +95.9 |
| reached non-pawn material at or below 13 | 195 (49%) | 58.7% | -61.2 |

Overall at 400 games: A 50.38%, B 49.62%, modeled -2.6 for B, 1 sigma 13.0, 95% -28.2 to +23.0.
Depth per move A 9.01, B 8.61, paired difference -0.380 at 1 sigma 0.021; nodes per move A 121,412,
B 123,020. Queenside castling A 5.2%, B 13.8%.

The fit still converts where it is applied, +83.7 in the middle band, so the middlegame weights are
doing real work. The long band went from -36.0 under v1 to -70.1 here, because the middlegame fit was
never validated for endgame positions and v2 put it there. The match was stopped at 400 games rather
than run to 1600.

v3 is the corrected version and the one that should have been built: v1 with exactly one set swapped,
`w_open` and `w_mid` fitted, and the third set the original hand-written endgame weights, blended
exactly as v1 blends. Rows and log are in `tools/results/v2_clock_400_stopped.jsonl` and `.log`.

## v3: three sets with the original endgame weights, verified and gated

`TAPER_END_ORIG` keeps the taper at three sets but puts the original hand-written weights in the
third one: `w_open` and `w_mid` fitted as before, `w_end_orig` the original defaults, blended exactly
as v1 blends. v1's code path is untouched, so v1 and the default build are unchanged binaries.

Verification, both checks exact:

- At fullmove 61 to 100 the blend sits fully on the third set, and v3's eval is identical to the
  default build on all 1,600 positions. That is the check that proves the right set went in.
- At fullmove 10 to 39 v3's eval is identical to v1 on all 1,200 positions.
- v3 differs from v1 on all 1,600 endgame positions, so the swap is live.
- v1 still builds to md5 9ac426a53f152ab64fd3c56cb1f2fa6d and the default path to
  b5935637aedb9ad3859e13f0e848ed32, both unchanged.

Gate 0 against Stockfish's static eval, same 3,495 positions:

| phase | default | v1 | v2 | v3 |
| --- | --- | --- | --- | --- |
| opening | 0.468 | 0.540 | 0.540 | 0.540 |
| middlegame | 0.808 | 0.839 | 0.836 | 0.837 |
| endgame | 0.918 | 0.923 | 0.920 | 0.920 |
| all | 0.848 | 0.869 | 0.864 | 0.865 |

v3 keeps the opening gain in full, gives up 0.002 of middlegame and 0.003 of endgame against v1, and
sits 0.004 below v1 overall. The endgame figure is 0.920 rather than the default's 0.918 because
endgame-labelled positions with a fullmove below 60 still get the middlegame blend, which is the same
phase-and-fullmove mismatch already recorded.

## Measured risk: what the long band has to do for v3 to earn +30 to +40

v1's 800-game band shares and their modeled contributions, which reproduce its measured overall of
+17.4:

| band | games | modeled for B | contribution to the overall |
| --- | --- | --- | --- |
| under 60 plies | 60 | +161.2 | +12.1 |
| 60 to 99 plies | 294 | +71.9 | +26.4 |
| 100 plies or longer | 446 | -36.0 | -20.1 |
| total | 800 | | +18.4 |

So the overall is the band-weighted sum, and the long band alone removes about 20 modeled Elo. On
those shares:

| long band for v3 | implied overall |
| --- | --- |
| 0 | +38.5 |
| -10 | +32.9 |
| -20 | +27.4 |

Prediction: +30 to +40, with the long band as the deciding band. This is a central estimate and not a
point prediction, because the game-length distribution may shift if v3 plays endgames differently, and
a shift in the shares moves the overall independently of the long band's own value.

v1's -36.0 in the long band has three possible parts and this match separates only some of them: the
fitted endgame set, which v3 removes; the middlegame fit bleeding through the fullmove 40 to 60 blend,
which v3 keeps; and both acting together. If v3's long band lands near zero, the damage was the
endgame set. If it lands near -10 to -20, the bleed is real and the next lever is the ramp window
rather than the set. Recorded as a risk with its arithmetic rather than as a note.

## The rule this record enforces: identity at fixed fullmove is verification, correlation is diagnostic

Endgame correlation against Stockfish's static eval, stated exactly: default 0.918, v3 0.920, v1
0.923. v3 is 0.002 above the original. That 0.002 is the middlegame fit bleeding through the
transition zone at fullmove 40 to 60, so it is neither an improvement nor a defect, and pure endgame
positions above fullmove 60 are the default build exactly.

The rule: eval identity at fixed fullmove is verification, correlation is diagnostic and never
verification. That is why the bit-identical checks carry the proof and the correlation table does not:
v3 against the default build at fullmove 61 to 100 over 1,600 positions, and v3 against v1 at
fullmove 10 to 39 over 1,200 positions. The correlation numbers can only say whether the change points
in a sensible direction; they cannot say whether the right weights went in.

## Fixed-node comparison: the depth gap is mostly routing, with a measured re-search tax

Both builds searched the same 500 positions with 100,000 nodes each, so time and speed are out of it.
Instrumented builds from the same source as the match pair; the match binaries were not touched and
nothing ran concurrently with them.

| metric | default | v3 |
| --- | --- | --- |
| depth reached | 6.95 | 6.85 |
| seldepth | 18.95 | 18.04 |
| nodes used (mean) | 70,651 | 68,840 |

Paired difference B - A: depth -0.094 plies, sd 0.797, sem 0.036, about 2.6 sigma; seldepth -0.910,
sem 0.140, about 6.5 sigma. Per position B is deeper on 94, equal on 271 and shallower on 135 of 500.

So there is an intrinsic tax of about a tenth of a ply at fixed nodes, against a game-level gap of
0.350 plies. The intrinsic part is roughly a quarter of the game-level gap; the rest is position
selection. The depth gap is real and reproducible, as the game-level figure said, but it is mostly
routing rather than wasted work.

Counters per 100,000 nodes searched:

| counter | default | v3 | change |
| --- | --- | --- | --- |
| PVS re-searches | 163.2 | 213.6 | +31% |
| null-move attempts | 1002.8 | 1000.2 | unchanged |
| null-move cutoffs | 385.0 | 356.2 | -7.5% |
| total beta cutoffs | 14,631 | 15,212 | +4.0% |
| TT cutoffs | 6,169.5 | 6,390.4 | +3.6% |
| killer cutoffs | 3,023.0 | 2,928.6 | -3.1% |

Beta-cutoff source shares: TT 12.0% both; killer 20.7% then 19.3%; capture 65.1% then 66.7%; quiet
2.3% then 2.0%.

The fitted eval changes which moves fail high, and that shows up as 31% more PVS re-searches per node,
with a slightly larger share of cutoffs coming from captures and a slightly smaller share from
killers. The re-search mechanism is therefore real and measurable, but it accounts for a minority of
the game-level depth gap. That argues against a search-decision investigation as the next lever and
toward the routing question, which is what the v4 halving is designed to test.

## v4a: one term, halved, built and verified

v4a is v3 with `pst_kmg` halved in the two fitted sets only, everything else unchanged, including the
third set as the original endgame weights. One term, not two: the passed term stays at 3.84 so the
result is attributable to the king-placement hypothesis alone.

Verification, both checks exact:

- At fullmove 61 to 100 v4a is identical to the default build on all 1,600 positions, because the
  halving is applied to the fitted sets only and the original endgame set is untouched.
- At fullmove 10 to 39, over 1,200 positions, the difference from v3 matches `0.5 * f[pst_kmg] *
  w_blend(fullmove)` within rounding on every one of them, with the side-to-move sign applied. The
  largest single difference is 55 cp, at fullmove 10 where the blend weight is 6.92 rather than the
  middlegame 3.68, which is the halving acting at the right size in the right place.
- v3 still builds to md5 af9c68b0ec08bbfd5afb3650f4599c30 and the default path to
  b5935637aedb9ad3859e13f0e848ed32, both unchanged.

Not matched. v4a runs only after the v3 match reaches 1600 and its verdict is recorded, and its first
400 games carry the routing diagnostics: queenside castling back toward 4% and the fullmove-60
material deficit moving from -100 toward zero. If neither moves, the aggression hypothesis is dead
and 800 games are not needed to learn it.

Castling reporting changes from here: total castling rate, kingside rate, queenside rate and the share
of games with no castling at all, for both builds. The 15.2% against 4.3% figure is the queenside rate,
so v3 castles queenside about three and a half times more often, not less; it does not support a story
about a king left in the centre.

## Weight stability: the middlegame vector replicates, the endgame vector does not

The 3,495 positions split into even and odd halves per phase, each half fitted independently with
material held at its default 1.0, the sixteen non-material terms bounded to 0 to 8x with sign kept,
and a ridge toward the default weights at lambda 1. The fitting script is committed as
`tools/fit/stability.py` with those constraints in it; the original fitting script from the first
constrained fit was never saved to disk, and re-implementing it for this test is exactly the gap that
makes a result unreproducible later.

| phase | n | correlation between halves | same sign | within 50% |
| --- | --- | --- | --- | --- |
| opening | 1272 | 0.855 | 16 of 16 | 12 of 16 |
| middlegame | 1282 | 0.881 | 16 of 16 | 13 of 16 |
| endgame | 941 | 0.962 | 16 of 16 | 10 of 16 |

The endgame correlation is high only because a block of zeros dominates it. The terms that matter for
that phase disagree outright: `pst_kmg` 0.00 against 8.00, `pst_b` 6.05 against 8.00, `pst_r` 1.68
against 3.52, `pst_p` 0.95 against 0.00, `passed` 0.00 against 0.18, with all four mobility terms at
zero in both halves and `bishoppair` on its bound in both. That is not a fitted vector, and it
independently confirms that dropping the endgame set in v3 was correct rather than a coincidence.

The middlegame vector is real, and the terms that carry it agree closely across halves: `pst_b` 5.88
and 5.69, `pst_q` 4.77 and 4.64, `pst_kmg` 3.83 and 3.96, `bishoppair` 4.17 and 4.16, `shield` 0.86
and 0.85, `mob_q` 3.66 and 3.46, `pst_n` 2.52 and 1.85. The opening is real in direction but not in
size on several terms: `pst_kmg` 6.35 against 8.00 with one half on the bound, `passed` 3.54 against
0.00, `mob_r` 0.54 against 0.00, `pst_b` 0.14 against 0.46.

Two zeros replicate and are findings rather than noise: `doubled` and `isolated` are pinned at zero in
both halves of both the opening and the middlegame fits, against defaults of -12 and -15. The fit is
saying that our pawn-structure penalties do not predict Stockfish's static eval. That is the most
plausible mechanism yet for an engine that accepts wrecked structure for activity and is then a
median 290 cp down on material by fullmove 40.

The middlegame positional block median is 2.02, so `pst_kmg` at 3.83 to 3.96 sits about 1.8 times
above the median. Halving it is one term chosen for its own reason, not a proxy for the block.

If the next change is instead to restore `doubled` and `isolated` to their defaults, then Gate 0 will
reject it by construction, because it lowers correlation with Stockfish's static eval. That is the
case our own recorded lesson says to override the gate and play the match.

## Harness gaps closed

`tools/sprt.py` now records the material balance every ten fullmoves (`mat_series`), the full move
list of every game, and writes a PGN alongside the rows file. Rows written during this match before
the change carry no move list, and a few rows written during the change carry SAN rather than UCI, so
the PGN writer accepts both and skips what it cannot replay. Neither change affects play.

## v3 verdict: accepted at 1600 games, modeled +17.2, 95% +4.6 to +29.7

| metric | A | B |
| --- | --- | --- |
| score | 47.53% (396 W, 729 D, 475 L) | 52.47% |
| modeled Elo | -17.2 | +17.2, 1 sigma 6.4, 95% +4.6 to +29.7 |
| draw rate | 45.6% | |
| mean length | 106.4 plies | |
| nodes per move | 121,891 | 124,352 |
| depth per move | 9.10 | 8.73 |

That clears the "+15 or better accepts" tier, so the match ends at 1600 rather than extending to 2400.

| split | games | A's score | modeled for B |
| --- | --- | --- | --- |
| 60 to 99 plies | 614 | 38.1% | +84.2 |
| 100 plies or longer | 892 (A 308 W, B 195 W, 389 D) | 56.3% | -44.3 |
| under 60 plies | 94 | 25.5% | +186.0 |
| reached non-pawn material at or below 13 | 791 (49%) | 55.9% | -41.5 |

Castling, all 1600 games: default castled 23.8%, kingside 20.0%, queenside 3.8%, no castling 76.2%;
v3 castled 61.1%, kingside 47.2%, queenside 13.9%, none 38.9%.

Material balance from B's side, medians, on the 366 games carrying the per-ten-fullmove series: at
fullmove 40, B lost -230, drawn -70, B won +375; at fullmove 60, B lost -590, drawn -10, B won +460.
MATERIAL, medians, not eval. The deficit separates outcomes at both points and is already visible at
move 40 in the games B loses.

So v3 is a real, reproducible +17 modeled with an interval clear of zero. It earns the gain in the
middle band, where the fitted weights are in force at +84.2, and it still pays for it in long
endgames at -44.3, which is unchanged from v1's -36.0. The endgame cost was never the fitted endgame
set; v3 removed that and the long band did not move.

The central lesson, recorded verbatim because this whole line of work is the evidence for it:
correlation with Stockfish's static eval is not playing strength.

Rows, log and PGN are in `tools/results/v3_clock_1600.jsonl`, `.log` and `.pgn`. Nothing is flipped
and nothing is merged: the taper stays behind `-DTAPER_WEIGHTS`, master is still eaf3f98, and the
branch is king-safety.

## v3 becomes the baseline; v4 restores the pawn-structure penalties

Two decisions, taken by the user at 12:29 AM on 21 December.

First, v3 is the reference build from here on. Every future comparison uses v3 as A, not the default
build. Nothing is merged and the default is not flipped: master is still eaf3f98, the taper stays
behind `-DTAPER_WEIGHTS`, and the branch is king-safety. The only thing that changes is which binary
counts as the baseline, and the md5s that go with that: default `b5935637aedb9ad3859e13f0e848ed32`,
v3 `af9c68b0ec08bbfd5afb3650f4599c30`.

Second, v4 restores the pawn-structure terms and touches nothing else. Built as v3 plus
`-DTAPER_PAWNSTRUCT`, md5 `367fc57a236bf3878c3a39f23e9a296e`. `doubled` goes back to -12 and
`isolated` back to -15 in both fitted sets, replacing what the fit asked for:

| term | set | fitted (v3) | v4 |
| --- | --- | --- | --- |
| doubled | opening | -28.5091 | -12 |
| doubled | middlegame | 0.0000 | -12 |
| isolated | opening | -17.4283 | -15 |
| isolated | middlegame | -34.2961 | -15 |

The third set is the original hand-written weights and already carries -12 and -15, so v4 is
unchanged from v3 above fullmove 60 by construction. `pst_kmg` is untouched at 8.00 opening and 3.68
middlegame. The user chose the structural change over halving `pst_kmg` on the grounds that
`doubled` and `isolated` did not replicate at all across split halves while `pst_kmg` merely
replicated at 3.83 and 3.96: a term that cannot hold a sign is weaker evidence than one that holds a
value. See the correction after the v4 verdict: the direction of this change was not uniform, and the
split-half zeros it rests on are an unconfirmed reading of a re-implemented fitter.

Verification, before any game was played. 4885 positions taken from the 347 games of the v3 match
that carry move lists, at plies 16 to 120 every 6 plies. 1368 of them have no doubled and no
isolated pawn for either side, and v4 is bit-identical to v3 on all 1368. On the other 3517 the
score difference matches the predicted (-12 - w_doubled) f_doubled + (-15 - w_isolated) f_isolated
to within 1 cp on all 3517 (exactly on 2609, mean residual +0.004 cp), which pins the sign, the
index and the ramp as well as the value. The 78 sampled positions at fullmove 61 or later are
identical, as the construction requires. The default path still builds to `b5935637...` and v3
rebuilds to `af9c68b0...` from the current source, so the source in the repo is what played.

Gate 0 is skipped for v4, deliberately, and this paragraph is the reason rather than a gap in the
record. Gate 0 measures correlation with Stockfish's static eval, and restoring a penalty that the
fit zeroed lowers that correlation by construction. The recorded lesson from v3 is that correlation
with the static eval is not playing strength: the build with the better correlation lost the match,
and the mechanism it got wrong was exactly this block. This is the case that lesson exists for, so
the gate is overridden on the record.

The prediction, recorded before the first game, in the user's words and mine: the long band improves
from -44.3 toward -20 or -10, the middle band holds near +80 rather than collapsing, the fullmove-40
material deficit in the games v4 loses improves from -230 toward -150, and the net over the default
baseline lands somewhere around +25 to +35 if all of that holds.

The match: A is v3, B is v4, 0.1 s a move, book-limit 4000, 1600 games, fixed length, futility off,
checkpoints at 400, 800 and 1200 with the long band reported first at each one. Doubled and isolated
are restored together as one conceptual change, the pawn-structure block, so this build does not
attempt to attribute the result to either term. If the result is marginal rather than clear, the
follow-up splits them into a doubled-only build and an isolated-only build, which costs two more
matches and has been accepted.

## v4, the pawn-structure block restored: 1600 games against v3

A is v3, the baseline. B is v4, v3 with `doubled` at -12 and `isolated` at -15 restored in both fitted
sets. 0.1 s a move, book-limit 4000, fixed length, futility off. All Elo below is modeled and is
against v3, not against any outside engine.

| metric | A (v3) | B (v4) |
| --- | --- | --- |
| score | 47.69% (380 W, 766 D, 454 L) | 52.31% |
| modeled Elo | -16.1 | +16.1, 1 sigma 6.3, 95% +3.8 to +28.4 |
| draw rate | 47.9% | |
| mean length | 110.3 plies | |
| nodes per move | 127,848 | 127,309 |
| depth per move | 9.29 | 9.28 |

| split | games | A's score | modeled for B |
| --- | --- | --- | --- |
| 100 plies or longer | 991 (62%) | 46.5% (A 249 W, B 318 W, 424 D) | +24.2, 1 sigma 8.4 |
| 60 to 99 plies | 517 (32%) | 49.6% (A 110 W, B 114 W, 293 D) | +2.7, 1 sigma 10.1 |
| under 60 plies | 92 (6%) | 49.5% (A 21 W, B 22 W, 49 D) | +3.8, 1 sigma 24.9 |
| reached non-pawn material at or below 13 | 972 (61%) | 47.8% (A 278 W, B 321 W, 373 D) | +15.4 |
| reached non-pawn material at or below 20 | 1268 (79%) | 47.0% | +20.6 |

Castling, four ways, all 1600 games: v3 castled 53.4%, kingside 41.4%, queenside 12.0%, never 46.6%;
v4 castled 54.3%, kingside 43.6%, queenside 10.7%, never 45.7%. Ply-24 A-relative eval +32 cp with A
as white and -9 cp with A as black; the 526 games level at ply 24 (within 50 cp) went A 47.4%,
modeled B +17.8. Colour split: A 48.5% as white, 46.9% as black. Paired depth per move B - A: -0.013
plies (1 sigma 0.010).

Material, medians of B minus A from B's side, MATERIAL and not eval. At fullmove 40: games B lost
-260 (n=332, mean -346), drawn 0 (n=653, mean -11), B won +270 (n=396, mean +351). At fullmove 60:
B lost -500 (n=186), drawn 0 (n=280), B won +700 (n=224).

The prediction, recorded before the first game, against what happened:

| prediction | 1600 games | verdict |
| --- | --- | --- |
| long band improves from -44.3 toward -20 or -10 | +24.2 | met, and past it in the same direction |
| middle band holds near +80 | +2.7 | not met |
| fullmove-40 deficit in the games v4 loses, -230 toward -150 | -260 | not met, though better than the -290 at 400 and -280 at 1200 |
| net over the default baseline around +25 to +35 | +33.3 modeled, v3's +17.2 plus v4's +16.1 added as modeled figures, which is an approximation and not a measured head-to-head | met |

What the match says, measured only. Restoring the two pawn-structure penalties gains +16.1 modeled
against v3 with the interval clear of zero, and it does so entirely by rescuing the long band: the
band where v3 lost worst, -44.3, is where v4 wins, +24.2. The middle band does not follow, so the
gain is not a general strength gain; it is specific to the games that run long, which is the same
place the material deficit in the games B loses lives. The deficit at fullmove 40 moved from -230 in
the v3 match to -260 here, so the mechanism is only partly visible in material at move 40 and is
better read at move 60, where it went from -530 to -500 across checkpoints and -500 at 1600.

No attribution is attempted, as designed: `doubled` and `isolated` were restored together as one
change to the pawn-structure block, so this match cannot say which of the two carries the result.
The split into a doubled-only build and an isolated-only build was specified as the follow-up for a
marginal result; +16.1 with a 95% interval of +3.8 to +28.4 is clear of zero, so whether the split is
still worth two matches is a decision for the user and not a conclusion of this record.

Nothing is flipped and nothing is merged: master is still eaf3f98, the taper is still behind
`-DTAPER_WEIGHTS`, and v3 remains the baseline until the user says otherwise. Rows, log and PGN are in
`tools/results/v4_clock_1600.jsonl`, `.log` and `.pgn`. The rows file holds 1612 games because the
book ran to 806 openings from both colours; the verdict is computed on the first 1600, as v3's was.

The `.log` file is empty, and that is a real gap rather than a formatting choice: every chunk of this
match was run under `timeout`, which killed the harness before Python flushed its buffered stdout, so
none of the per-game console output survived. The rows file is complete and is the authoritative
record, one JSON object per game, and every number in this section was computed from it; what is lost
is the harness's own progress and summary lines.

### Correction, 21 December: the direction of the change, and the stability caveat

Two corrections to how the v4 result above must be read. Both come from the user and both change the
reading rather than the measurement.

Direction. The heading of the v4 section says the build restores the pawn-structure penalties, and
that is wrong for three of the four values. The defaults are doubled -12 and isolated -15. The fitted
vector has doubled at -28.5091 in the opening and 0.0000 in the middlegame, and isolated at -17.4283
and -34.2961. So v4 moved each term to the default from whichever side the fit had pushed it, and the
two directions are opposite:

| term | set | fitted | v4 | what v4 did |
| --- | --- | --- | --- | --- |
| doubled | opening | -28.5091 | -12 | weaker penalty |
| doubled | middlegame | 0.0000 | -12 | stronger penalty |
| isolated | opening | -17.4283 | -15 | weaker penalty, slightly |
| isolated | middlegame | -34.2961 | -15 | weaker penalty, less than half |

The accurate description is that v4 moved the whole pawn-structure block to the default values from
wherever the fit had pushed it, not that it restored caution about pawn structure. The consequence is
material: the long-band gain of +24.2 may come from weakening an over-punitive isolated term in the
middlegame rather than from adding structure caution, and the attribution match now running is what
separates those two readings rather than an optional follow-up.

Stability caveat. The split-half stability test was run with a re-implemented fitter because the
original was never saved, and the re-implementation applies a ridge toward the default at lambda 1.
The shipped vector came from the original fit, which may not have carried that ridge. The finding
that doubled and isolated were pinned at zero in both halves of both fitted phases may therefore be a
regularisation artefact rather than the fit's verdict, and the claim that the fit wanted those
penalties gone is unconfirmed, not established. This does not touch the measured v4 result, which
stands on its own match, but the zeros should no longer be cited as the reason the build was right.

## Reference build: v4, and the chain behind it

Decided by the user at 8:15 AM on 21 December. v4 is now the reference build: A in every future
comparison is v4. The chain, oldest first, with the opponent each result was measured against,
because a band figure is only comparable inside the match that produced it:

| build | what it is | md5 | measured against | result |
| --- | --- | --- | --- | --- |
| default | hand-written weights, taper off | b5935637aedb9ad3859e13f0e848ed32 | - | the original baseline |
| v3 | taper with the original endgame set | af9c68b0ec08bbfd5afb3650f4599c30 | default | +17.2 modeled, 95% +4.6 to +29.7, 1600 games |
| v4 | v3 with `doubled` -12 and `isolated` -15 restored | 367fc57a236bf3878c3a39f23e9a296e | v3 | +16.1 modeled, 95% +3.8 to +28.4, 1600 games |

The modeled distance from the default build to v4 is about +33, which is v3's +17.2 and v4's +16.1
added as modeled figures: an approximation, not a measured head-to-head, and not a quantity that
adds strictly. The bands do not travel between matches. The -44.3 long band was v3 against the
default build; the +24.2 long band was v4 against v3; neither is a statement about v4 against the
default build. Every row above names its opponent for that reason.

Master is still eaf3f98 and nothing is merged. This is a change of reference build, not a release,
and the taper stays behind `-DTAPER_WEIGHTS`.

## v4a: isolated back to its fitted values, built and verified

The attribution is one match, not two. v4a is v4 with `doubled` left at the restored -12 and
`isolated` returned to its fitted values, so the gap between v4a and v4 is `isolated`'s marginal
contribution on top of the restored block, and `doubled`'s contribution is the block's total minus
that gap. Built as v4 plus `-DTAPER_ISOLATED_FIT`, md5 `17e379c7717950bd0ebe1e64baaba4eb`.

| term | set | fitted (v3) | v4 | v4a |
| --- | --- | --- | --- | --- |
| doubled | opening | -28.5091 | -12 | -12 |
| doubled | middlegame | 0.0000 | -12 | -12 |
| isolated | opening | -17.4283 | -15 | -17.4283 |
| isolated | middlegame | -34.2961 | -15 | -34.2961 |

The third set is the original hand-written weights and already carries -12 and -15, so nothing above
fullmove 60 changes in either build.

The caveat, and it belongs next to the design rather than in a footnote: this is a marginal
decomposition. It measures each term's contribution along the path v4 took, and it does not measure
interaction between the two terms. If the two contributions come out non-additive against the block's
total, separating them needs the second match, a doubled-only build against v4.

Verification, before any game, on the same 4885 positions from the v3 match used for v4. 1757 of them
have no isolated pawn for either side and v4a is bit-identical to v4 on all 1757. On the other 3128
the score difference matches the predicted (15 + w_isolated) f_isolated, which is the negative of the
correction v4 applies, within 1 cp on all 3128 (exactly on 2248, mean residual -0.001 cp); the mean
difference is -0.80 cp, so v4a evaluates slightly lower than v4 on average. The 76 sampled positions
at fullmove 61 or later are identical.

One note on md5s. Adding the `#ifndef` that separates v4a from v4 restructured `evaluate()`, so the
current source now compiles to `8e56bbf08f3c78dfa018d5eaa779f512` for v4 rather than to
`367fc57a...`. The rebuilt binary was checked against the binary that played the v4 match and is
identical on all 4885 positions, so this is a code-layout difference and not an evaluator difference.
A in the attribution match is the `367fc57a` binary, the one that actually played.

The earlier pst_kmg-halving build was also called v4a in an earlier draft of this record, and it was
abandoned unmatched when the user chose the pawn-structure route; it is the `-DTAPER_KMHALF` build,
md5 `d3d92253188b2f4f1eca17ffeba14bf2`, and "v4a" means the attribution build from here on.

## Attack maps: design spec, recorded before the build

Recorded at 8:18 AM on 21 December, before the build and before the attribution match finished, so
the spec is on disk rather than in a conversation.

What it is. Attack counters taken from the existing mobility loop, which already walks every slider
and knight ray and can therefore count attacks into the enemy king zone without a second pass. A
weight per attacking piece type: knight 1, bishop 2, rook 3, queen 5. The king zone is the 3x3 block
around the king plus the king's own square. Middlegame only: the opening and endgame phases leave it
off, which is the same shape as the phase taper already in the build.

Expected numbers, as estimates and not results. Gross gain +15 to +30. NPS cost around 10% as
measured previously, possibly 8 to 12. Net after the corrected cost of -5 to -7 is therefore roughly
+8 to +23.

Why this is not the light king-safety build that failed at -0.4. That one was king zone plus open and
semi-open files beside the king, which is structure: it counted the pawn cover, not the pieces doing
the attacking. This one counts actual attackers, so it changes with where the pieces are rather than
with where the pawns are, and it is the term the mobility loop can supply cheaply.

The gating, and this is the part that differs from every earlier feature. Gate 0 must not be a veto
for this build. The recorded lesson of this project is that correlation with Stockfish's static eval
is not playing strength, and king safety is the clearest case of a term whose value shows up through
the search rather than in a static score: a static correlation is the wrong instrument for it. Gate 0
is therefore a cheap first look and the match is the decision. This differs from the development term,
which was a reweighting of an existing term and was rejected on a rule that exists for reweightings;
attack maps add a new signal, so the reweighting rule does not reach it.

Sequence: the attribution match of v4 against v4a runs first and its result is recorded before the
attack-maps build starts, so the machine does one thing at a time.

## Pre-registered decision rules, 21 December

Two rules recorded before the attack-maps match, so neither is chosen after seeing a number.

### Doubled's dose-response is gated on hardware, not on queue position

`doubled` at -12 is a single tested point, not an optimum. -18 and -6 are both untested, and testing
them is gated on a faster host rather than on finding a slot in the sequence. The reason is power:
800 games gives a standard error of 9.2 modeled, and detecting an +8 effect at 95% confidence needs
about 4000 games, which is ten or more hours on this machine for one match. Until a host makes that
cheap, -12 stands as the one measured value and the dose-response stays open.

### Attack maps: the ladder

Primary endpoint is the overall score. The bands are recorded as exploratory and not confirmatory,
because making the long band primary costs about 40% of the power for a correction that is not worth
it. At 1600 games the standard error is about 6.3 modeled.

| modeled result at 1600 | decision |
| --- | --- |
| +12.6 or better, 95% interval clear of zero | accept immediately |
| +10.1 to +12.6 | extend to 2400, the only zone where extending can change the answer |
| +6.3 to +10.1, one to two sigma | record as positive but unconfirmed; the extension will not resolve it and resolving it needs 3200 or more, about eight hours on this host |
| below +6.3 | no signal, reject and move to the other features |

The middle rung is arithmetic rather than taste: 2400 games gives a standard error of about 5.14 and
a 95% interval of plus or minus 10.1, so a result below +10.1 cannot exclude zero even after the
extension, and extending there spends hours to change nothing. The one-to-two-sigma band is not
statistical at all, so it is decided on the bands and recorded honestly as unconfirmed rather than
dressed up as a result.

This ladder supersedes the version of an hour earlier (+12.5 accept, +10 to +12 extend, below +5
close). Where they disagree the ladder above is the rule.

## Attribution at 1600: isolated contributes nothing measurable, so the block's gain is doubled's

A is v4, the reference build. B is v4a, which is v4 with `doubled` left at -12 and `isolated` returned
to its fitted -17.4283 in the opening and -34.2961 in the middlegame. 0.1 s a move, book-limit 4000,
fixed length. All Elo is modeled and is for B against A, so a negative number means v4a is worse.

| metric | A (v4) | B (v4a) |
| --- | --- | --- |
| score | 50.41% (456 W, 701 D, 443 L) | 49.59% |
| modeled Elo | +2.8 | -2.8, 1 sigma 6.5, 95% -15.6 to +9.9 |
| draw rate | 43.8% | |
| mean length | 112.4 plies | |
| nodes per move | 81,215 | 81,230 |
| depth per move | 8.63 | 8.62 |

| split | games | A's score | modeled for B |
| --- | --- | --- | --- |
| 100 plies or longer | 1010 (63%) | 50.9% (A 301 W, B 283 W, 426 D) | -6.2, 1 sigma 8.3 |
| 60 to 99 plies | 522 (33%) | 49.9% (A 138 W, B 139 W, 245 D) | +0.7, 1 sigma 11.1 |
| under 60 plies | 68 (4%) | 47.1% | +20.5, 1 sigma 31.7 |
| reached non-pawn material at or below 13 | 1027 (64%) | 50.5% | -3.7 |
| reached non-pawn material at or below 20 | 1318 (82%) | 50.7% | -4.7 |

Castling, four ways: v4 castled 52.9%, kingside 42.0%, queenside 10.9%, never 47.1%; v4a castled
56.1%, kingside 44.0%, queenside 12.1%, never 43.9%. Ply-24 A-relative eval +38 cp with A as white
and -11 cp with A as black; 528 games level at ply 24 went A 50.1%, modeled B -0.7. Colour split: A
51.0% as white, 49.8% as black. Paired depth per move B - A: -0.012 plies (1 sigma 0.011). Material,
medians of B minus A from B's side, MATERIAL and not eval: at fullmove 40, games B lost -280 (n=400),
drawn 0 (n=612), B won +280 (n=385); at fullmove 60, B lost -520 (n=230), drawn 0 (n=309), B won
+520 (n=204).

The decomposition. `isolated`'s marginal contribution on top of the restored block is -2.8 modeled
with a 95% interval of -15.6 to +9.9, which is indistinguishable from zero and if anything slightly
negative. The block as a whole was worth +16.1 modeled against v3, so `doubled`'s contribution is that
total minus this gap, about +18.9 modeled. In plain terms: moving `doubled` from 0 to -12 in the
middlegame is the whole of the pawn-structure gain, and moving `isolated` from -34.2961 back to -15
adds nothing measurable.

The caveat, recorded with the result rather than after it. This is a marginal decomposition along the
path v4 took. It does not measure interaction between the two terms, so if their contributions are
non-additive the +18.9 attributed to `doubled` is not `doubled` alone. Separating that needs a second
match, a doubled-only build against v4.

One thing the checkpoints show that the endpoint hides, and it is why the bands were recorded as
exploratory. At 1200 games the middle band read +11.2 for v4a and the long band -7.0, which looked
like a middlegame gain offset by a long-band loss. At 1600 the middle band is +0.7 and the long band
-6.2, so the middlegame signal was noise that the last 400 games removed. Reading the 1200 checkpoint
as a mechanism would have been wrong, and that is the value of pre-registering the overall as the
primary endpoint.

The running figure for the chain: v4 is the reference build, so the current best build is v4 at +16.1
modeled over v3 and about +33 modeled over the default build. Nothing here changes that; this match
says which half of the block earned it.

Rows, log and PGN are in `tools/results/v4a_clock_1600.jsonl`, `.log` and `.pgn`. The rows file holds
1604 games because the book runs to 806 openings from both colours; the verdict is computed on the
first 1600, as before. The log this time carries a line per game, which is the harness fix from
earlier today working. Nothing is merged, the default is not flipped, and master is still eaf3f98.

## Attack maps: built, verified, and matched against v4

The build, to the spec recorded earlier today. Attack counters come from the same mobility loop that
already walks every ray: a piece counts once if any square of the enemy king zone is in its attack
set, weighted knight 1, bishop 2, rook 3, queen 5. The king zone is the 3x3 block around the king,
which contains the king's own square. The term is white-positive, the weighted attacks white makes on
black's zone minus the weighted attacks black makes on white's, and it rides the middlegame ramp, so
it is exactly zero in the opening and exactly zero in the endgame. Built as v4 plus
`-DTAPER_ATTACKMAPS -DATTACKMAPS_W=4`, md5 `1d7667952eb4b90ff78b67c9baef70ef`.

The dose. `ATTACKMAPS_W` is 4 cp per weighted attacker, and it is a design choice, not a fitted
number, so it is a single untested point in exactly the way `doubled` at -12 is. The rule behind the
number: on the labelled middlegame positions the term's absolute value has median 1, p75 3, p90 5 and
p99 7, so 4 cp puts the 90th percentile at 20 cp, a full heavy-piece attack of queen, rook and knight
(9 units) at 36 cp, and the top percentile at 28 cp. That is the same order as the earlier king-safety
term's typical contribution and well under a pawn for a single attacker. -6 and +8 are untested.

The feature itself, on the 3495 labelled positions: nonzero in 70.3% of middlegame positions and
64.6% of endgame positions, with correlation against Stockfish's static eval (white-positive) of
+0.320 in the middlegame, +0.695 in the endgame and -0.039 in the opening. The sign is right in the
phase where the term is in force. That the endgame correlates better is noted and unused, since the
spec puts the term off there.

Gate 0, as a cheap first look and not a veto, per the pre-registered rule. Correlation with
Stockfish's static eval, v4 against attack maps: opening 0.537 against 0.536, middlegame 0.837 against
0.838, endgame 0.919 against 0.920, all 0.864 against 0.865. So the term is flat to +0.001, which is
the outcome the pre-registration anticipated and precisely the case where the static correlation is
the wrong instrument.

NPS cost, measured rather than assumed: 40 positions at 100 ms a move, 3,278,768 nodes for v4 against
3,090,343 for attack maps, a cost of 5.75%. At 50 to 70 Elo per doubling that is 0.085 doublings, or
4.3 to 6.0 modeled Elo, so the term has to clear about 5 Elo of gross gain to pay for itself. The
spec predicted 8 to 12%; the measurement is at the low end of that and the estimate should be updated
to about 6%.

Verification, the standard v4 and v4a used. The default path still matches the `conf_a` baseline on
4885 of 4885 positions, and the v4 path still matches the v4 binary that played on 4885 of 4885, so
the two baselines are untouched by the new feature. Against v4, attack maps is bit-identical on all
1385 sampled positions where neither king zone has an attacker, bit-identical on all 243 positions
where the ramp is exactly zero (fullmove 8 or earlier, or 60 or later), and on the remaining 3312 the
difference matches the predicted 4 f wmi within 1 cp on all of them, exactly on 3066, with a mean
residual of +0.003 cp. That pins the index, the sign, the weight and the ramp.

The match: A is v4, B is attack maps, 0.1 s a move, book-limit 4000, 1600 games, fixed length,
futility off, checkpoints at 400, 800 and 1200 with the long band reported first. The decision rule is
the pre-registered ladder above, with the overall as the primary endpoint and the bands exploratory.

### Attack maps: how a result is read

Two readings settled at 1:29 PM, before the result exists. The ladder itself does not change; what
changes is how the numbers are interpreted.

A result below +6.3 rejects the dose, not the feature. The feature's +0.320 correlation with the
static eval in the middlegame is independent of the weight, and 4 cp is deliberately conservative,
with the 90th percentile of the feature at 20 cp and a queen plus rook plus knight attack at 36 cp. So
"the signal is not there" and "the signal is there and the dose is too small" are different findings,
and the first result cannot tell them apart. One escalation, to 6 or 8 cp, is allowed before the idea
is closed. If the escalated dose also lands below +6.3, the signal does not convert into play and king
safety closes.

One limit on that escalation, so it is not read as a second opinion. The 4 cp match and the 8 cp match
are not independent evidence: they share the opening book and the same positions, so their errors are
correlated, and treating them as two tests that agree would over-count the evidence. The escalation
reads as how far the larger dose moves the result, not as confirmation. The 8 cp build has to clear
+6.3 gross on its own to be recorded at all, and with the slightly higher NPS cost at the doubled dose,
around 7 to 8% rather than the 5.75% measured at 4 cp, +6.3 is a floor rather than a target.

The long band is the tell for whether the term is doing what it claims, because king safety is a
middlegame property. Four readings, fixed in advance:

| middle band | long band | reading |
| --- | --- | --- |
| gain | neutral | king safety working as designed |
| gain | loss | a band shift like `isolated`, not a net gain |
| neutral | any | the feature is not working, whatever the correlation says |
| any | win | the odd case, and it needs explaining |

The last row matters most. King safety should not matter in an endgame with active kings and no
attacks, so a long-band win means the term is probably tracking something else. In that case the check
is to correlate the feature with material and with a plain activity measure: if it moves with general
activity rather than with king danger, then it is a different feature wearing this one's name and the
result should be recorded that way.

### Two different reasons numbers from two matches cannot be combined

Recorded at 1:34 PM, because the correlation point generalises and the generalisation needs bounds.
Both of these block combining two results, for different reasons, and which reason applies depends on
the shape of the pair.

Repeated comparison: the same build pair measured twice against the same baseline on the same book,
such as 4 cp against 8 cp, both against v4. Here the errors are correlated, so two positive results
are one signal measured twice and must not be counted as confirmation of each other. This is the
escalation case.

Different opponent: v3 against the default build, and v4 against v3. Here the two results are not a
repeated signal, but adding them assumes transitivity, that the two build differences compose
linearly. Nothing guarantees that, and the interaction between a build's changes and its opponent's
play is exactly what a match measures. So +17.2 and +16.1 give about +33 only as arithmetic, which is
why every appearance of that number in this record is labelled arithmetic or modeled and never
measurement.

So: a pair with the same opponent and the same book cannot be pooled because the errors move together;
a pair with different opponents cannot be pooled because the difference is not additive by right. A
single match's own numbers are the only measurement in this project.

## Attack maps at 1600: rejected, -18.0 modeled, and the loss is in the band it exists for

A is v4, the reference build. B is attack maps at 4 cp. 0.1 s a move, book-limit 4000, fixed length.
All Elo is modeled and is for B against A, so a negative number means attack maps is worse.

| metric | A (v4) | B (attack maps) |
| --- | --- | --- |
| score | 52.59% (482 W, 719 D, 399 L) | 47.41% |
| modeled Elo | +18.0 | -18.0, 1 sigma 6.4, 95% -30.7 to -5.4 |
| draw rate | 44.9% | |
| mean length | 111.5 plies | |
| nodes per move | 80,813 | 73,142 |
| depth per move | 8.58 | 8.39 |

| split | games | A's score | modeled for B |
| --- | --- | --- | --- |
| 100 plies or longer | 1014 (63%) | 52.6% (A 308 W, B 256 W, 450 D) | -17.8, 1 sigma 8.1 |
| 60 to 99 plies | 511 (32%) | 53.4% (A 158 W, B 123 W, 230 D) | -23.8, 1 sigma 11.4 |
| under 60 plies | 75 (5%) | 47.3% | +18.5, 1 sigma 28.0 |
| reached non-pawn material at or below 13 | 1044 (65%) | 53.1% | -21.7 |
| reached non-pawn material at or below 20 | 1325 (83%) | 52.9% | -20.0 |

Castling, four ways: v4 castled 55.4%, kingside 43.6%, queenside 11.8%, never 44.6%; attack maps
55.6%, kingside 43.4%, queenside 12.2%, never 44.4%. Ply-24 A-relative eval +39 cp with A as white
and -18 cp with A as black; 544 games level at ply 24 went A 52.1%, modeled B -14.7. Colour split: A
54.2% as white, 51.0% as black. Paired depth per move B - A: -0.190 plies (1 sigma 0.010). Material,
medians of B minus A from B's side, MATERIAL and not eval: at fullmove 40, games B lost -280 (n=429),
drawn 0 (n=628), B won +305 (n=350); at fullmove 60, B lost -500 (n=227), drawn 0 (n=323), B won
+600 (n=188).

The ladder, applied as pre-registered. The modeled overall is -18.0, below +6.3, so this is the bottom
rung: no signal, reject. It is not a borderline call, since the 95% interval of -30.7 to -5.4 excludes
zero on the negative side.

The long-band reading, from the table fixed before the match. The middle band is -23.8 and the long
band is -17.8, so this is not the "middle-band gain" row in either of its forms and not the long-band
win row. It is the third reading made worse: the feature is not working despite a +0.320 static
correlation, and it loses most in the middlegame, which is the only band where the term is switched
on. The ply-24 split agrees, at -14.7 modeled in the games that were level when the term first became
active. Because there is no long-band win, the "different feature wearing this one's name" check does
not fire, and the record does not claim the term is tracking activity: it simply does not pay.

### The depth gap is speed, not search behaviour

Recorded next to the result, as asked. Fixed-node comparison on 300 positions at 100,000 nodes a
search, both builds instrumented and run on the same positions: v4 reaches depth 6.76 and attack maps
6.74, paired difference -0.020 plies with a standard error of 0.021, and seldepth +0.023 with a
standard error of 0.094. Per position, attack maps is deeper on 16, equal on 263 and shallower on 21 of
300. So at a fixed node budget the term changes nothing about how deep the search gets, which means
the game-level depth gap of -0.190 plies is the slower evaluation and not a change in which moves get
searched or pruned.

Two consequences, both worth having on the record. The escalation to 6 or 8 cp is allowed by the rule,
but at fixed nodes the depth cost scales with the speed cost, so doubling the dose roughly doubles the
cost: the escalation is predicted to make the deficit worse rather than better, and its expected value
is now low. And the speed cost alone does not explain the result. 5.75% of NPS is about 4 to 6 modeled
Elo, while the deficit is -18.0, so on the order of 12 to 14 modeled Elo is the term making worse
decisions rather than the term being expensive. That is consistent with the middle band, the only
band where the term is active, being the worst band in the match.

### Two checkpoints that looked like recovery and were not

The attribution match's middlegame band read +11.2 at 1200 games and +0.7 at 1600, a signal that
evaporated in the last 400 games. The attack-maps overall read -23.5 at 400, -21.7 at 800, -13.3 at
1200 and -18.0 at 1600, a recovery that reversed. Two examples in one day of the same thing: the
checkpoints are for spotting gross breakage, not for reading trends, and a 400-game move inside a
1-sigma band is not information about where the match will end.

Rows, log and PGN are in `tools/results/attackmaps_clock_1600.jsonl`, `.log` and `.pgn`. The rows file
holds 1602 games; the verdict is computed on the first 1600. Nothing is merged, the default is not
flipped, master is still eaf3f98, and v4 remains the reference build at +16.1 modeled over v3 and
about +33 modeled over the default build.

## King safety closed, and a correction to the NPS measurements

King safety is closed by the user's decision on 21 December: attack maps is rejected at -18.0 modeled
and the permitted 8 cp escalation is not being spent, because the fixed-node check says the depth cost
scales with the speed cost and the escalation would make the deficit worse rather than better. Nothing
in the tree changes: the feature stays compiled out behind `ATTACKMAPS_W`, which is 0 by default.

The NPS figures in this record were measured badly and are corrected here. The earlier protocol ran 40
positions once, always with the baseline binary first, which lets cache warmth and host noise land on
the second build. Re-measured with 80 positions, three trials each and the binary order alternated:

| build | cost of one trial-run set | three trials, order alternated |
| --- | --- | --- |
| attack maps | 5.75% (single run, baseline first) | 6.20, 2.84, 3.28, mean 4.11% |
| rook on open file | 4.21, 5.66 (baseline first) | 2.07, 2.87, 1.06, mean 2.00% |

So attack maps costs about 4.1% and not 5.75%, and the single-order measurement is biased upward. The
consequence for the attack-maps arithmetic, corrected in place: 4.1% of nodes per second is 0.060
doublings, which at 50 to 70 Elo per doubling is 3 to 4 modeled Elo, so of the -18.0 total about 14 to
15 points are the term making worse decisions rather than the term being expensive. The conclusion
does not change, it strengthens.

## Rook on an open or semi-open file: built and verified

The build, to the user's design. An open file has no pawns of either colour, a semi-open file has no
pawn of the rook's own colour. Flat +25 for a rook on an open file and +12 for a semi-open one, no
diminishing, so the ceiling is +50 with both rooks on open files. The term is on in every phase and
carries its cp in the feature itself, so there is no weight to ramp. The pawn file counts it needs are
already computed for `doubled` and `isolated`, so the cost is one pass over at most ten rook squares.
Built as v4 plus `-DTAPER_ROOKOPEN`, md5 `9db1fb9ad4311aee1b45723aeccc8835`. The +25/+15 variant was
considered and rejected by the user for want of a clear justification.

Verification, with the invariants as the gate and the hand-picked positions as diagnosis only.

A position in which every file carries pawns of both colours must evaluate bit-identically to v4. On
the 4885 sampled positions, 1920 have the term at exactly zero and the build is bit-identical to v4 on
all 1920. On the other 2965 the difference matches the term exactly on all 2965. The default path still
matches the `conf_a` baseline on 4885 of 4885 and the v4 path still matches the v4 binary on 4885 of
4885.

The symmetry test, which is the part worth keeping. On 200 sampled positions and their colour mirrors,
the feature satisfies f(mirror) = -f on all 200 and the full stm-relative evaluation satisfies
eval(mirror) = eval(original) on all 200, for both v4 and the rook-open build. An asymmetric term is
exactly the `pst_kmg` failure mode from earlier in this project, so this is now part of the standard
for every new term rather than a one-off check.

The both-rooks case, which the user asked about. On the sampled positions the term's absolute value has
median 12, p90 25, p99 50 and maximum 50, which is the ceiling by construction. 28.9% of positions carry
at least 25 cp and 2.4% carry the full 50. For scale, the absolute v4 static evaluation on the same
positions has median 181 cp and p90 751 cp, so the maximum the term can contribute is about 28% of a
median evaluation and 7% of the 90th percentile. That agrees with the user's own figure of 35 to 54
percent of one standard deviation: noticeable, not dominant.

Two diagnostic numbers, recorded and not gating. Gate 0 as a first look, correlation with Stockfish's
static eval, v4 against rook-open: opening 0.537 to 0.540, middlegame 0.837 to 0.838, endgame 0.919 to
0.920, all 0.864 to 0.865, so slightly positive in every phase. NPS cost 2.00% by the corrected
protocol, which is 0.029 doublings or about 1.5 to 2 modeled Elo, so the term needs very little gross
gain to pay for itself.

### Pre-registered ladder, locked before the first game

Locked at 10:09 PM on 21 December and not to be changed after seeing a result.

At 1600 games: accept at +12.6 or better, reject at +6.3 or below, and extend to 3200 games only
between +6.3 and +12.6.

At 3200 combined games: accept at +8.9 or better, treat +6.3 to +8.9 as positive-but-unconfirmed, and
reject below +6.3. Positive-but-unconfirmed is a practical verdict rather than a statistical one, taken
on the band pattern, and it is legitimate only because it was written down before the match; it must
not drift into a judgement call after the fact.

Reporting: 800, 1200 and 1600 games with the same band breakdown as the attack-maps match so the
numbers are comparable, and with the band sample sizes next to the band estimates, because in the
positive-but-unconfirmed zone the decision rests on band-level numbers that are much noisier than the
overall.

### Band-pattern rules, locked at 10:10 PM

These apply only in the positive-but-unconfirmed zone, a combined result at 3200 games between +6.3 and
+8.9. They label confidence; they cannot reject.

Each band needs at least 800 games, which gives one sigma of at most 9 Elo. A band counts as a win only
at a signal of 2 sigma or more, which is 18 Elo. With fewer than 800 games in a band the verdict is
band pattern inconclusive. With 800 or more games but a signal under 2 sigma the verdict is band
neutral. Inconclusive and neutral both lead to provisional acceptance; only a 2 sigma band gives a band
win and acceptance with confidence.

The clarification, accepted by the user, and it matters for how this is read later: under these rules
the band pattern can never produce a rejection. The decision to ship a +6.3 to +8.9 result at 3200 games
is taken now, on the grounds that the net is positive, and is not contingent on the bands. A poor band
pattern is therefore not grounds to reject, and must never be treated as such.

For scale, the middle band was 511 games of 1600 in the attack-maps match, so about 1000 at 3200, which
clears the 800 minimum, and the long band was 1014 at 1600 and will be well clear of it.

The pre-registration is now complete: the decision ladder, the design, the invariant, the symmetry test
and these band rules. Nothing in it changes after a result is seen.

### How the depth gap is read at 800, and the unconditional fixed-node check

Recorded at 10:14 PM, before the 800 checkpoint exists. The user's predicted no depth gap rested on an
assumed near-zero NPS cost; the measured cost is 2.00%, and scaling from the attack-maps run, where
4.11% produced a game-level gap of -0.190 plies, gives 0.046 ply per one percent of NPS cost, so about
-0.09 plies is the expected speed cost here and is not evidence of anything wrong.

| game-level depth gap at 800 | reading |
| --- | --- |
| -0.05 to -0.12 | the expected speed cost, continue |
| -0.12 to -0.15 | larger than expected, triggers the fixed-node check |
| beyond -0.15 | behaviour rather than speed, as with attack maps: fixed-node check immediately plus a review |
| +0.05 or deeper | odd, needs a review, since nothing in the term should make the search deeper |

The fixed-node check is unconditional after the 800 checkpoint, whatever the gap is: 300 positions at
100,000 nodes, with the paired depth and its standard error reported next to the game-level gap so the
two can be compared directly. The check is cheap and the information is worth more than the time, so it
is not gated on a threshold.

The user's predictions for the checkpoints, recorded so they can be scored: overall +10 to +20 with a
confidence interval, the middle band of 60 to 99 plies as the place open files should matter most and
where the gain should appear, the long band at 100 or more as neutral because open files matter less in
the endgame, castling unchanged since the term does not touch it, and no depth gap beyond the speed
cost.

## Rook on an open file at 1600: rejected, -3.0 modeled, and the term is inert where it is supposed to work

A = v4 (`367fc57a236bf3878c3a39f23e9a296e`), B = the rook-open build (`9db1fb9ad4311aee1b45723aeccc8835`),
0.1 s a move, book-limit 4000, the same openings played with colours swapped, `--no-sprt`. 1605 games
were recorded and the verdict is computed on the first 1600; all 1605 rows carry unique (opening,
colour) keys, so nothing was duplicated or lost across the chunked runs.

| reading | n | B modeled | 1 sigma |
| --- | --- | --- | --- |
| OVERALL | 1600 | -3.0 | 6.5 |
| LONG 100+ plies | 1016 | -20.9 | 8.4 |
| MIDDLE 60-99 plies | 510 | +21.8 | 11.0 |
| UNDER 60 plies | 74 | +71.4 | 31.2 |

B scored 49.56% (A 459 wins, 696 draws, B 445), modeled -3.0 with a 1 sigma of 6.5 and a 95% interval of
-15.8 to +9.8. Draws 43.5%, mean game length 111.7 plies, 904 games decided by mate.

The ladder, applied as pre-registered: -3.0 is below +6.3, so this is the bottom rung, reject. The
interval spans zero in both directions, so it is not a borderline call. Nothing enters the extension
zone, which means the band rules never come into play: the middle band at +21.8 on a 1 sigma of 11.0 is
1.98 sigma on its own error, short of the 2 sigma bar, so even had the overall landed in +6.3 to +12.6
this band would have read neutral rather than a win, and the band pattern cannot reject in any case.
The under-60 band has 74 games, under the 800-game minimum, so it is not a band reading at all.

Predictions scored, as recorded before the match: overall +10 to +20 (actual -3.0, missed, and the
interval excludes the predicted range), the middle band of 60 to 99 plies as the place the gain should
appear (actual +21.8, the only prediction that landed), the long band neutral (actual -20.9, missed),
castling unchanged (actual 53.7% any for A against 56.6% for B, a 2.9 point shift rather than none), and
no depth gap beyond the speed cost (held, see below).

Castling, four ways: A any 53.7%, kingside 42.2%, queenside 11.5%, none 46.3%; B any 56.6%, kingside
43.1%, queenside 13.5%, none 43.4%. Colour split: A scored 50.9% as white and 50.0% as black, so the
result is not a colour artefact.

### The game-level depth gap is the speed cost, and the fixed-node check says so

Game level: paired depth per move B minus A is -0.089 plies with a 1 sigma of 0.011, at 80735 nodes and
depth 8.56 for A against 78423 nodes and depth 8.47 for B. The reading rule recorded before the match is
0.046 ply per percent of NPS cost, and the measured cost of this term is 2.00%, which predicts about
-0.09. The gap is the predicted size.

Fixed nodes, run on a quiet machine after the match ended, both builds instrumented and searching the
same positions at 100,000 nodes a search, 300 positions:

| position set | v4 depth | rook-open depth | paired B-A | sem | seldepth | sem | deeper / equal / shallower |
| --- | --- | --- | --- | --- | --- | --- | --- |
| first 300 of the 3800-position file, as for attack maps | 6.76 | 6.74 | -0.017 | 0.024 | +0.027 | 0.113 | 20 / 255 / 25 |
| first 300 positions where the term is nonzero | 7.23 | 7.33 | +0.093 | 0.030 | +0.240 | 0.114 | 50 / 226 / 24 |

The second set exists because the term is nonzero on only 47 of the first 300 positions: quiet
middlegame positions mostly have rooks behind their own pawns, so the standard set cannot see the term
at all. Across the whole 3800-position file it is nonzero on 1570 of 3800, with contributions of 12 and
25 cp per rook in the expected distribution. On the positions where it fires, the build searches
slightly deeper at a fixed node budget, not shallower, so the game-level -0.089 is the slower evaluation
and not a change in which moves the search chooses.

### Build recipe, recorded because leaving out one flag silently deletes the term

The v4 recipe is `-DTAPER_WEIGHTS -DTAPER_PAWNSTRUCT -DTAPER_END_ORIG`, and the rook-open build is that
plus `-DTAPER_ROOKOPEN`. In `evaluate()` the line that adds `f[F_ROOKOPEN]` to the score sits inside the
`#ifdef TAPER_END_ORIG` branch, so a build with `-DTAPER_ROOKOPEN` but without `-DTAPER_END_ORIG`
compiles the feature in, fills it, and then never adds it: the result is v4 with no term at all. That
was caught while setting up the fixed-node check, when a first instrumented build showed an identical
static eval to v4 on all 3800 positions and an identical search on all 300. The two match binaries are
not affected; both were built with the full recipe, their md5s are above, and the instrumented builds
were confirmed to reproduce the match pair's eval exactly on the check positions before any of the
numbers above were taken.

One caveat for a reader of the counters block: `src/main.c` prints three fields past the end of a
`uint64_t v[23]` array in the `counters` command, which gcc flags with -Warray-bounds. It is diagnostic
output only, never read by the search, and the fixed-node script takes null_try, null_cut and research
from the `info string extra` line instead. Left unfixed so the record matches what was run.

Rows, log and PGN are in `tools/results/rookopen_clock_1600.jsonl`, `.log` and `.pgn`. Nothing is
merged, the default is not flipped, master is still eaf3f98, and v4 remains the reference build at
+16.1 modeled over v3 and about +33 modeled over the default build. The term stays behind
`TAPER_ROOKOPEN`, off by default.

## LMR table: pre-registration, 22 December

The next term is a late-move-reduction table, chosen by the user at 2:44 PM on the reasoning that the
current LMR is conservative, a depth by move-index table is a search lever, and search changes have paid
where eval terms have not: five of seven eval attempts have now failed. His expected gain is +30 to +50
in two to three hours of work.

**The change.** The reduction is currently a coarse rule inside `negamax_inner`: a quiet non-promotion
move searched outside check, once depth is at least 3 and the move is the fourth legal move or later,
gets `1 + (legal > 8) + (depth >= 6)` plies, so the rule can only return 1, 2 or 3. The table replaces
the rule with `r(d, m) = trunc(0.75 + ln(d) * ln(m) / 2.25)`, indexed by search depth `d` and by `m`,
the number of legal moves already tried, saturating at 64 in both indices. The guards are unchanged, the
existing clamp to `depth - 2` is unchanged, and the re-search conditions are unchanged, so the change is
the reduction schedule and nothing else.

Behind `-DLMR_TABLE`, off by default. The baseline is the source at 41df16e compiled with the v4 recipe,
`-DTAPER_WEIGHTS -DTAPER_PAWNSTRUCT -DTAPER_END_ORIG`, which is the build the last three matches used
(reference md5 `367fc57a236bf3878c3a39f23e9a296e`). The LMR build is that plus `-DLMR_TABLE`;
`-DLMR_TABLE -DLMR_TABLE_INVARIANT` fills the same table with the old coarse rule instead.

**Verification, before any match.**

| check | result |
| --- | --- |
| invariant: table filled with the old rule, must be bit-identical to the baseline | 10 positions at depth 10, same bestmove, same score, same node count, 7573416 nodes against 7573416 |
| static eval unchanged, 3800 positions | 0 differ |
| Gate 0, correlation of our static eval with Stockfish's, 3495 positions | +0.864 overall (+0.537 opening, +0.837 middlegame, +0.919 endgame), identical to the baseline because the eval is untouched |
| throughput, 20 positions at 100 ms, 6 interleaved reps with alternating binary order | ratio 0.9770 +/- 0.0070, a 2.30% +/- 0.70% throughput difference (95% 0.94% to 3.66%) |

The mirror test needs a note. The symmetry test used for eval terms is `eval(mirror) = eval`, and it
still holds here because the eval is bit-identical. The search-level version of it, searching a position
and its mirror and expecting the same node count, does not hold in this engine at all: the baseline
itself returns different node counts on all 100 mirrored pairs tested and mirrors the best move on 81 of
100, because move generation order breaks ties differently for the two colours. So that test cannot gate
a search change, and it is recorded as a limit rather than a pass. What stands in its place: the
reduction inputs are depth, legal-move index, the capture and promotion flags and the in-check flag, none
of which depends on colour, and the median node ratio of the LMR build to the baseline is 0.972 on 100
positions and 0.984 on their mirrors, a 1.2 point difference on a statistic with a standard error of
about 2.5 points.

**The match.** 1600 games at 0.1 s a move, book-limit 4000, `--no-sprt`, the same opening book and
protocol as the rook-open match, colours swapped on the same openings.

**The ladder, unchanged and comparable to the last three matches.** At 1600 games: accept at +12.6 or
better, reject at +6.3 or below, extend to 3200 only between +6.3 and +12.6. At 3200: accept at +8.9 or
better, ship at +6.3 to +8.9, reject below +6.3. The band rules from 21 December carry over unchanged:
a band needs at least 800 games, counts as a win only at 2 sigma, and under that it is band pattern
inconclusive or band neutral, both leading to provisional acceptance; the band pattern can never reject.
Bands stay exploratory, because game length is known only after the game and can itself change with the
build.

**What gets recorded at every checkpoint**, because this is a search change: the node difference at the
match, the depth difference at the match, the fixed-node depth, and NPS, next to the modeled Elo and its
interval.

**Fixed-node depth is expected positive here, and that is the opposite of an eval term.** LMR saves
nodes rather than spending them, so at a fixed node budget the search should reach roughly +0.1 to +0.3
plies more than the baseline. A negative fixed-node result is a bug signal, meaning the reduction is
misfiring or the re-search is consuming what the reduction saved, and it gets investigated rather than
reported as a normal cost.

**How the combination is read**, as the user set it out: depth up, nodes down and modeled Elo up is a
depth gain and is the expected outcome. Depth up, nodes down and Elo flat or negative means the
reductions are too aggressive and are missing tactics. Depth flat, nodes down and Elo up means better
decisions, which is unexpected for LMR and needs a look. Depth down, nodes down and Elo up is odd and
means the reduction is not behaving as modelled.

**Tactical sanity check, not a gate.** 100 WAC positions, about ten minutes, run next to the result. LMR
should not break tactics; if ten or more positions solve worse than the baseline, that is a signal the
reduction is over-aggressive and it is reported with the result rather than blocking anything.

## LMR table at 1600: a null, -0.9 modeled, with the node saving real and the depth gain much smaller than predicted

A = v4 (`367fc57a236bf3878c3a39f23e9a296e`), B = v4 plus `-DLMR_TABLE`, 0.1 s a move, book-limit
4000, `--no-sprt`, the same openings played with colours swapped. 1601 games recorded, verdict on the
first 1600; all 1601 rows carry unique (opening, colour) keys.

| reading | n | B modeled | 1 sigma |
| --- | --- | --- | --- |
| OVERALL | 1600 | -0.9 | 6.5 |
| LONG 100+ plies | 1015 | +5.8 | 8.2 |
| MIDDLE 60-99 plies | 507 | -12.3 | 11.3 |
| UNDER 60 plies | 78 | -13.4 | 28.7 |

B scored 49.88% (A 447 wins, 710 draws, B 443), modeled -0.9 with a 1 sigma of 6.5 and a 95% interval of
-13.6 to +11.8. Draws 44.4%, mean game length 112.3 plies, 890 games decided by mate. The ladder,
applied as pre-registered: -0.9 is below +6.3, reject at the bottom rung, and the interval spans zero.

**The band split is a diagnostic, not a finding.** Two independent nulls on the same book have now
produced opposite band signatures: rook-open read -20.9 in the long band and +21.8 in the middle,
this build reads +5.8 in the long band and -12.3 in the middle. With one sigma of 8 to 11 on bands of
500 to 1000 games, that is what noise looks like, and the split is recorded here only so the next
reader can see it was checked.

### What the change did to the tree

| quantity | A (v4) | B (LMR table) | difference |
| --- | --- | --- | --- |
| nodes per move at the match | 80990 | 79416 | -1.94% |
| depth per move at the match | 8.59 | 8.59 | paired +0.009 plies, 1 sigma 0.010 |
| depth at 100,000 fixed nodes | 6.76 | 6.81 | paired +0.050 plies, sem 0.025 |
| seldepth at 100,000 fixed nodes | 17.75 | 17.93 | paired +0.173, sem 0.094 |
| per position at fixed nodes | | | B deeper on 33, equal on 247, shallower on 20 of 300 |
| throughput before the match | | | 2.30% +/- 0.70% difference, 6 interleaved reps |

So the reduction does save nodes, 1.94% of them at the match and with the same depth in hand, and at a
fixed node budget it converts a little of that into depth: +0.050 plies, two standard errors from zero.
The pre-registered expectation for a search change of this kind was +0.1 to +0.3 plies, and the measured
value is about a third of the lower bound. Against the reading table fixed before the match, this is
depth flat with nodes down and modeled Elo flat, which is not the expected row (depth up, nodes down,
Elo up) and not the over-aggression row either (depth up, nodes down, Elo flat or negative): the
reduction is saving nodes without turning them into measurable depth at the time control played.

The fixed-node set question does not arise the way it did for rook-open. An eval term is zero wherever
its feature is absent, which is why the standard 300 positions saw the rook-open term on only 47 of them.
LMR fires on every quiet late move of every search, so every position is affected: at depth 8 the two
builds return different node counts on 300 of 300 positions. There is no inert subset to separate out,
and the standard set is the right set here.

### WAC tactical check, reported as a signal and gating nothing

First 100 positions of the standard WAC suite, 500 ms a position, both builds, best move compared to the
recorded solution after converting SAN to UCI: baseline solves 87, the LMR build solves 90. No position
solves for the baseline and not for LMR; three solve for LMR and not the baseline. On this suite the
reduction is not losing tactics, and there is no over-aggression signal to report.

Castling: A any 54.3% (kingside 43.5, queenside 10.8, none 45.7); B any 54.8% (kingside 43.7, queenside
11.1, none 45.2). Colour split: A 51.2% as white and 49.1% as black.

Rows, log and PGN are in `tools/results/lmr_table_1600.jsonl`, `.log` and `.pgn`. Nothing is merged, the
default is not flipped, master is still eaf3f98, and v4 remains the reference build at +16.1 modeled over
v3. The table stays behind `-DLMR_TABLE`, off by default. The WAC suite was taken from the published
`wac.epd` and only its FEN and best-move fields were read.

## NNUE: the replacement eval, the data doubling, and the bank at +182.8

### What was built

A trained evaluation replacing the hand-tuned one, 768 sparse inputs to 256, then 512 to 16, then
16 to 1: 205,089 parameters. Feature set is twelve piece-colour planes by 64 squares per perspective,
the same 768 the classical evaluation's terms are keyed on. Training data is generated by the engine
playing itself with the classical eval and Stockfish's static evaluation as the label, split by game
and never by position, so no game appears on two sides of a split.

Two datasets. The first to 2.5M unique positions, 3,034,982 rows, split 2,099,961 / 200,031 /
200,008 with zero games on two sides, ten positions per parameter. The second to 4,200,000 unique,
4,734,982 rows across 51,131 games at 82.1 rows a game, split 3,799,958 / 200,029 / 200,013 across
46,227 / 2,453 / 2,451 games with zero games on two sides, 18.53 positions per parameter.

Training, five epochs, lr 0.003 cosine with 2 percent warmup, checkpointed and resumable:

    dataset  epoch 1 train/val   epoch 5 train/val
    2.5M     0.21654 / 0.17014   0.10262 / 0.12541
    4.2M     0.21654 / 0.17014   0.10368 / 0.11539

Train error slightly higher and validation error clearly lower on the larger set, which is less
memorising and better generalising.

### The gate, before any match

Correlation against Stockfish static on the same held-out positions, all three measured on one
200,013-position test set: the 4.2M net r 0.966 MAE 101.9 cp, the classical r 0.8805 MAE 199.7 cp,
and the 2.5M net had been r 0.964 MAE 106.4 on its own test set. Through the engine end to end the
net reports r 0.9660 MAE 101.9, matching the trainer, and the quantised integer pipeline reproduces
the float net at r 0.999660 MAE 8.13 cp.

Doubling the data bought +0.002 r and -4.5 cp MAE: small, and expected, because correlation was
already near its ceiling. The gain showed up in play instead, which is the point of measuring both.

### The standard match, and what the bank means

The first NNUE standard-protocol match, 472 games, put the 2.5M net at 68.96 percent over classical
v4, modeled +138.7 Elo with a 95 percent interval of +104.8 to +172.6. That was the bank until the
data doubling was measured as a whole configuration.

    match                                   games  B score  modeled Elo   95 percent interval
    2.5M net, futility off, v. classical v4   472   68.96%       +138.7     +104.8 to +172.6
    futility on v. off, both 2.5M net         400   54.75%        +33.1      -1.1 to +67.3
    futility on v. off, both 4.2M net         800   52.56%        +17.8      +5.6 to +40.0
    4.2M net v. 2.5M net, both futility on    800   55.37%        +37.5     +12.7 to +62.3
    4.2M net with futility, v. classical v4   400   74.10%       +182.8    +163.0 to +202.6

All at 0.1 s/move, 4000 book openings from both colours, hash 128, standard protocol, KAT gate
enforced, build flags verified from the binaries. Rows and manifests in `tools/results/`:
`nnue_std_472.jsonl`, `futility100_clock_400.jsonl`, `fut42m_h25_800.jsonl`, `data2x_800.jsonl`,
`bank400_v4.jsonl`.

The bank figure is the last row: +182.8 with a 95 percent interval of +163.0 to +202.6, from a fixed
pre-registered 400-game sample. The steps sum to +194.0 and the measured total is 11.2 below that,
with about 13.2 of combined uncertainty, so the sample cannot separate independent composition from a
small overlap between data and futility. Both are consistent with the data and neither is claimed.

### The data match isolates the data

Same architecture on both sides, futility on both sides, so the only difference was which net: nodes
per move 92,827 against 93,348, ratio 0.9944, and depth per move 9.175 against 9.174, identical to
three decimals. Same search, same speed, same depth, different answer, 55.37 percent. The gain is
evaluation quality and nothing else, which is what the data step was for.

### Futility: shipped-probable, then re-tested, then accepted on a fixed sample

At base 100 against the same net with futility off, 400 games at the old eval: 54.75 percent, +33.1
modeled, 95 percent interval -1.1 to +67.3, LLR +0.50 undecided, nodes per move 0.901, depth per move
1.050. Label `SHIPPED_POSITIVE_EV` with an obligation to re-test on Elo at the first evaluation change.

Re-tested at the new eval, 800 games: 52.56 percent, +17.8 modeled, 95 percent interval +5.6 to
+40.0, LLR +0.88 undecided because H1 of +25 sat above the observed effect. Nodes per move 80,922 off
against 70,852 on, 12.4 percent fewer, depth per move 8.633 off against 8.996 on, plus 0.363 ply. A
speed change carrying positive Elo, which is the one case in that quadrant.

Accepted on the fixed sample, explicitly not on an SPRT bound. The acceptance covers the Elo question
at this evaluation and, with the signature, the speed axis. It is not a claim of unconditional safety.

### Instrument faults found and fixed, all of the same family

One value applied to two things that differ, or a statistic used to answer a question it was not
configured for. Each was fixed with a guard whose failure is visible to a script:

- `--require-build` applied to both sides of a match whose sides differ in a compile-time flag by
  design, which refused to start the futility retest. Added `--require-build-a` / `--require-build-b`.
- Classical v4 predates `buildinfo` and cannot self-report. Added `--require-md5-a` /
  `--require-md5-b`: provenance by content hash, v4 verified as `367fc57a236bf3878c3a39f23e9a296e`.
- The closing rate line divided total games in the file by the current chunk's seconds, printing
  26,989 games/hour for a match running at about 400. It now reports games played this run.
- `--min-games`, so an SPRT stopping point cannot be quoted as a strength figure.
- The SPRT itself was validated against theory on synthetic games (`tools/sim_sprt_llr.py`), 1000
  trials per cell: measured LLR per game matches closed form within 1.045 to 1.074 where the
  comparison is well conditioned. The instrument is sound; the placement was not.

The placement lesson is in `DECISIONS.md`: H1 is the minimum effect worth shipping, not the expected
effect, and the LLR grows fastest when H1 sits on the truth and slower as it moves away either way. An
H1 of +5 against a +37.5 effect took 800 games to reach LLR +1.17; an H1 of +150 against a +182.8
effect accepted at 10 games with an interval of plus or minus 154, which is why the bank figure comes
from a fixed sample and never from an SPRT bound.

### State

Branch `king-safety`, master untouched at `eaf3f98`. Nothing merged, the default branch is not
flipped. The reference build is classical v4 plus the taper flags and `-DFUTILITY`; `make check`
enforces the flags from the binary itself. The net is `src/nnue_weights_v2.h`, the previous 2.5M
weights are kept at `/tmp/nnue/nnue_weights_v2_25m.h` and the build is reproducible from
`tools/gen_nnue_v2_trained.py`.

## King bucketing at 8.4M: better fit, no Elo, and why

Four king buckets on the 8.4M dataset, which was generated and split for this
test specifically because the earlier bucketing attempt was data-starved.

    dataset     8,934,982 rows, 8,400,000 unique, 98,902 games at 84.9 rows/game
    split       train 7,999,929, validation 200,038, test 200,033, 0 games on two sides
    shape       4 buckets x 768 features -> 256 -> 16 -> 1, 794,913 parameters
    data        10.06 positions per parameter
    epochs      ep3 0.12465/0.13020, ep4 0.11006/0.11591, ep5 0.10199/0.11327
    heldout     r 0.967, MAE 99.8 cp   (plain 4.2M net: r 0.966, MAE 101.9)
    engine      r 0.9702, MAE 98.5 cp on 2000 fresh positions (plain: 0.9660, 101.9)
    quantised   float vs integer r 0.999034, MAE 14.32 cp (plain: 0.999660, 8.13)

Match, 0.1 s/move, 4000 book openings, fixed 400-game sample, both sides with
futility on, KAT gate at 5000 nodes:

    bucketed 88 W / 220 D / 92 L, 49.50 percent
    modeled -3.5 Elo, 1 sigma 8.7, 95 percent interval -20.9 to +13.9
    nodes/move 98,642 v 104,015 (5.2 percent fewer), depth/move 9.420 v 9.503

The fit gain is real and small; the evaluation cost is real and cancels it. This
is a null on Elo at this cost structure, not a verdict on bucketing: the data
axis is spent, evaluation cost is a new axis with its own hypothesis to test, and
the quantisation loss is recorded as a known defect rather than a rescue.

Three engineering changes came out of the run and are kept:

- the bucketed shape in the trainer, the header generator and the engine, with
  the bucket part of the accumulator's identity so a king move rebuilds that
  perspective rather than patching it. NN_BUCKETS of 1 is bit-identical to the
  pre-bucket engine on 150 positions.
- `split_dataset.py` rewritten to stream: the first version held 8.9M rows as
  Python strings and was OOM-killed twice with no output.
- `sprt.py --kat-nodes`, recorded in the manifest. The KAT's default 2000 nodes
  failed this net on one draw against a random mover (19.5 of 20, LLR +1.50,
  orientation correct) and passes at 5000; the gate configuration is now part of
  the record rather than an invisible default.

Rows and manifest: `tools/results/bucket400.jsonl` and `.manifest`.

## The 8.4M data doubling: better fit, no measurable Elo

Plain net retrained on the same 8.0M training split, everything else unchanged.

    shape      768 -> 256 -> 16 -> 1, 205,089 parameters, one bucket
    epochs     ep1 0.19315/0.15628, ep2 0.14261/0.13823, ep3 0.12490/0.12339,
               ep4 0.11138/0.11173, ep5 0.10373/0.10913
    heldout    r 0.969, MAE 98.1 cp (plain 4.2M net: r 0.966, MAE 101.9)
    engine     r 0.9701, MAE 99.2 cp on 2000 fresh positions (4.2M: 0.9660, 101.9)
    quantised  float vs integer r 0.999439, MAE 10.32 cp

Match, 0.1 s/move, 4000 book openings, fixed 400-game sample, no SPRT, both
sides with futility on, KAT gate at 5000 nodes:

    8.4M net 94 W / 223 D / 83 L, 51.38 percent
    modeled +9.6 Elo, 1 sigma 17.4, 95 percent interval -24.5 to +43.7
    nodes/move 96,749 v 98,865 (2.1 percent fewer), depth/move 9.448 v 9.504

The expectation was plus 20 to plus 40 for a data doubling; the point estimate is
under a quarter of the +37.5 the first doubling gave, and the interval still
covers the whole band, so it neither confirms nor refutes the expectation. The
plain reading is diminishing returns: at 400 games a +9.6 effect cannot be
separated from zero, and resolving it would need about 5,000 games.

Rows and manifest in `tools/results/plain84_400.jsonl` and `.manifest`.



## Legality pre-test (king-safety branch)

Pin detection and the post-make in_check exemption, with a king-destination test
in place of the make for king moves. En passant, castling and every in-check node
still go through make-and-test.

Tree identical: perft suite clean, gate depth 10 at 6,516,920 nodes with the same
scores and PVs, a 3,000-position differential over 101,697,186 nodes with 0
disagreements, and a verify build clean at gate depth 12.

Speed on the network path at depth 11, six positions, alternating, node counts
identical: 1 to 1.6 percent faster (0.9840 sd 0.0097 over four pairs; 0.9898 sd
0.0046 over three). Pins without the exemption are 0.9 percent slower, so the
pin scan costs about what the in_check call it removes costs.

Not released. The 8 to 11 percent the arithmetic predicted is not there: the
illegal rejections it counted are 0.004 to 0.012 a node outside check, and the
0.16 to 1.45 a node in the reference sit at in-check nodes, which this change
leaves alone. Recovering them needs evasion-only generation, not a pre-test.

Shipping measurement against `main` itself, counters compiled out of the release
build: depth 11, six positions, alternating, node counts identical, 0.9786 (sd
0.0027, three pairs), 2.1 percent faster. `-DLEGAL_PRETEST_OFF` restores
make-and-test; `-DINSTRUMENT` restores the counters.


## Evasion generation

In check, generate only the moves that can answer it: king moves, captures of the
checking piece, blocks of its line. Double check reduces to king moves; en passant
is kept and left to make-and-test.

Tree identical: perft unchanged, gate depth 10 at 6,516,920 nodes with the same
scores and PVs, and an `evasioncheck` differential over 111 million nodes and
107,941 in-check nodes with 3,024,561 moves dropped and zero disagreements. The
four edge cases (double check, en passant evasion, castling while in check, a
pinned piece capturing its pinner) checked against make-and-test.

Speed on the network path at depth 11, six positions, alternating, node counts
identical: 13.2 percent faster (mean ratio 0.8685, sd 0.017, thirteen pairs across
three runs). The estimate was 5 to 8 percent; the extra is the ordering and scoring
work skipped when an in-check node has five moves rather than thirty.

`-DEVASION_GEN_OFF` restores the full list.


## Move generation over the bitboards

The generator walks the side's own piece bitboard instead of all 64 squares, and
takes slider rays from the attack table instead of walking them. The emission
order is unchanged, so the list is identical move for move.

Tree identical: a genhash over every generated list in a depth-3 walk (3,088,441
lists, 110,625,860 moves) matches between the mailbox and bitboard builds; perft
unchanged; gate depth 10 at 6,516,920 nodes with identical scores and PVs.

Speed on the network path: 3.0 percent at depth 11 (0.9680 sd 0.0019 and 0.9737
sd 0.0036 in two runs of four pairs) and 0.9686 at depth 12, node counts
identical. The profile had attributed 18 to 19 percent to generation; the scan was
not the expensive part of it.

-DMB_BITBOARDS_OFF restores the mailbox generators.
