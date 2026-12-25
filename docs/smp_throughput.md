# Thread throughput and the hardware ceiling, 25 December

## What the machine is

A Kaggle CPU session, read from /proc/cpuinfo inside a running kernel: 4 logical
CPUs, `cpu cores: 2`, `siblings: 4`, one socket, Intel Xeon @ 2.20 GHz, AVX2
present. Four vCPU means two physical cores, each with two hyperthreads.

## Throughput

Same eight positions, same fixed time per position, nodes summed over every
thread, one run on one host, so the ratios are comparable:

| threads | nodes/s | ratio | depth sum |
|---|---|---|---|
| 1 | 813,211 | 1.00x | 68 |
| 2 | 1,460,958 | 1.80x | 68 |
| 4 | 1,704,105 | 2.10x | 62 |
| 8 | 1,722,304 | 2.12x | 65 |

The curve saturates at about 2.1x, and that is the hardware: two physical cores
give close to 2x, and the second hyperthread on each core adds about 17 percent
on top. Eight threads add nothing.

Absolute nodes per second differ between hosts (1.3M and 0.7M per second at one
thread were both seen today), so only within-run ratios mean anything.

## It is not the transposition table

Same 4-thread run with the table at four sizes:

| table | 1-thread nodes/s | 4-thread nodes/s | ratio |
|---|---|---|---|
| 4 MB | 715,721 | 1,467,863 | 2.05x |
| 16 MB | 682,334 | 1,515,456 | 2.22x |
| 128 MB | 704,902 | 1,516,738 | 2.15x |
| 512 MB | 711,650 | 1,523,236 | 2.14x |

Table size does not move the ratio, so memory traffic from table probes is not
the limit. The limit is the number of physical cores.

## Depth, which is what strength follows

Depth sum at 1, 2, 4 and 8 threads: 68, 68, 62, 65. Four threads buy 2.1x the
nodes and no extra depth. That is the whole explanation of the strength results:
the extra nodes are spent re-searching what the other threads already searched,
so the main thread finishes the same iteration it would have finished alone.

Making helpers join at the main thread's depth instead of running their own
ladder from the bottom (commit 8e94d81 and after) leaves throughput unchanged at
2.15x against 2.21x, as it should: duplicated work costs nodes, not nodes per
second. It also does not recover depth at 4 threads, which stays at 60-62 against
65-68 at one thread.

## What follows

- On a Kaggle CPU session, "4 threads at 4x" is not available at any
  implementation quality, because the session has two physical cores. A claim
  about 4x scaling needs a machine with four physical cores to test it on.
- The gain that is available on this hardware is about 2.1x nodes, and it only
  turns into strength if those nodes buy depth. Today they do not.
- The next real change is to stop having every thread search the same full
  window at the same depth: narrower windows and different root orders for the
  helpers, so their work produces cutoffs the main thread can use, with their
  depths staggered.
