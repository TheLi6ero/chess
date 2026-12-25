# Measuring SMP on a machine with four physical cores

Everything below runs from this repository on any x86-64 Linux box with gcc and
four physical cores. Nothing here needs Kaggle or this sandbox.

## What to build

The engine with the depth-5 net, the same build recipe every recorded result
uses:

```
python3 tools/gen_nnue_v2_trained.py net_d5.txt      # writes src/nnue_weights_v2.h
make nnue                                            # gcc -O3 ... -mavx2 -mfma -DNNUE_V2
python3 tools/check_build.py --binary ./engine_nnue   # must print every flag = 1
```

`net_d5.txt` is in the `chess-smp-build` dataset (md5
874a713d95eceb3dacd93e69637635ca). If the header is already in `src/`, skip the
first line; check its first line names that file.

## What to run

**1. Throughput and depth.** Eight positions, fixed time each, nodes summed over
every thread, the depth the main thread reached:

```
for t in 1 2 4 8; do ./engine_nnue smpbench 1000 $t 128; done
```

Each line reads `SMPBENCH threads <t> ... nodes <n> elapsed <s> nps <r> depthsum <d> hash_mb 128`.

**2. Strength, if throughput looks right.** One game at a time, so the four-thread
side can own the machine:

```
python3 tools/parallel_match.py --a ./engine_nnue --b ./engine_nnue \
  --sprt tools/sprt.py --book tools/book/2moves_v1.epd --book-limit 4000 \
  --movetime 0.1 --hash 128 --max-games 400 --jobs 1 \
  --threads-a 1 --threads-b 4 --elo0 0 --elo1 15 --alpha 0.05 --beta 0.05 \
  --out match_4v1.jsonl
```

Side A is one thread and the runner reports A's score, so **4 threads doing well
means A's score below 50 percent**. Read the `FINAL` line.

## What to send back

The four `SMPBENCH` lines and the `FINAL` line, plus `nproc` and the
`cpu cores` / `siblings` lines from `/proc/cpuinfo`, so the machine is on the
record rather than assumed.

## What counts as a real gain

- **Throughput:** 4 threads at or above 3.4x the one-thread rate (85 percent of
  linear). Below 3.0x, the machine or the build is not giving four threads four
  cores and the run is not informative.
- **Depth:** the depth sum at 4 threads at least one ply above the one-thread
  sum (68 on the eight-position bench on a two-core box). Depth is the number
  that matters; nodes per second without depth buys nothing.
- **Strength:** SPRT accepts H1, that is the LLR at or above +2.944, with the
  four-thread side stronger. Report the modeled Elo with its 1 sigma and 95
  percent interval and the time control.

If throughput scales but depth does not, the helpers are duplicating work and the
next change is in the parallel search, not in the table or the machine.
