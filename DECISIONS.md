# Decisions, and what each one was decided on

Every decision record names three things: the question that was asked (in the
match manifest), the metric the decision was taken on, and the obligation that
follows. Without the third, a change that is neither proven nor refuted stays
switched on forever because nothing reminds anyone to revisit it.

## The indicator rule

Before relying on an indicator, ask whether it measures the thing you want or
something close to it. Depth measures search speed, not search soundness. An
interval measures uncertainty, not effect size. A node count measures work, not
quality. This shape has bitten us three times in one day in three guises: the
SPRT test-side bug, where the code was right and the question was wrong; the
match runner that printed a refusal and exited zero, where the result was right
and the reader was wrong; and the futility and LMR depth gains that came with
Elo losses, where the indicator was right and the inference was wrong. Each is
a measurement computed correctly and then used to stand for something it does
not measure.

## Choosing H1: the SPRT is a stopping rule, not the measurement

The interval is the measurement. The SPRT only decides when to stop playing.

A match whose alternatives sit far from the truth grows its likelihood ratio
slowly, because both hypotheses are wrong models of the data. On 23 December the
data-isolation match ran H0 at 0 and H1 at +5 Elo against a real effect near
+37, reached an LLR of only +1.17 over 800 games, and hit the cap undecided. The
statistic was computed correctly; it was asked a narrow question about a large
effect, and the narrow question cost 461 games after the interval had already
settled.

So: set H1 near the effect you expect, not at a convenient round number. When
the effect is unknown, or the alternative cannot be defended before the data
exists, run without SPRT to a fixed cap and report the interval. Never read a
capped, undecided SPRT as evidence of no effect: the futility match and this one
both ended that way with intervals clear of zero.

## The signature rule: speed or quality

Speed changes and quality changes leave different fingerprints in our own
results. The 20 December futility margin (plus 0.49 ply, minus 1.7 Elo) and the
LMR table (minus 1.94 percent nodes, plus 0.050 ply, minus 0.9 Elo) both bought
speed and lost Elo. The data doubling left nodes at 0.9944 and depth at 9.175
against 9.174, unchanged, and gained plus 37.5. So a change that moves depth is
a speed change and needs Elo evidence before it is believed; a change that
leaves depth alone is a quality change. The fingerprint does not replace a
match. It tells you in advance which claim you will have to defend.

## The futility retest at the new eval (23 December)

Pre-registered at elo0 0, elo1 +5 on the strength of the earlier match, which
measured +33.1 with a 95 percent interval of -1.1 to +67.3. After 87 games the
alternative was recognised as mis-specified: the prior from that same match put
the expected effect near +33, so an H1 of +5 asks a narrow question about a
large effect and cannot decide at any reachable game count. The run was
abandoned at 87 games, kept in tools/results as an abandoned pre-registration
and not re-read under a new hypothesis. The retest was restarted from zero with
elo1 +25, which is where the prior already stood before this match was played.
Restarting rather than relabelling the observed games is deliberate: re-reading
rows already seen under a hypothesis chosen after seeing them is how a stopping
rule turns into a result.

## futility = SHIPPED_POSITIVE_EV (base 100, slope 120)

decision=futility ON, decided_on=Elo, not=depth, not=nodes

**What was measured.** 400 clock games at 0.1 s/move, futility at base 100
against the same net with futility off, book 2moves_v1 first 4000 openings,
both colours, SPRT H1 defined on the futility side. Futility scored 112 wins,
214 draws, 74 losses, 54.75 percent, modeled +33.1 Elo at 1 sigma 17.5, 95
percent interval -1.1 to +67.3. Nodes per move 0.901 of the baseline and depth
per move 1.050. Rows in tools/results/futility100_clock_400.jsonl, manifest
beside it.

