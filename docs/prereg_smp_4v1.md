# Pre-registration: 4 threads against 1, our engine against itself

Written on 25 December 2026, before the match kernel is pushed. Nothing below
may change after the first game.

## Question

How much does Lazy SMP gain in this engine, at 4 threads against 1, on a machine
with four cores and nothing else running?

## The two engines

The same source, the same net (depth-5, md5 874a713d95eceb3dacd93e69637635ca),
the same build recipe and the same compiler, built twice from the same tree:
once as the engine that played every recorded match before today, and once with
Lazy SMP. Both are this build; the difference between the two sides of the match
is only the thread count.

- side A: Threads 1
- side B: Threads 4
- Hash 128 MB for each engine, shared across threads on side B
- 0.05 s a move for both, no increment

## Why the games are played one at a time

Side B needs all four cores to itself. Playing four games at once would put
sixteen threads on four cores and measure contention instead of scaling. So the
match runs with one game in flight, which is slower but is the only honest
arrangement for a thread-count comparison.

## Decision rule

SPRT with H0 at 0 Elo and H1 at plus 15 Elo, alpha = beta = 0.05, bounds -2.944
and +2.944, cap 400 games. LLR at or above the upper bound: accept H1, report at
least plus 15 modeled Elo for 4 threads. At or below the lower bound: accept H0,
report that no gain of plus 15 was demonstrated. 400 games with the LLR inside
the bounds: undecided, report the score with its interval and say so.

Every Elo is modeled from the match score, carries its 1 sigma and 95 percent
interval, and is stated with the time control. A stopping point is a decision,
not a strength figure.

## Prediction, recorded before the run

A well-tuned engine gains roughly 50 to 70 Elo per doubling; a simple one gains
less, because its threads duplicate more work and its table is smaller. This
engine has one bucket and a simple search, so the expectation is that 4 threads
beats 1 thread by somewhere between plus 40 and plus 120 modeled Elo, and that
the lower half of that range is more likely than the upper.

## What this cannot establish

It says nothing about how the gain compares with Stockfish's, which scales
better; nothing about 8 or 16 threads; and nothing about the open question of
whether search and quiescence or the king-safety attack maps are the better
target next. It also cannot separate "more nodes" from "better nodes": a 4-thread
search at a fixed time gets more nodes, and this run does not decompose the gain
into those two parts.
