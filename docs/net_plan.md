# What a better network would take, as a plan with numbers

Prepared, not started. Every number here is measured or counted, not estimated,
except where it says otherwise.

## Where the current net stands

`net_d5.txt`, the net every measurement tonight used. Held-out on 20,000
positions: mean absolute error 190.0 centipawns, correlation 0.891. Trained on
1,579,986 positions for 5 epochs, 7,899,930 steps, in 4,657.6 seconds on a
two-core Kaggle session - 78 minutes, about 1,700 steps a second.

## The training set the catalogue makes available

The screen already evaluates every one of our positions with Stockfish: round 1
alone produced 214,147 positions with a depth-10 judge, and each of rounds 2 to 6
about 215,000 at depth 12 and 13, so six rounds give roughly 1.3 million
positions. Those are positions from games this engine actually played, not
generic positions, which is exactly the population the catalogue says it errs
in.

From round 3 onward the harness writes them out as they are judged - position,
judge score, phase, move number - so the corpus costs nothing beyond the screen
that is already running. Round 3 wrote 215,345 of them, 8.4 megabytes a lane; the
25,000 or so confirmed errors across the rounds are the interesting tail and can
be weighted up.

For comparison, the corpus the current net was drawn from holds 8,934,982
positions. So the catalogue is not a bigger corpus; it is a better targeted one,
and the experiment that matters is whether targeting beats volume.

## The target, and the reason it is not obvious

The screen's own scores are Stockfish search evaluations at depth 12 and 13, so
the targets come free with the corpus. But deeper is not automatically better:
the one experiment we ran with deeper-search targets lost 99 Elo, which is more
than the whole net is worth. So the plan does not assume a target depth. It holds
the corpus, the architecture and the step count fixed and trains two nets that
differ only in target depth, 10 against 14, and measures both in a match against
the current net before either is used for anything.

## What "better" has to mean

Not mean absolute error on held out positions - the current net's 190 centipawns
is a proxy, and the 99 Elo loss above happened with a net that would have looked
fine on that number. The gate is a match: 2,000 games at 0.1 s a move against
the current net, same openings, colours swapped, and it has to win clearly. On
the measured throughput that is about 80 minutes a net.

A useful secondary gate, and cheaper: run the catalogue recovery test. Take the
two thirds of the catalogue that reproduces under a clean search and ask how
often each net plays Stockfish's preferred move. That number exists for the
current net - 32.5 percent at depth 10 - and a new net has to beat it before it
is worth a match.

## Time

At 1,700 steps a second on two cores: 1.3 million positions for 6 epochs is 7.8
million steps, about 76 minutes. The same on this machine's single core is about
2.5 hours. (An earlier draft of this note said 6.4 million positions and 4.2
hours; that was the per-round figure multiplied by six twice. Corrected here.) Training, relabelling and two matches is a night's work on Kaggle, not
a project measured in days - but it is a night that has to be chosen, not started
at four in the morning on the strength of one catalogue.

## What it would not fix

The catalogue's errors are refutations that become visible to Stockfish at depth
14 and to us not at all at the depth 0.1 s buys. A better evaluation reduces the
share of positions where we need that depth, because a net that ranks the moves
correctly does not have to see the refutation to avoid the mistake. It does not
make the search deeper, and it will not close a seven-ply gap. The honest
expectation is a few hundred centipawns of accuracy in the ranking and some
fraction of the catalogue recovered, measured, not promised.