**What it is not.** It is not an SPRT result: the LLR reached +0.50 against a
bound of +2.944, so the test never decided. The interval still admits a loss of
about one Elo and a gain of about sixty-seven, so the downside is not bounded at
a small number; it is bounded only in the sense that the flag reverts in one
line. It is not in the bank, and nothing is added to the headline result, which
stays +138.7 Elo for the net over the classical at 95 percent +104.8 to +172.6.

**Why on, given that.** Only because the point estimate was positive at three
sample sizes, 79, 265 and 400 games, and not because of the node and depth
gains. Those gains are explicitly not sufficient evidence: on 20 December a
more aggressive margin without razoring produced +0.49 ply of depth and scored
-1.7 Elo over 604 clock games, and the LMR table saved 1.94 percent of nodes,
gained +0.050 ply and scored -0.9. Both had measured speed and depth gains and
both lost Elo. The justification here is positive expected value with an easy
rollback, and that is all.

**The obligation.** Re-test on Elo, never on nodes or depth, at the first
evaluation change. The trigger is the data doubling (2.5M to about 4.2M unique
positions and a retrained net). The outcome is one of two: promoted to accepted
if it clears a full SPRT at that eval, or reverted to off if it does not. There
is no permanent shipped-probable. If the retest does not happen at the first
eval change, the change is reverted rather than carried.

## Bias, axes, and when a deferral is available

A known bias direction makes a decision rule asymmetric: a result the bias
reinforces is more trustworthy, and a result the bias weakens needs confirming.
The missing condition is that the bias's axis must still be able to move. If the
axis has reached its endpoint, the bias is already spent and the rule returns to
symmetric.

The operational form, which is the version to check a proposed deferral
against: each axis can be consumed once, either to position the test fairly or
to defer its result, but not both.

H2 downward: the axis is bucketing, a planned future change, so it is still
movable and the zero-to-ten deferral is available.

King bucketing: the axis is data, and 8.4 million is its endpoint with nothing
planned beyond it. Choosing 8.4 million as the test point is itself spending the
more-data deferral in advance, because that point was chosen to give bucketing
its best chance. So a negative bucketing result at 8.4 million means the
data-starvation explanation was tested and failed at the highest level we can
reach. Bucketing has no middle branch: below zero rejects, and a narrow positive
ships or rejects.

Every branch of the roadmap therefore terminates. No decision waits on something
that is not in the plan.

## SPRT decides, a fixed sample measures

SPRT answers one question: is A better than B, in as few games as possible. It
is built to stop early, and its stopping point carries no usable interval. It
does not answer by how much.

So the two tools are not interchangeable, and using one for the other's job is
the same fault family as the rest of this list:

- SPRT is for the ship-or-not decision on an individual change.
- The bank figure comes from a fixed pre-registered sample read as an interval.
  It is never an SPRT bound.

Instance: on 23 December the clean total match was run with H1 at +150 against
an effect near +160 and accepted H1 at ten games, 7 W / 3 D / 0 L, +301 modeled
with an interval of plus or minus 154. The procedure worked exactly as designed;
it was simply the wrong procedure for producing a number. The bank match was
re-run as a fixed 400-game sample with no SPRT and read as an interval.

The harness has a --min-games floor, and its job is narrow: it stops a stopping
point being quoted as a strength figure. It does not make an early decision
valid or invalid; the decision was valid and irrelevant to the bank.

## An undecided SPRT at the cap is a non-verdict

The two-state rule below (promoted if it clears a full SPRT, reverted if not)
silently assumed the SPRT would decide. It does not always decide, and an
undecided test at the cap is the absence of a verdict rather than a negative
result.

So before acting on one, check where H1 sat relative to the observed effect. If
H1 was set far from the effect, the test was mis-designed and its undecided
result carries no information about the change, so it is not grounds for a
revert. In that case decide from the fixed-sample evidence: if the 95 percent
interval over the full pre-registered sample is clear of zero, accept the change
on that basis and record explicitly that the acceptance rests on the fixed
sample and not on an SPRT bound. If the interval still straddles zero, revert.

## H1 is the minimum effect worth shipping, not the expected effect

