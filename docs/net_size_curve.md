# Evaluation cost against net size, measured

Six builds of the same source with nets of different shapes, pseudo-random
weights of the right scale through the engine's own synthetic path
(`-DNNUE_SYNTH`, `NN_SYN_H1`, `NN_SYN_H2`). Weight values do not change the cost,
so they are not trained. One thread, 128 MB hash. Nodes a second from a fixed
two-second search, and nodes and depth from 0.1 s a move over the same 60
positions from the round-1 catalogue.

## Capacity in the feature transformer, dense layer at 16

| parameters | H1 | ns per node | nodes at 0.1 s | depth at 0.1 s |
| --- | --- | --- | --- | --- |
| 205k | 256 | 748 | 88,290 | 5 |
| 1.02M | 1280 | 2,091 | 24,771 | 5 |
| 2.05M | 2560 | 3,696 | 15,489 | 4 |
| 5.12M | 6400 | 8,803 | 6,592 | 3 |

The knee is the first step: 205k to 1M is 2.8 times the cost per node, and each
doubling after that is 1.7 to 2.4 times. Nothing flattens.

## Where the cost is: transformer against dense, at the same parameter count

| ~600k parameters | H1 | H2 | ns per node | depth at 0.1 s |
| --- | --- | --- | --- | --- |
| transformer-heavy | 768 | 16 | 1,359 | 5 |
| dense-heavy | 256 | 768 | 15,034 | 4 |

Eleven times the cost for the same number of parameters. At the current shape the
dense layer is about 89 percent of the evaluation and the sparse transformer
about 11 percent, from the December experiment where H2 of 16 to 32 added 8,192
multiplies and cost 331 of the 372 nanoseconds per node.

The transformer still costs something, and it is cache rather than arithmetic: a
position touches at most sixteen rows, so the multiply count grows slowly, but
the first-layer table is 196 kilobytes at H1 of 256, 983 kilobytes at 1,280 and
4.9 megabytes at 6,400, so every evaluation begins missing cache.

## What the depth column is and is not

These builds carry synthetic weights, so their trees are not the trained net's
tree. The trained 205k net reaches depth 7 at 0.1 s with 95,630 nodes; the
synthetic build of the same shape reaches depth 5 with 88,290. The node counts
are the honest speed measure. The depths are indicative only.

## 30M parameters, extrapolated rather than built

Capacity in the transformer at 30M means H1 of about 39,000 and a 30-megabyte
table: roughly 55 microseconds a node, about 18,000 nodes a second against
today's 1.34 million, so at 0.1 s a move about 1,800 nodes, which is depth 2 or
3. In the dense layer it is far worse. A 30M net at this time control is a weaker
engine, not a stronger one.

## Where the cheap capacity is

King buckets, already in the engine: the first-layer table is indexed by the
perspective's own king, so `NN_BUCKETS` of 4 multiplies the table by four - four
times the parameters - while the number of active features per evaluation is
unchanged. No arithmetic cost, only the cache pressure of the larger table. This
is the same conclusion DECISIONS.md already records: widen the features, never
the hidden layer.
