# Lazy SMP in our engine: what was changed and why it is safe

25 December. Written after the code, before any match was played with it.

## The shape

`Threads` is a UCI option, default 1, range 1 to 64. With 1 nothing about the
search changes: no thread is created and every path below is the old path.

With N greater than 1, `search_go` starts N-1 helper threads. Each helper gets
its own copy of the root `Position` and its own `SearchState`, and all of them
share the one transposition table. Helper i skips the first `1 + (i mod 3)`
iterations and then follows the normal iterative deepening, which is enough to
make the threads diverge into different parts of the tree while still filling
each other's table. Every thread publishes the result of each iteration it
completes, and the published result is the deepest iteration any thread has
finished, so whichever thread gets deepest first is the one that reports. The
main thread prints the info lines and the bestmove, using the published move if
a helper got deeper than it did.

## What had to change to make it safe, and why each change is enough

**Per-thread search state.** Every mutable field of a search was already in one
`SearchState` struct (killers, history, move stack, repetition keys, root move
list, node and time limits, depth, best move). It is now an array of those
structs plus a thread-local pointer, and the name `S` is a macro over that
pointer. That is why the single-threaded search below it is unchanged line for
line: every `S.x` still means "this thread's x".

**The transposition table.** This was the real work. The table was an array of
16-byte structs, and a second thread could read one half-updated: a reader could
take a new key with an old score, which is a wrong answer rather than a crash,
and it would show up as a handful of bad moves per game and nothing else.

It is now two 64-bit words per entry, each atomic, with the key stored XORed
with the data word:

    ver = key ^ dat,   dat = score | move | depth | flag | age

A reader loads `dat` then `ver` and accepts the entry only if `ver ^ dat` is the
key it wants. A writer stores `dat` then `ver`. Any interleaving of the two
words is either the consistent pair or a failed key check: a reader that catches
the new data word with the old key word computes `key_old ^ dat_old ^ dat_new`,
and a reader that catches the old data word with the new key word computes
`key_new ^ dat_new ^ dat_old`; neither equals the key being probed unless the two
data words are equal, in which case the answer is the same either way. So a torn
pair is always a miss, never a wrong score, and no reader ever waits for a lock.
The fields are the same as before, with the age narrowed to 6 bits, which only
affects replacement preference.

**Stopping.** The stop flag is one atomic integer that any thread can set, so
`stop` and the time limit stop every thread, not just the one that noticed.

**The NNUE accumulator.** It was a global stack indexed by ply (`nn_acc`,
`nn_bkt`, `nn_valid`, `nn_sp`, `nn_ready`). It is now thread-local: each thread
accumulates for its own board. The weight tables are read-only after
initialisation, which happens before any thread is created.

## What was checked before any match

- perft, the full built-in suite, old build against new build: every count
  identical, 6 positions to depth 5 or 6 including startpos depth 6 at
  119,060,324.
- fixed-depth search, old against new, Threads 1: best move, score and node
  count identical on all 10 positions at depth 8. Node counts are the strict
  test, since any change in the table, the ordering or the pruning moves them.
- ThreadSanitizer, `-fsanitize=thread`, 4 threads and 8 threads, five positions,
  fixed depth and timed searches: zero warnings.
- KAT gate (`tools/kat_sprt.py`, 20 games, random mover against our engine,
  5,000 nodes): PASS with the new build, same line as before.

## What is not claimed

Lazy SMP's gain is not uniform and not additive: the threads duplicate work, and
how much they gain depends on how well the shared table is used. The numbers for
this engine are the next measurement, not this document.