The test should answer the question we actually have: is this change worth
taking. With H1 at the minimum worth shipping, accepting H1 answers that
question. With H1 at the expected effect, failing to accept it does not mean the
change is not worth shipping, which is the trap we fell into twice in one
evening: H1 of +5 against an effect of +37.5 (undecided at 800 games), and H1 of
+25 against +17.8 (undecided at the cap).

And H1 far from the truth always misbehaves, in whichever direction. The
per-game LLR growth is (e1 - e0) times (p - (e0 + e1)/2) over the variance,
whose maximum over e1 is at e1 = p, so the ratio grows fastest when H1 sits on
the true effect and slower as H1 moves away either way. An H1 below the effect
crawls; an H1 above it crosses early and can cross the wrong way. Both were
observed here, and the simulation below is the check that this is theory and not
an artefact.

## The LLR instrument is validated against theory

Synthetic games at a known true score through the harness's own SPRT class
(tools/sim_sprt_llr.py), 1000 trials per cell, upper bound +2.944, H0 at 0:

    true   H1     P(acc H1)  P(acc H0)  median games  LLR/game  closed form
    +37.5    +5      1.000      0.000          1969   +0.00157   +0.00146
    +37.5   +37.5    0.954      0.046           350   +0.00611   +0.00585
    +37.5  +150      0.295      0.705            26   -0.03684   -0.03945
      0     +25      0.050      0.950           856   -0.00312   -0.00258
   +182.8  +150      0.970      0.030            12   +0.15430   +0.14793

Measured over closed form is 1.045 to 1.074 where the comparison is well
conditioned, so the likelihood ratio is not mis-scaled: not the variance floor,
not the Elo-to-score conversion, not the per-game scaling. The cells whose ratio
looks off are the ones where the compared quantity is a near-cancelling
difference and the empirical mean dominates, which is a property of the check.

The instrument is sound. A crawl is a placement, not a fault.

The consequence, which the H1 rule does not cover and which has to be recorded
with it: H1 at the minimum worth shipping answers the right question and is slow
whenever the true effect is much larger than that minimum. At H1 of +5 against a
+37.5 effect the test needs about 1969 games, which is worse than a fixed
400-game sample. So the rule is justified by meaning, never by speed.

The practical split: the fixed pre-registered sample read as an interval is the
workhorse for anything we intend to bank or decide on a number, and SPRT is
reserved for a fast yes-or-no where no estimate is needed. Do not set H1 low and
expect the SPRT to save games when the effect turns out to be large, because it
will not.

## futility at the new eval: accepted on the fixed sample

Retest on the 4.2 million net, futility on against futility off, standard
protocol at 0.1 s/move, 4000 book openings, 800 games. Futility on scored 52.56
percent, 210 W / 421 D / 169 L, modeled +17.8 Elo with 1 sigma 6.2 and a 95
percent interval of +5.6 to +40.0. LLR +0.88 against the 2.944 bound, undecided
because H1 of +25 sat above the observed effect, which is why the undecided
result carries no information here.

Accepted on the fixed sample: the interval is clear of zero at the full
pre-registered 800 games. This is explicitly not an SPRT acceptance, and it
should never be read as one. Signature: nodes per move 80,922 off against 70,852
on, 12.4 percent fewer, depth per move 8.633 off against 8.996 on, plus 0.363
ply. A speed change carrying positive Elo, which is the one case we have in that
quadrant.

Futility stays on. It is no longer shipped-probable.

What that acceptance covers, stated narrowly because it is easy to overstate:
the Elo question, on a fixed sample, at this evaluation. The signature
confirms it is a speed change carrying positive Elo, which is evidence on the
speed axis and on the Elo axis and nothing else. It is not a claim that futility
is unconditionally safe to ship.

## The bank, 24 December: +182.8

The whole current configuration measured against the classical v4 reference in
one match, which replaces summing the component steps.

