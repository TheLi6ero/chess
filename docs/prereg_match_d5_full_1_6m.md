# Pre-registration: depth-5 teacher against the static control, full 1,599,986 positions

Written before the run starts, on 25 December 2026, after the training kernel
finished and before the match kernel is pushed. Nothing below may change after
the first game is played.

## Question

Does a network trained on depth-5 search labels play better than a network
trained on the Stockfish static evaluation, when both are trained on the same
positions and played against each other?

The depth-13 candidate lost the same match at 252 games: control 63.89 percent,
modeled -99 Elo for the candidate, LLR +3.02, H1 accepted. This run changes one
thing: the teacher's depth. Positions, architecture, budget and match protocol
are held fixed.

## Data

Both networks are trained on the same 1,599,986 positions.

- candidate labels: depth-5 search, mate-aware labeller, same assembly and
  verification path as the depth-13 labels: 1,599,986 rows, mate rate 1.945
  percent, sha256 3b38bbc2fce45c203dfdaeced1d399de9cf74097c8e3243750b1a5723cc740a2
- control labels: the Stockfish static evaluation on the same rows, sha256
  ee5c7d7a5396c0543339339be9145a4d64fd1c261e7f5a329103d207145efb3c
- the control net is byte-identical to the one that played the depth-13 match:
  md5 28ed0bf19e3237d6cfa633b043d749a4

## Training

Same architecture and budget for both, as in the depth-13 run: 768-256-16-1,
one bucket, 5 epochs, learning rate 0.003 with warmup, the same seed, the same
7,899,930 total optimisation steps. 20,000 rows held out, never trained on.
Recorded in `docs/train_full_d5_1_6m.md`: depth-5 HELDOUT corr 0.891 MAE 190.0
cp; control corr 0.961 MAE 105.5 cp; depth-13 for comparison MAE 226.6 cp.

## Match

Unchanged from `docs/prereg_match_full_1_6m.md`:

- 0.1 s per move, hash 128 MB, one thread per engine
- opening book 2moves_v1, first 4,000 openings, every opening played from both
  colours; the book supplies starting positions only and is not a playing aid
- KAT gate at 5,000 nodes before the match
- four games at a time, each on its own pair of processes

## Decision rule

SPRT with H0 at 0 Elo and H1 at plus 15 Elo, alpha = beta = 0.05, bounds -2.944
and +2.944. LLR at or above +2.944 accepts H1 (report at least plus 15 modeled
Elo, never the true value); at or below -2.944 accepts H0 (no gain of plus 15
demonstrated); 1,200 games with the LLR inside the bounds is undecided.

Every Elo quoted from this run is modeled, carries its 1 sigma and 95 percent
interval, and is stated with the time control. A stopping point is a decision,
not a strength figure.

## What this run can and cannot establish

It compares one teacher's depth against the static evaluation at one time
control, one architecture and one budget. Read with the depth-13 result it
narrows the explanations but does not settle them: if depth 5 also loses, then
search labels at either depth do worse than the static evaluation in this
network, and "the deeper labels are a harder target" loses force as the whole
story. If depth 5 wins or draws, the depth-13 loss points at something about
deep labels rather than at search labels as such. Neither outcome on its own
identifies a mechanism, and none of it is evidence about what would happen with
a bigger network or a longer budget.

## Prediction, recorded before the run

The depth-5 labels fit better than the depth-13 labels on the same budget (MAE
190 against 227 cp) and a shallow search double-counts less of its own search,
so the expectation is that the depth-5 candidate also loses to the control but
by less than 99 modeled Elo. If it instead wins clearly, that is the more
important finding: shallow search labels beat the static evaluation where deep
ones could not.
