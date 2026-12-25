# Pre-registration: continuation of the depth-5 match, games 305 to 1,200

Written on 25 December 2026, after the first 304 games and before the
continuation kernel is pushed. Nothing below may change after the next game is
played. This is a continuation of `docs/prereg_match_d5_full_1_6m.md`, not a
reinterpretation of it.

## Why there is a continuation

The first 304 games stopped on the pre-registered rule: at game 301 the LLR
crossed the +2.9444 bound at +2.9461 and the runner stopped. Three games already
in flight then finished and were appended, so the 304-game record recomputes to
LLR +2.9397, 0.005 below the bound. A decision sitting 0.005 from the boundary
cannot be acted on, and the rule's own answer depends on which of those two
records you read. The fix is more games, under a rule fixed in advance.

## What does not change

- the two engines: the same two net files, control md5
  28ed0bf19e3237d6cfa633b043d749a4, depth-5 candidate md5
  874a713d95eceb3dacd93e69637635ca, built by the same reference recipe, control
  engine md5 09a04bd9be61bdaf416537e0173f05f6 and candidate engine md5
  f61bdbee4c7d4dcfdbdf5e83e29bccd5
- the protocol: 0.1 s a move, hash 128 MB, one thread each, 2moves_v1 openings,
  every opening from both colours, four games at a time
- the hypothesis pair: H0 at 0 Elo, H1 at plus 15 Elo, alpha = beta = 0.05,
  bounds -2.9444 and +2.9444
- the record: the same file, resumed at game 305. The 304 games already played
  are replayed into the test and are not replayed on the board; new openings come
  from the book from opening 152 onward.

## Stopping rule for the continuation

Play until either:

- the LLR is at least 0.2 clear of a bound, that is at or above +3.1444 or at or
  below -3.1444. Stop there and report a decision; or
- the record reaches 1,200 games, the cap the original pre-registration named.
  Stop there and report the score as undecided.

Report which of the two ended it. The 0.2 margin exists so that the stopping
value is not itself sitting on the boundary.

## How the result is read

- stopped at or above +3.1444: the depth-5 candidate is stronger than the static
  control, at least plus 15 modeled Elo, reported with its 1 sigma and 95 percent
  interval and the time control.
- stopped at or below -3.1444: no gain of plus 15 was demonstrated, and the
  direction is the control's.
- reached 1,200 games: undecided. Report the score, the modeled Elo, the 1 sigma
  and the 95 percent interval, and say the run did not separate the two.

## Gate

The KAT known-answer test at 5,000 nodes must pass before the first game. The
kernel exits without playing if it does not, and the pass line is in the log. The
harness and its random-move opponent are shipped into the dataset for this run;
they were missing from the previous two matches, which therefore played ungated.

## Prediction, recorded before the run

The point estimate is +83 modeled Elo for the candidate with a 1 sigma of 20.5.
On that estimate the LLR should clear +3.1444 well before 1,200 games. If the
true effect is nearer the plus 15 that H1 names, the LLR will hover near the
bound and the run will reach 1,200 undecided.

## What this run can and cannot establish

It settles the sign and rough size of the difference between these two nets at
this time control. It says nothing about a larger network, a longer budget, a
different time control, or why depth-5 labels help where depth-13 labels hurt.