A classical v4 (md5 `367fc57a236bf3878c3a39f23e9a296e`), B the 4.2M net with
futility on. Fixed pre-registered sample, 400 games, no SPRT, 0.1 s/move, 4000
book openings, KAT gate enforced, B's flags verified NNUE_V2=1 FUTILITY=1.

    B 217 W / 159 D / 24 L, score 74.1 percent
    modeled +182.8 Elo, 1 sigma 9.9, 95 percent interval +163.0 to +202.6

This is the bank figure and it is read as an interval, never as an SPRT bound.

Composition check, which only this match can make: the steps sum to
+138.7 + 17.8 + 37.5 = +194.0. Measured is 11.2 below the sum, and the sum sits
inside the interval (+202.6 upper). The shortfall is 11.2 with about 13.2 of
combined uncertainty, so it is not resolvable at this sample: the data are
consistent both with the steps composing independently and with a small overlap
between data and futility, both of which reduce pruning error. The sign is what
the overlap story predicts and the size is not evidence either way. No claim of
additivity, no claim of overlap.

## Throughput, measured, and what it costs

Training runs at 200 to 2,500 updates per second on this host depending on
load, not the 17,800 we had been estimating from. One reported core, load
average around 2 from outside the sandbox, and the rate swings by a factor of
ten between chunks. A 5-epoch pass over 3.8 million positions is therefore 1 to
4 hours of wall clock, and at the observed average tonight, nearer 5 to 10.

This is a measured range, not an estimate, and every remaining stage is priced
against it: generation to 8.4M unique about 4 hours, a 5-epoch retrain over 8.4M
about 5 to 25 hours, and each standard match about 1 to 1.5 hours at 400 games.
The whole remaining queue is tens of hours of compute, not one night.

Corollary for the harness: a host that kills chunks means the trainer must
checkpoint often. It now saves at every shard boundary rather than only when its
time budget trips, because 20,000 positions were lost twice to a kill between
budget stops.

## The H2 screen threshold is a screen, not an affordability budget

The H2-downward screen reads a fixed 400-game interval at 4.2M and calls the
screen passed if the lower bound is above -10 Elo. That threshold means one
thing only: catching a large loss cheaply so a second training run and match at
8.4M is not spent on a clear loser. The real decision is at 8.4M under the three
branches already recorded.

It is not a budget for lost capacity. The match runs at fixed time, so the speed
gain is already inside the score: a faster evaluation buys deeper search within
the same clock, and the result already reflects it. A negative interval at fixed
time means the configuration is worse in play after the speed benefit has been
credited. There is no separate speed benefit sitting outside the measurement to
trade against Elo.

If this were a fixed-node match the threshold would have to be different and the
speed conversion would have to be done separately. Do not apply -10 to a
node-limited result.

## The 24 December cut: data to 8.4M and bucketing, H2 deferred

Decided at 4:31 AM on the user's approval, and recorded with its reasoning so
the cut is defensible later rather than a preference.

H2 of 8 costs 26.4 hours across a 4.2M screen and an 8.4M confirmation, for an
expected zero Elo. Data to 8.4M and king bucketing at 8.4M cost about 40 hours
between them for an expected plus 20 to plus 40 each. Capacity is also the one
category in our base rates with no evidence either way: tuning is zero for five,
architectural is one for one, data is two for two, so the conservative
assumption for a capacity reduction is zero until something shows otherwise.

The deferral is scoped: H2 of 8 deferred here is a 768-feature question at 18.5
positions per parameter. On a bucketed net the parameter count is four times
larger at 10.6 positions per parameter, so H2 of 8 there is a different question
in a different context and gets its own test if it is ever run. It is not a
standing obligation that follows the project into a bucketed net.

One correction to the reasoning, for the record: the argument that H2 of 8's
speed headroom would not convert because training rather than eval time is the
bottleneck is true of the roadmap's wall clock but is not why H2 of 8 is
expected near zero. At fixed time the speed is already spent against the lost
capacity inside the match itself. Same conclusion, sounder reason, and it stops
anyone later concluding that engine speed does not matter.

