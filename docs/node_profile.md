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
