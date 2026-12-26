# Pre-registration: one net on the catalogue corpus

Written before any training starts. Everything below is fixed; if the run
departs from it, the departure is reported with the result.

## The question

Is the *corpus* the constraint? The current net was trained on generic positions.
This trains one net, everything else held equal, on positions from games this
engine actually played and Stockfish judged.

## What is held fixed

Architecture: 768 inputs by 256, then 16, then 16, then one output - the same
205,089 parameters as `net_d5`. Same C trainer, `tools/train_nnue.c`, same seed,
same learning rate schedule (peak 0.0030, warmup 157,998 steps), same Adam.

Teacher: Stockfish search at depth 5, the same build and the same depth the
current net was trained on. The corpus carries Stockfish labels at the judge
depths of its rounds - 12 for rounds 3 and 4, 13 for rounds 5 and 6 - so every
position is relabelled at depth 5 before training. Without that, the teacher
would change along with the corpus and the experiment would answer nothing.

Optimisation steps: 7,899,930, the same as the current net, so neither net gets
more gradient steps than the other. With 860,000 positions that is 9 epochs.

## What changes

The positions. 860,000 of them, every position our engine moved in during rounds
3 to 6 of the catalogue run, from 20,000 games at 0.1 s a move against
full-strength Stockfish. Rounds 1 and 2 are excluded because the harness did not
write positions out until round 3.

## The gate

A match, not a held-out number. Held-out error blessed the net that lost 99 Elo.

- Opponent: the current net, `net_d5`, in the same engine build.
- 2,000 games at 0.1 s a move, one thread each, openings from slice 2 of the
  catalogue book - the same 1,000 openings as round 2 - each played twice with
  colours swapped.
- Primary endpoint: match score, reported as modeled Elo with 1 sigma and the
  95 percent interval.
- SPRT, H0 zero Elo against H1 fifteen Elo, alpha and beta 0.05, bounds at
  plus or minus 2.944, checked every 200 games, with a hard cap of 2,000.
- Secondary endpoint: catalogue recovery. On 400 error positions from round 1,
  searched at depth 10, how often the net plays Stockfish's preferred move. The
  current net is at 32.5 percent, measured, same sample, same depth.

## What each outcome means, decided in advance

- New net wins the match and improves recovery: the corpus was a constraint and
  the catalogue is worth extending.
- New net loses or draws and recovery does not move: the corpus is not the
  constraint at this teacher and architecture. That is a real finding, and it
  says the next lever is the teacher or the architecture, not more positions.
- New net wins the match but recovery does not move: the two endpoints disagree,
  and the honest report is that a match win of that size is not explained by the
  catalogue, so neither number can be presented as the mechanism.

## The prior, stated so it is on the record

Search teachers have lost twice in this project: depth 13 by 99 modeled Elo and
depth 5 by 80.6, both against the same static-evaluation control. So the prior is
that a depth-5 net does not beat a static-evaluation net, and this experiment
does not test that. It tests one net against another with the same teacher, and
the only variable is where the positions came from.