## King bucketing at 8.4M: a null on Elo at this cost structure

Four buckets, 794,913 parameters, 10.06 positions per parameter, 5 epochs on the
8.0M training split. Epoch 5 train 0.10199, validation 0.11327, heldout on
200,038 rows r 0.967 and MAE 99.8 cp, against the plain 4.2M net's 0.10368 /
0.11539 and r 0.966 / 101.9. Through the engine, r 0.9702 and MAE 98.5 cp on
2000 fresh positions against 0.9660 and 101.9 for the plain net. The fit gain is
real and it is small.

Match, standard protocol at 0.1 s/move, 4000 book openings, fixed 400-game
sample, no SPRT, both sides with futility on:

    bucketed 88 W / 220 D / 92 L, 49.50 percent
    modeled -3.5 Elo, 1 sigma 8.7, 95 percent interval -20.9 to +13.9
    nodes/move 98,642 against 104,015, so 5.2 percent fewer
    depth/move 9.420 against 9.503, so 0.083 ply less

So the evaluation cost is real and roughly cancels the fit gain. This is a null
on Elo at this cost structure, which is narrower than a verdict on the idea: the
net fits better and plays no better because at fixed time the four-times-larger
first-layer table costs nodes and depth. The data axis is spent and there is no
deferral on it: the data-starvation explanation was tested at the highest volume
in the plan and failed.

**A new axis, not a continuation.** Evaluation cost is now the thing standing
between the fit and the score, and a test of bucketing with a cheaper evaluation
is a new hypothesis with its own pre-registration, the same way H2 of 8 on a
bucketed net would have been a new question rather than the old deferral. Nobody
should read this null as closed forever, and nobody should re-run the same test
and call it a deferral.

**Quantisation is a known defect, not a rescue.** Four buckets means four times
the dynamic range in W1 against the same int8 budget, so float-to-integer
r 0.999034 and MAE 14.32 cp against the plain net's 0.999660 and 8.13 is
arithmetic rather than bad luck. It is recorded as a defect and not as a
promising follow-on: the fit advantage being defended is two centipawns of MAE
and the cost to overcome is a 5 percent node deficit plus the depth it costs, so
even perfect quantisation is unlikely to close that.

## The base rate, so a zero is read correctly

Across this project the incremental evaluation tweaks are zero for five: the
development term and the first king-safety term failed Gate 0, the light
king-safety term gained nothing over 3779 games, the king-safety attack maps
lost 18 Elo, and Texel tuning of the hand evaluation gained nothing in games.
The architectural replacement is one for one, the NNUE. The data step inside it
is one for one. So the honest expectation for the next incremental evaluation
tweak is failure, and a zero is the likeliest outcome rather than evidence that
the method is wrong. King bucketing is neither tuning nor replacement but a
representation change, a third category with an unknown base rate, whose one
prior was negative for a data reason rather than an idea reason.

## Where capacity goes: widen the features, never the hidden layer

The first layer is sparse. A position touches at most sixteen rows per
perspective, so a feature table four times wider costs essentially nothing per
evaluation beyond cache pressure. The second layer is dense: all 512 inputs
multiply every output, so its cost is linear in its width, and it already
dominates the eval cost.

The arithmetic that settles it: H2 of 32 against H2 of 16 adds 8192 weights
while the first layer stays 196608, so the net goes from 205,089 to 213,281
parameters, four percent more capacity, while the measured evaluation cost goes
from 372 to 703 nanoseconds per node, 89 percent more. H2 of 32 is off the
roadmap for that reason, not because it is wrong.

So capacity belongs in layer one. King bucketing multiplies the feature table by
four for no meaningful eval cost, which is the opposite trade, and it is the
only capacity lever in the plan worth having. Widen the features before the
hidden layer, and do not spend eval time on H2.

## Queued cheap experiment: H2 downward (hypothesis, not a plan)

