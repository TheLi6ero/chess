# Next step: the horizon, and one change to test it

Written 25 December, before anything below is run. This is the first step of the
search-and-quiescence branch that the collapse analysis pointed at.

## What the collapse data says

481 collapses in 100 games against full-strength Stockfish, each one a drop of
more than 150 centipawns in one move, judged by Stockfish at depth 14:

- 113 collapses: the reply brings an attacker next to our king
- 57 collapses: the piece we just moved was captured
- 43 + 33 + 16 collapses: we lost 1, 3 or 5 points of material in the reply
- 68 collapses: a capture was available and not played
- king safety peaks at moves 31-60, material losses are spread over 11-40

The shape is one failure: our move does not answer what the opponent does next.
That is a horizon, not an evaluation term - an evaluation that values king safety
badly would misjudge positions, but it would not lose to the opponent's very next
reply over and over.

## Step 1, a measurement, no match, half an hour

Before changing the search, check that the horizon is really what this is. The
481 collapse positions are in `tools/results/sf_equal_d5_blunders_train.txt`
(fen, tab, the judged centipawn value).

For each position, run our engine twice: at the depth it actually searched in the
game, and four plies deeper. A position is "avoided" if the deeper search picks a
different move whose judged value is not a collapse.

- If at least 60 percent are avoided by four more plies, the failure is depth, and
  the change below is the right one.
- If fewer than 30 percent are avoided, depth is not the problem and the next
  work is in the evaluation, not the search. That outcome is worth knowing before
  anyone spends a day on quiescence.

This costs one kernel run and no games.

## Step 2, the one change

Give the quiescence search one extra ply of forcing moves: at the first two plies
of quiescence, search checks as well as captures and promotions. It is behind a
compile-time flag, `QSEARCH_CHECKS`, default off, so the reference build is
untouched and the change is one build flag rather than a rewrite.

Why this and not something larger: 113 of the 481 collapses are a reply that
attacks the king, and a capture-only quiescence never sees a quiet check. It is
the smallest change that addresses the largest single class.

## Step 3, the pre-registered match

Two builds of the same source, same net (depth-5, md5
874a713d95eceb3dacd93e69637635ca), same compiler, one with the flag on and one
with it off.

- 0.1 s a move, Hash 128 MB, one thread each, four games at a time
- 2moves_v1 openings, every opening from both colours
- KAT gate on both builds before the first game
- SPRT H0 at 0 Elo, H1 at plus 15 Elo, alpha = beta = 0.05, bounds -2.944 and
  +2.944, cap 400 games

Reading: LLR at or above +2.944 means checks in quiescence are worth at least 15
modeled Elo and stay switched on; at or below -2.944 means they are not and the
flag stays off; 400 games inside the bounds means undecided and the score is
reported with its 1 sigma and 95 percent interval.

## What this cannot establish

It tests one change at one time control. A gain would not show that the horizon
is the whole story, and a loss would not show that quiescence is the wrong place
to look - only that this version of it, at this time control, does not pay.
