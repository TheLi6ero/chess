# Pre-registration: Lazy SMP with silent helpers, 2 and 4 threads against 1

Written on 25 December 2026, before the kernels below are pushed. Nothing here
may change after the first game.

## What changed since the last measurement

With helpers allowed to publish their iterations, 4 threads lost 70.0 modeled Elo
to 1 thread over 372 games (1 sigma 18.4, LLR +2.96, accept H1) while 2 threads
was +12.2 modeled Elo (1 sigma 17.4, undecided). The change now is one rule:
helpers fill the transposition table and never report. Only the main thread's
completed iteration can become the played move. Everything else is identical:
same build, same net (depth-5, md5 874a713d95eceb3dacd93e69637635ca), Hash 128 MB
shared, one game in flight, SPRT H0 0 / H1 +15, bounds plus or minus 2.944.

## The three runs

| run | sides | time a move | cap |
|---|---|---|---|
| A | 1 thread against 2 threads | 0.05 s | 400 games |
| B | 1 thread against 4 threads | 0.05 s | 400 games |
| C | 1 thread against 4 threads | 0.2 s | 250 games |

Side A is always 1 thread; the runner reports side A's score, so a positive
modeled Elo for the side under test means side B scored above 50 percent. (The
depth-5 report earlier today read this backwards; the sign convention is written
here so it cannot happen again.)

## What a real scaling gain looks like, recorded before the run

At 4 threads on four vCPU shared with a 1-thread opponent, a real Lazy SMP gain
would be at least +25 modeled Elo for 4 threads with the 95 percent interval's
lower bound above zero, in at least one of runs B and C, and it should be larger
in C than in B, because duplicated work costs less at a longer time control.

At 2 threads, a real gain would be at least +15 modeled Elo with the lower bound
above zero in run A. The expectation from the engine literature for a simple
engine is +30 to +70 per doubling; anything much below that is a weak
implementation rather than a noisy measurement.

## What would make me conclude that Lazy SMP is the wrong shape here

Any one of these, on the runs above, and I stop chasing it:

- 4 threads at or below 0 modeled Elo at both time controls, with the 95 percent
  upper bound below +15 in both. That is a decision that more threads do not
  help, not a bug to keep hunting.
- 2 threads at or below 0 modeled Elo with the upper bound below +15.
- a gain that appears at 0.2 s but not at 0.05 s and stays under +15 at 0.05 s:
  that says the engine is too weak per node for threads to matter at the time
  controls we actually play, and the conclusion is "leave SMP in, off by default,
  revisit when the eval is stronger".

In that case the finding is recorded as: Lazy SMP is implemented, safe, and
measurably worthless in this engine at this eval, and the next work is not more
threads.

## What this cannot establish

It cannot separate "the eval is too weak for extra depth to matter" from "the
table is too small and the threads thrash it" at 128 MB. It says nothing about
8 threads, nothing about a stronger eval, and nothing about how our scaling
compares with Stockfish's.