The same layer arithmetic that removed H2 of 32 points the other way. First
layer is about 4096 operations, sixteen active features times 256. Second layer
at H2 of 16 is 512 times 16, which is 8192, so the dense layer is roughly two
thirds of the eval. H2 of 8 halves it to 4096 and takes the total to about 8192,
a third less work, perhaps 25 percent faster evaluation, for 205,089 down to
201,153 parameters, about 1.9 percent less capacity.

The objection is that parameters understate it: the second layer is where the
features are combined into a decision, so halving it removes expressiveness
exactly where the combination happens, which could cost far more than 1.9
percent of the numbers suggests. So this is a hypothesis. It needs a match, H2
of 8 against H2 of 16 on the same data with everything else identical, depth and
nodes reported as the signature and Elo as the decision.

A capacity reduction tested at the current data volume is biased in favour of
the reduction: at 4.2 million positions the net can use less capacity, so
removing capacity costs it less than it would at 8.4 million. So a pass at 4.2
million does not license shipping H2 of 8, while a fail at 4.2 million settles
it, because it would certainly fail at more data. Recorded as: screen at 4.2
million, ship only after confirmation at 8.4 million. The screen still answers
the real question, whether H2 of 16 sits at the capacity floor or the ceiling.

The confirmation at 8.4 million, H2 of 8 against H2 of 16 on 768 features, has
three branches and no others: ten Elo or more ships it and closes the question;
from zero up to ten defers it to the post-bucketing comparison; below zero
rejects it outright, with no deferral. The negative branch is closed because the
direction of the caveat pushes only one way. If more first-layer features raise
the marginal value of second-layer capacity, then capacity has become more
valuable, so the lower-capacity option gets worse under bucketing rather than
better, and a negative result at 8.4 million cannot be rescued by it.

The deferral obligation: trigger is bucketing confirmed at 8.4 million, test is
H2 of 8 with bucketing against H2 of 16 with bucketing, primary metric Elo, cost
about forty minutes of extra training plus one match. A narrow capacity result
is neither shipped nor rejected; it is deferred to an experiment already
scheduled. That is the capacity-side counterpart of the shipped-probable label.

The screen has to be a retrain at H2 of 8 on the same data, not a truncation of
the existing weights, because the layer shapes differ and truncation is not a
meaningful reduction. Same data, same epochs, same schedule, same seeds. Match
at the standard protocol behind the KAT gate, Elo as the decision with H1 near
the expected effect, nodes and depth as the signature. The timing model predicts
about 200 nanoseconds per eval at H2 of 8 against 372 at 16 and 703 at 32; if
the measurement misses that, the model is wrong and that matters before anything
is built on it.

Queued behind the futility retest, the clean total match and the data to 8.4
million, ahead of bucketing. Not started, not rejected.

## Precondition for king bucketing

Four king buckets over the real 768-feature set (twelve piece-colour by 64
squares) is 3072 features, and 3072 times 256 is 786,432 weights in the first
layer, about 795 thousand parameters in total. At 3.8 million training
positions that is 4.8 positions per parameter, below the band, which is the
same data starvation that produced the earlier negative result. Bucketing gets
a fair test at 10 positions per parameter only with about 8 million training
positions, so about 8.4 million unique. Generate to that first. This is a
precondition, not a preference: run bucketing before it and the old negative
result is reproduced by construction.

## Deferred, with the reason each is deferred

These were rejected against the classical evaluation, which had r 0.8830 and a
430 ns evaluation cost. The net has r 0.964 and costs 369 ns, so pruning errors
are cheaper and there is more time to spend on depth. They are conditional
results, not final ones, and they wait on a better eval and more data rather
than on compute right now.

- Pruning changes, retested on Elo after the data doubling: futility margin 100
  against 200 against 300, SEE, razoring.
- Search efficiency changes, scored on Elo and not on nodes: the LMR table,
  which is itself an instance of fewer nodes and more depth with lower Elo.
- Search structure changes, not eval-dependent and not expected to move:
  aspiration windows, countermove.
