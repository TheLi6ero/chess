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

A fourth quadrant was added on 24 December: quality plus negative. King
bucketing at 8.4M is its first entry. The fit improves (engine r 0.9702 against
0.9660) while nodes and depth both fall (5.2 percent fewer nodes, 0.083 ply
less) and Elo falls (-3.5, 1 sigma 8.7, 95 percent -20.9 to +13.9). So a change
can improve the fit and still read as a speed change in the signature, and the
two do not add: the larger table pays its extra cost in depth, which is exactly
where the fit advantage would have shown up. Before this entry the table had
speed-plus-negative and quality-plus-positive, and the assumption behind it was
that a fit gain with unchanged depth would carry.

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

Framing superseded on 24 December, branches unchanged: see "H2 of 8 as an
enabler" below. The three branches still stand; what changed is why it is worth
running, and it now runs after the 8.4M data result rather than before
bucketing.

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

## H2 of 8 as an enabler: a pre-registered interaction hypothesis (24 December)

The deferral above treated H2 of 8 as a direct question with an expected effect
near zero. That was too narrow a reading, and the correction is recorded here
rather than edited into the older section.

The argument, made at 8:42: bucketing did not fail on the idea, it failed on
cost. The fit improved and the four-times-larger first-layer table cost 5.2
percent of nodes and 0.083 ply, which cancelled the gain. H2 of 8 halves the
dense second layer, which is where bucketing's evaluation cost lives: the first
layer is about 4096 operations (16 active features times 256) and the second
layer at H2 of 16 is 512 by 16, which is 8192, so the dense layer is roughly two
thirds of the eval; H2 of 8 cuts it to 4096. The pairing therefore targets the
exact cost that killed the idea, rather than being a nearby general speed tweak.

**Pre-registered hypothesis, with the mechanism stated so it can be falsified.**
If H2 of 8 costs no Elo at 8.4M on its own, and bucketing's loss was the depth
cost of its larger first layer, then H2 of 8 combined with bucketing recovers
the depth and the fit advantage shows in Elo. If the combination also nulls, the
cost explanation was wrong and something else is producing the null.

**Sequence, after the plain 8.4M data result lands** (and after distillation on
a sample, which moved ahead of it at 9:07; the branches and the mechanism below
are unchanged by that):

1. H2 of 8 at 8.4M on its own, fixed 400-game sample, the ordinary three
   branches recorded above. This answers whether reducing second-layer capacity
   costs Elo, which is the one thing never measured.
2. Only if that holds, H2 of 8 combined with bucketing against the plain 8.4M
   net, same protocol.

Because each is measured alone first, the difference in the combination is
attributable to the interaction rather than to noise. That is why the order is
part of the pre-registration and not just a scheduling preference.

Status: pre-registered, not started. Nothing in the bucketing null licenses
skipping step 1.

## Process fault: a cost premise wrong by thirty-five times

Recorded as a weakness in a decision, not as a footnote to it. The 24 December
cut (data to 8.4M plus bucketing, H2 deferred) was taken partly on a throughput
figure that was wrong by about 35 times: 25,000 training updates per second was
measured at load 0.61, and the queue was priced off a rate without checking the
load average at the time of use.

The conclusion survived, because the part of the reasoning that mattered does
not depend on the price: H2 of 8 is expected to be worth about zero Elo on its
own, and capacity has no base rate in our favour. A decision taken on a cost
basis that was wrong by 35 times is still a weak decision when the conclusion
survives.

The rule: a cost figure is verified against the conditions it was measured under
before it becomes a premise, never after the decision has already been made on
it. A throughput number without its load average is not a number.

## Distillation from Stockfish: queued, with the fork that decides the cost (24 December)

Proposed at 8:51 as the next major lever after the current steps. Queued, not
started, and it gets its own pre-registration before any labelling begins: what
the teacher is, what the sample size is, what the student architecture is, and
what Elo difference counts as a win.

**Two numbers that must not enter the record as measured.** The proposal had
NNUE worth plus 200 to 400 Elo; the measured figure is plus 138.7 against the
classical evaluation, and that is the only NNUE figure we have. It also had our
search at 1500 to 1700 Elo, which is an estimate with no measurement behind it,
not a result. Neither goes into the record as measured, and neither becomes a
premise for the distillation plan.

**The fork: who the teacher is.**

- Stockfish's static evaluation. Labelling is essentially free, and it is the
  same signal the correlation gate already measures against, so part of the work
  is done: the plain 8.4M net is at r 0.9701 against it. The open question then
  narrows to whether training directly on that signal, rather than on game
  results, improves play.
- Stockfish's search at depth 14 or deeper. A much richer signal, because it
  carries the search's judgement rather than a static snapshot, but labelling is
  the entire cost: 8.4 million positions at about 30 ms each is roughly 70 hours
  on one core.

**Plan.** Start with the cheap teacher on a one to two million position sample
and measure the gain before labelling everything. The sample decides whether the
expensive teacher is worth its cost, so the expensive teacher is not priced
until the cheap one has been read.

**The confound, stated in advance.** Training on a teacher's evaluations rather
than on game outcomes changes what the net is optimised for. The correlation
gate passing therefore does not predict Elo: a net can fit the teacher better
and play no better, exactly as bucketing fitted better and played the same. The
match decides, and the correlation gate is only a build check.

**Order.** The 8.4M data result, then distillation on a sample, then H2 of 8,
then the opening book, then the search re-tests. Revised at 9:07; see "The
opening book is opening preparation" below for why distillation moved ahead of
H2 of 8.

## The opening book is opening preparation, not strength (24 December)

A long analysis at 9:07 proposed caching Stockfish's moves. The caching part does
not work, for the reason given there: chess positions do not repeat beyond the
opening, so a cache of them buys almost nothing. The generalisation of the idea
is a policy network, which is not practical on one core. Both of those are
right and are recorded as settled.

The part that needs a measurement caveat is the proposal to expand the opening
book as the next step. Two reasons:

1. A book's gain is measured against an opponent that does not have the same
   book. In our matches against our own older engine, a bigger book shows up as
   Elo that belongs to the book and not to the engine, so the number would not
   mean what the bank figure means.
2. A book built from Stockfish's self-play means our engine plays Stockfish's
   moves in the opening. That is legitimate engine practice, but the resulting
   number is our engine being better at the start, not being stronger. Against
   the actual target, Stockfish, our book runs out while Stockfish is still in
   its own.

**The rule if it is built.** The expanded book is a product improvement, not a
strength measurement. It is never folded into the bank figure, and if it is
measured at all it is measured separately and labelled as opening preparation,
so no later reader can mistake it for engine strength.

**Revised order**, 9:07: the 8.4M data result, then distillation on a sample,
then H2 of 8, then the book, then the search re-tests. The reason is that
distillation changes the engine itself and its gain is measured cleanly, while
the book's gain is not measurable in the same sense.

**A note on the numbers in that analysis.** Every Elo figure in it is an
estimate, and none is measured. That is the opposite of how this project has
worked: the bank, the futility result, the data doubling and the bucketing null
are all measured on fixed pre-registered samples at a stated time control, and
an estimate in a planning table is not interchangeable with them.

## Correction history: the bias argument, not the compression argument (24 December)

The proposal was that our evaluation is compressed, standard deviation 28.8 cp
against Stockfish's 108.6, and that correction history is the technique that
fixes a compressed evaluation. The compression claim was tested before anything
was built on it.

**Measured, on 600 fresh positions from the v3 test split, engine static eval
against Stockfish static eval, side-to-move aligned: our net's standard
deviation is 496.5 cp, Stockfish's is 512.4, ratio 0.969. Means 31.9 and 52.1.**
The spread is matched. There is no compression to fix, and the 28.8 figure comes
from the hand-eval era and should never have been carried forward. The
compression justification is rejected, and it stays rejected: nobody resurrects
it later without a new measurement that contradicts this one.

**What correction history stands on instead.** The residual, not the spread. Our
net is at r 0.9701 and MAE 99.2 cp against Stockfish's static evaluation, which
is a large systematic error even with the spread matched, and absorbing a
systematic bias between the search score and the static eval is what the
technique is for. That is a weaker but honest case, and it is the case the
pre-registration will be written on.

**What it takes, from the code.** Search already computes staticEval at the node,
so the stored value exists. The engine has a single Zobrist key, the position
key, so it needs a pawn-structure key and a material key added incrementally,
plus a piece-placement key derived from the existing one. Then three arrays
indexed by those keys, holding search score minus static eval with aging,
applied where staticEval is already read (razoring and futility, lines 429 to
471 of search.c), and kept out of any pruning that assumes a true eval.

**The risk to pre-register.** Correction history feeds exactly the value futility
reads, and futility is our one shipped search change. The interaction with
futility is the risk, not the code volume. H1 on Elo, nodes and depth as the
signature, standard protocol.

## Tablebases and the book: what is actually involved

**Six pieces are out, on measured evidence.** Stockfish 17.1 with six-man Syzygy
on a fast SSD scores minus 1.26 plus or minus 1.46 over 50,000 games, so probing
six-man from disk is a loss, not a gain: it pays only when the tables are
resident in RAM and six-man WDL wants tens of gigabytes. We have 1.9 GB. Five
pieces and below is 939 MiB and costs effectively nothing at runtime.

**The engine has no tablebase code at all.** No Syzygy prober in src/, no root
filtering, no option. So this is an integration, not a configuration: Fathom
(MIT) for WDL probing in search and DTZ at the root, plus a UCI option, plus a
measurement of probe cost under 1.9 GB of RAM. Deferred behind the 8.4M result,
distillation and correction history, and it gets its own pre-registration because
root tablebase filtering is a strength change. The pre-registration states
Fathom's licence, WDL in search plus DTZ at the root, and that the risk is the
root filtering rather than the probing.

**The book needs a converter before it is a book.** The engine reads its own
plain-text weighted format, "fen | move:weight", loaded only when a BookFile is
given, so it is off in every match. It does not read Polyglot .bin. A Polyglot
book needs a converter that walks the .bin from the start position using
Polyglot's Zobrist keys to recover the FENs, then emits our format with the
stored weights. Deferred behind correction history, and treated as a correctness
problem rather than a feature: the test that matters is not that it produces
output but that the positions it emits are the positions Polyglot means. So a
sample of lines is verified by hand against a known book, and the count of
distinct positions is checked against what a Polyglot reader reports. The book
remains opening preparation and its gain never enters the bank figure.

**Checksums.** The lichess mirror publishes no MD5SUMS file, so a file count and
per-file sizes from an index are not verification. The same set is fetched from
sesse.net and the two copies compared by hash, because 939 MiB of binary the
engine will trust is worth the hour.

## Three carried-forward numbers, all wrong, all caught by measuring (24 December)

Worth naming as the project's actual method. In one day, three figures inherited
from earlier work turned out to be wrong, and not one was caught by reasoning:

- The training throughput, wrong by about 35 times, because it was measured at
  load 0.61 and then used without its load average.
- The evaluation compression figure, 28.8 against 108.6, carried from the
  hand-eval era into an argument about an NNUE net whose measured spread is
  496.5 against 512.4.
- The six-piece tablebase gain, which is a loss on disk and only pays when the
  tables are resident in RAM we do not have.

The pattern: a number becomes a premise by being quoted, and quoting is not
verification. Every one of the three was caught by measuring the thing itself,
and the rule that follows is already recorded above in "Process fault" - a cost
or capability figure is verified against the conditions it was measured under
before it becomes a premise, never after.

## The 8.4M data doubling: no measurable gain at 400 games (24 December)

Plain net, 768 features to 256 to 16 to 1, 205,089 parameters, 5 epochs on the
8.0M training split. Epoch 5 train 0.10373, validation 0.10913. Heldout on
200,038 rows r 0.969, MAE 98.1 cp, against the 4.2M net's 0.10368 / 0.11539,
r 0.966, MAE 101.9. Through the engine on 2000 fresh test positions r 0.9701,
MAE 99.2 cp, against 0.9660 / 101.9. Quantised float against integer r 0.999439,
MAE 10.32 cp.

Match, standard protocol at 0.1 s/move, 4000 book openings, fixed 400-game
sample, no SPRT, futility on both sides, KAT gate at 5000 nodes:

    8.4M plain net 94 W / 223 D / 83 L, 51.38 percent
    modeled +9.6 Elo, 1 sigma 17.4, 95 percent interval -24.5 to +43.7
    nodes/move 96,749 against 98,865, so 2.1 percent fewer
    depth/move 9.448 against 9.504, so 0.056 ply less

Read against the pre-match expectation of plus 20 to plus 40 for a data
doubling: the point estimate is +9.6, under a quarter of the +37.5 the first
doubling produced (2.5M to 4.2M, 800 games), and the 95 percent interval still
contains the whole expectation band, so this does not refute the expectation.
What it does say is that at this sample size the second doubling is not
distinguishable from zero, and the plain reading is strong diminishing returns
on the data axis.

The sample is the limit here, not the effect: an effect of +9.6 needs about
5,000 games to separate from zero at 95 percent with this variance, so 400 games
cannot settle it either way. That is worth stating before anyone reads this as a
verdict on data volume.

Signature: nodes and depth both fell slightly, which under the signature rule
reads as a speed change rather than a quality change, and the Elo is not
separable from zero. So the extra data bought a better fit (MAE 101.9 to 98.1)
and no measurable score, which is the same shape as the bucketing result and for
a different reason.

**A sigma-method discrepancy that must not be carried forward.** The bucketing
entry above records 1 sigma 8.7 for its 400-game sample. That figure does not
reproduce from its own rows: the binomial standard error gives 17.4, and
clustering by opening gives 11.6. This entry therefore states its own method
(binomial standard error on the game score, delta method to Elo, 1.96 sigma for
the interval) and records the bucketing sigma as unreproduced and unverified
until someone finds the method that produced it. The bucketing point estimate
and its sign do reproduce from the rows.

## Distillation from Stockfish static evaluation: pre-registered (24 December)

The full pre-registration is `docs/prereg_distill_sf_static_v1.md`. Its shape, so
the record carries it without opening the file:

- Teacher: Stockfish 19 (md5 bf0d994cd40282eb56308d334cbfcdd9), static evaluation
  only, side-to-move relative, clipped to +-3000 cp, which is the range of the
  labels the current net was trained on.
- Student: unchanged, 205,089 parameters, one bucket, same trainer, same epochs,
  same learning rate, same seeds.
- Positions: every fifth row of the v3 training split, 1,599,986 positions,
  disjoint by game from validation and test; validation relabelled by the same
  teacher; the test split untouched.
- Control arm: the same positions, the same schedule, the existing labels. Without
  it the comparison is confounded with the reduction from 8.0M positions to 1.6M.
- Decision: SPRT H0 = 0 against H1 = +15 with a 1,200-game cap, the reported
  figure from the fixed sample, keep only if the SPRT accepts and the point
  estimate is at least +10, revert on rejection or an undecided cap. 1,200 games
  is about 1 sigma 10 Elo at the measured variance; a true +15 reaches the bound
  at about 1,100 games and a true +5 never does.

Cost measured, not estimated: labelling runs at 20,400 positions per second on
one Stockfish process, so the whole sample is about 90 seconds.

## Distillation v1 is void: the teacher was already the teacher (24 December)

The pre-registration was written and the labelling was done before any training,
and the first check on the labels ended it. Our existing dataset labels against
Stockfish static evaluation on the same positions, 50,000 rows: 47,414
bit-identical, maximum difference 1 cp, mean absolute difference 0.05 cp,
r 1.0000. `tools/gen_dataset.py` labels every position with Stockfish's static
evaluation, so "our own search evaluation" was Stockfish's static evaluation.

Both arms of the pre-registered comparison were therefore the same data. Nothing
was measured, no match was run, and v1 is recorded as void rather than as a null.

**A sign fault found on the way.** The first labeller wrote side-to-move relative
labels. The data files are white-relative and `train_nnue.c` flips them to
side-to-move relative itself (line 381), so with both flips half the labels were
inverted. The symptom was a net that could not learn at all: training mse equal
to the target variance, unchanged across three epochs, and every second-layer
unit at zero (max h2 0.0, against 43.3 for the control arm on the same positions,
same schedule, same init seed 7). The diagnosis came from that h2 number, not
from the loss. The rule: when a net learns nothing, check the target's sign
against the trainer's own convention before touching the learning rate, and check
whether the second layer is alive before reading anything into the loss.

**What remains, priced by measurement on this machine.** Stockfish search labels,
one process, one core, 100 positions from the training split:

    depth 10   2.9 ms per position   350 positions per second   1.5M = 1.2 hours
    depth 14  25.1 ms per position    40 positions per second   1.5M = 10.5 hours

A v2 pre-registration, if it is wanted, keeps the control arm, the positions and
the decision rule unchanged and changes only the teacher to Stockfish search at a
stated depth. The control arm for it already exists and is trained: 5 epochs on
the same 1,599,986 positions with the static-eval labels, train mse 0.11573,
validation 0.12186.

## Distillation v2: Stockfish search at depth 13, pre-registered (24 December)

Full text in `docs/prereg_distill_sf_search13_v2.md`. Teacher Stockfish 19 search
at depth 13, verified to differ from the current teacher before any labelling was
spent: on 200 positions, r 0.9233 and mean absolute difference 130.3 cp against
the labels the net was trained on, with zero positions identical. That check is
now a required step, because v1 died of its absence.

Everything else is v1's shape, unchanged: 1,599,986 positions (every fifth row of
the v3 training split, disjoint by game from validation and test), the student
unchanged, the control arm reused from the run already trained (train mse 0.11573,
validation 0.12186), SPRT H0 0 against H1 +15 with a 1,200-game cap, the reported
figure from the fixed sample, keep only if the SPRT accepts and the point estimate
is at least +10, revert on rejection or an undecided cap.

Cost, measured: depth 13 is 11.3 ms per position, 89 positions per second on one
core, so the training split is about 5.0 hours of labelling and the validation
split about 37 minutes. Training about 5 minutes. The match is the long pole at
about 2 hours 40 minutes.

## The opening book: Lichess masters, 2200+ by construction (24 December)

The book is built from `https://explorer.lichess.ovh/masters`, the Lichess
masters database, which contains only games by players rated 2200 or above, so the
rating filter is the source rather than a threshold applied afterwards. Each
position's moves come with their game counts, and the game count is the weight, so
the book carries real frequencies rather than uniform choices. The book is a
derived work of aggregate statistics, not of the games.

Built breadth-first to 12 plies, keeping at most four moves per position and only
moves with at least 50 games, one request per second, every response cached so the
crawl is deterministic and resumable. The output is the engine's own format,
`<fen> | e2e4:12345 d2d4:6789`, which is what `src/book.c` reads and which is off
unless a BookFile is given.

The book is opening preparation, not strength: its gain is measured against
opponents without it, so it never enters the bank figure.

## The book is built, and the engine was not consulting it (24 December)

Book: `tools/book/lichess_masters_2200_12ply.txt`, 1,586 positions, 142,595
bytes, built from `https://explorer.lichess.ovh/masters` (the Lichess masters
database, 2200+ by construction) breadth-first to 12 plies, at most four moves
per position, only moves with at least 50 games, one request per second, 1,692
positions visited in 13.6 minutes, every response cached under /tmp/book_cache so
the crawl is reproducible. Weights are game counts. It is opening preparation and
never enters the bank figure.

**The failure that mattered.** The book loaded and returned a move from the start
position, but returned nothing after `position startpos moves e2e4 e7e5`, while
the same position given as a FEN hit. So it was loaded and not consulted for any
position reached by playing moves, which is every position in a real game, and it
would have looked like it worked. That is exactly the failure mode that makes a
loaded-but-unused book worse than no book.

The cause is the en-passant convention. The engine's own move path sets the
en-passant square after every double pawn push whether or not a capture is legal,
and that square is in the Zobrist key; python-chess's default FEN omits the square
when no capture is legal. So the book's keys and the engine's keys agreed only for
positions set from a FEN. The fix is on the book side: `board.fen(en_passant='fen')`
keeps the square, which is the engine's convention. Verified after the fix: after
1.e4 e5 the book returns g1f3, and after 1.d4 d5 2.c4 it returns c7c6.

**The engine side is left alone for now, and it is a real question.** The standard
convention, which the TT also wants, is to set the en-passant square only when a
capture is legal, so that two otherwise identical positions share a TT entry. The
engine does not do that. Changing it changes the search's key and is therefore a
strength change that needs a match, not a tidy-up to slip in beside a book.
Recorded as an open item, with the book worked around rather than the engine
changed.

## The data-size ladder: pre-registered, not run (24 December)

Full text in `docs/prereg_data_ladder_v1.md`. The question it answers is whether
data volume or capacity is the binding constraint at 205,089 parameters, which
the parameter count alone does not settle: 1.6M positions over 205,089
parameters is 7.8 positions per parameter, below the 10-per-parameter band this
project uses, so the sample is thin by our own standard rather than lavish.

Shape: five nested sizes (100k, 200k, 400k, 800k, 1.6M), one teacher, the same
architecture and code, and **total optimisation steps held at 8,000,000 rather
than epochs**, because the trainer's own comment records that the trajectory
depends on steps and holding epochs fixed would measure the optimisation budget
instead of the data. Readout is held-out MAE on the fixed validation split.

Decision rule fixed in advance: data still helps if the 400k-to-1.6M fractional
MAE improvement is at least 2 percent; capacity binds if it is at most 0.5
percent and the 800k-to-1.6M improvement is under 0.3 percent; otherwise the
ladder is inconclusive and inconclusive is not a licence to buy data.

Stated in advance: MAE is a fit measure, not strength. The only measured
conversion is the bucketing run, where a 3.7 percent MAE improvement bought
+9.6 modeled Elo with an interval of -24.5 to +43.7, indistinguishable from
zero. So a falling curve is necessary but not sufficient to justify buying data;
a flat curve is sufficient to stop.

Runs twice, once on the static teacher and once on depth-13 labels after they
are verified, and only after the first depth-13 net has been trained and
matched. A flat static-teacher ladder does not settle the depth-13 question.

Also recorded: the claim that the net is capacity-bound at "53k parameters and
30 positions per parameter" was wrong on both numbers (205,089 and 7.8) and was
corrected to the user. The residual of 99.2 cp is against the static teacher,
not against depth 13.

## A new move source needs a pv line, and anything reading moves must be checked against it (24 December)

A book move is not a search result, and a component that reads moves from the
search's info pv sees nothing when the move comes from a book. That is exactly
what happened: with the book enabled the engine returned a bare `bestmove` with
no pv, the match harness read the move from the pv, and every game failed with
"illegal-move None" on both colours. It looked like a book that did not work; it
was a book that worked and was invisible to its only consumer.

The fix prints `info depth 0 score cp 0 pv <move>` on the book path, which also
states truthfully that the move came from the book and not from a search.

The rule for next time: whenever a new source of moves is added, check every
consumer that assumes an info pv exists, not just the engine's own output. This
is the same family as the earlier faults of the day: a component measuring
something other than the thing it was thought to measure. It was invisible until
a real game was played through the book, which is the argument for exercising a
feature in a game rather than testing it with hand-typed commands.

## Book openings: measure from where the book ends (24 December)

The user's instruction, adopted: the book stays enabled and is played, but book
plies are not part of what is measured. The harness plays book moves for both
sides from the start until a side has no book entry, that position becomes the
start of the measured game with fresh clocks, and the book line is recorded in
the row and the PGN. Both sides always get the book; never one side only.

Why it is the right rule: it holds the opening constant so the book cannot
flatter one side, it gives every game a different real opening instead of
replaying one fixed start position, and it separates the engine as shipped from
the evaluation change under test. The book becomes opening preparation held
fixed, not a variable in the comparison.

Implementation: `--book-openings <engine book file>` with `--book-opening-count`
and `--book-opening-max`; the old fixed-FEN mode from `--book` remains the
default, so every earlier number is reproducible with the same command line.
The prefix is seeded by (seed, opening index) and generated once per opening, so
both colour assignments of a pair start from the same position. Positions are
keyed with `en_passant='fen'`, the engine's convention. Rows carry `book_plies`
and `book_line`.

**A second book defect, found by the verification.** The explorer returns
castling as king-takes-rook (e1h1), while the engine encodes it as the king's
target square (e1g1): `movegen.c` adds the castle as e1->g1 and `parse_move`
compares against `move_to_str`, so every castling book move failed to parse and
the position silently fell back to a search. 45 book moves were affected. Fixed
in the book generator and the book regenerated from the cached responses.

Verified without a match: prefixes for eight opening indices are legal move
sequences, each 7 plies; the prefix for a given index is identical on repeated
generation, so both colours of a pair start from the same position; and for each
prefix the engine itself has no book entry at the exit position, so the harness
and the engine agree on where the book ends.

Expected and stated in advance: the book exits at a median of about 7 plies,
because it keeps at most four moves per position and needs 50+ games for a move
to be kept. It holds the opening across a family of real openings rather than
going deep.

## The encoding rule: any new source of moves is round-tripped through the engine's own parser (24 December)

Three defects in one day, all the same shape: a component encoded the same chess
fact differently from the engine, and nothing failed loudly.

- **En passant.** The engine keys the en-passant square after every double pawn
  push whether or not a capture is legal; python-chess's default FEN omits it
  when no capture is legal. The book's keys and the engine's keys therefore
  agreed only for positions set from a FEN, and the book was never consulted for
  a position reached by playing moves. Fixed by writing book FENs with
  `en_passant='fen'`.
- **A move is not a search result.** On the book path the engine returned a bare
  `bestmove` with no `info` pv, and the match harness reads the move from the pv,
  so it saw no move at all and every book game failed with "illegal-move None".
  Fixed by emitting `info depth 0 score cp 0 pv <move>` on the book path.
- **Castling.** The explorer returns king-takes-rook (e1h1); the engine encodes
  the king's target square (e1g1) in movegen and in `move_to_str`. Every
  castling book move failed to parse and the position silently fell back to a
  search: 45 book moves, including the highest-weighted continuation in a main
  line.

The rule, to be applied before any new source of moves is trusted:

1. Round-trip every move through the engine's own parser and writer, not through
   a library's idea of the move.
2. Check castling, en passant and promotion specifically, because those are the
   three where encodings differ; ordinary moves agree by accident and hide the
   problem.
3. Exercise the feature in a real game, not with hand-typed commands: the pv
   defect was invisible to every command-line test and appeared on the first
   game played through the book.
4. When a new move source is added, check every consumer that assumes an `info`
   pv exists.


## An 800k depth-13 labelling run runs alongside the 1.6M one (24 December)

The planned run is 1,599,986 positions in a single Kaggle session that cannot be
watched and whose output is not guaranteed if it is killed at the 12 hour limit.
A second run labels 799,993 positions, every second row of the same file, so its
labels are a subset of the planned run's labels and its positions are a strict
subset of the planned positions (checked: 0 rows outside the 1.6M set). It also
happens to be the 800k rung the data ladder needs.

Recorded in `docs/deviation_label13_800k.md`. The point that matters: the 800k
file is insurance, not the experiment. Training the first depth-13 net on it
would be a deviation from `prereg_distill_sf_search13_v2.md` that the user
decides, not a silent fallback.

## The next labelling run is split into kernels, not one monolith (24 December)

A single 1.6M-position session has two failure modes we cannot see: no live
progress, and all-or-nothing output. The next run is four kernels of about 400k
positions each, one per shard. Each finishes in roughly 35 to 40 minutes, each
reports COMPLETE on its own, and each completed kernel's output is retrievable
and usable as the next kernel's input. A kill then costs one shard instead of
everything, and progress is visible from outside as kernels complete.

The other half of the fix is checkpointing during a run: with internet enabled
and the API token stored as a Kaggle Secret, the kernel can push a rolling
directory of finished shard files to a private dataset with
`kaggle datasets version` every 15 minutes, so a killed run leaves its partial
labels on Kaggle. Today's kernel cannot do this: its metadata has
`enable_internet: false`.

## Every Kaggle run logs its own progress, and the log is for the user to watch (24 December)

The user's instruction: anything new on Kaggle must show progress and percentage
in its log, with computed values appearing as they are produced. Recorded in
`docs/kaggle_progress_logging.md` as a contract: per-shard lines every 30 s with
done/total, percentage, rate and ETA, sampled real labels with their scores, a
merged line every 2 minutes, a final summary with the sha256, and a resume that
states how many rows it adopted.

Two things this does not change: the labelling itself, and our inability to read
a running kernel's log from outside. `kaggle kernels output` returns nothing
until a version finishes, and the vault's Kaggle password is rejected by
kaggle.com, so the log belongs to the user on the notebook page. Our
verification remains the finished output.

The 800k insurance run was replaced in place by version 2 with this logging. The
CLI has no cancel command, so version 1 could not be stopped explicitly.

## One slug per shard, and inputs never go in the working directory (24 December)

`kaggle kernels output` takes an owner/slug and has no version argument, so a
slug keeps only its latest version's output: replacing a version loses the
previous one's files. The next labelling run is therefore four kernels under four
separate slugs, one per 400k range, not four versions of one slug.

Same run: the Stockfish copy and the unzipped positions file move to /tmp
instead of /kaggle/working. They were 200.9 MB of a ~250 MB committed output and
they are inputs we already have. Design in `docs/plan_next_labelling_run.md`.

## Mate scores are stored as +-3000, and verification is a tolerance (24 December)

Two amendments to `prereg_distill_sf_search13_v2.md`, both written before any
net was trained and after analysing 282,734 local labels.

Mate handling: the labeller read only `score cp`, so a position whose depth-13
score was a forced mate stored 0 or a compressed centipawn value from a shallower
depth. 127 of 2,000 random rows (6.350 percent, 95 percent interval 5.28 to 7.42)
are mate positions, and all of them change under the fix. Mate rows are kept, not
dropped, and the mate rate is measured on the whole file by counting rows at
exactly +3000 and -3000.

Verification: exact agreement between two label files is impossible, because
Stockfish's depth-13 score depends on the transposition table and therefore on
search history (6 of 6 test positions changed after 500 unrelated searches, by up
to 67 cp; two runs differ by about 40 cp mean absolute difference). The check is
now mean absolute difference under 100 cp and correlation above 0.99 on the same
200 rows, with mate-versus-centipawn disagreements counted separately.

The fixed labeller runs as `theli6ero/chess-distill-label13-fixed`, a new slug
because a slug keeps only its latest version's output. The three earlier runs are
backups and their labels carry defect A.

## The dataset's positions file is called `positions.txt/ctl_train.txt` (24 December)

Uploading `positions_stride5.txt.gz` produced a file whose name literally contains
a slash: `positions.txt/ctl_train.txt`, 97,686,126 bytes. A kernel that looks only
for `positions.txt.gz` or `positions.txt` finds nothing and dies with
`missing input files: positions=None`, which is what killed version 1 of
`chess-distill-label13-fixed` one second in.

The rule: any kernel reading that dataset must accept `ctl_train.txt` as well, and
the input lookup is part of what gets checked when a kernel's logging or file
placement changes, because that is the change that broke it: the same lookup had
a `ctl_train.txt` fallback in the two earlier kernels and I dropped it while
rewriting for /tmp placement.

## Concurrent kernels share the account's CPU, and a run projected over ten hours is reported before it starts (24 December)

Three kernels ran at once: the original 1.6M, the 800k insurance run, and the
fixed 1.6M. The fixed run's own log shows about 10 positions per second per
shard, ETA 634 to 659 minutes, against 35 to 43 per second per shard for a kernel
running alone. Measured and excluded as causes: the mate fix (a string compare per
info line), per-row `out.flush()` (1.0 percent, measured locally, identical
output), and transposition-table clearing (not present: `ucinewgame` appears
nowhere in the pushed code, and defect B was deliberately left unfixed). What is
left is CPU: twelve Stockfish processes across three sessions, and a factor of
3.5 is what sharing one session's four cores three ways looks like.

Rule from now on: at most one labelling kernel at a time, and any run whose
printed ETA implies more than ten hours is reported before it continues, because
eleven hours against a twelve hour session cap is a coin flip and a smaller
guaranteed artifact is worth more.

## Labelling throughput, measured rather than projected (24 December)

The pre-registration's cost figure was 11.3 ms per position, 89 positions per
second on one core, measured earlier on the same day. It no longer reproduces
anywhere.

Measured now, on the same 300 positions, runs alternated, two repeats:

- old labeller, this sandbox: 47.9 and 48.3 positions per second
- new labeller, this sandbox: 50.7 and 46.9
- new labeller without the per-row flush: 51.0 and 48.2
- the same binary on Kaggle, single process, probe kernel with four variants:
  17.0, 17.2, 17.1, 17.2 positions per second across output filesystem, flush
  and parser variants, all within 1.2 percent

So the code changes cost nothing measurable, the output filesystem costs nothing,
and Kaggle's core delivers about a third of what this sandbox delivers: 58
milliseconds per position against 20.

Four shards on one Kaggle session give 40 positions per second in total, which is
2.3x the single-process rate, not 4x. At that rate 1,599,986 positions is 11.1
hours against a 12 hour session cap.

The lesson is the same one that has recurred all day: a carried-forward
throughput number is a premise, and it has to be re-measured before a run is
planned around it. The 43 per second per shard that the fixed run was judged
against was never measured at all.

## This machine has one core, and the trainer's throughput does not reproduce (24 December)

Two measurements that cost a night of the full-file match, recorded so that the
next run plans around them instead of rediscovering them.

**One core.** `nproc` reports 1, and the load average with a single trainer
running is 0.74. Every plan today that assumed four games in parallel on this
machine assumed four cores that do not exist. Four processes on one core share
it, so parallelism buys nothing here: a 1,200-game match at 0.1 s a move is
about 11 s of CPU per game, roughly 3.7 hours, however many processes are
started. The four-process runner is still correct, and it is what makes the
match work on a multi-core machine; on this one it is a queue, not a speedup.

**The trainer's rate does not reproduce.** Measured alone, with nothing else
running, the trainer does 667 positions a second: 7.9 million steps is 3.3 hours
per net. At 11:02 this morning the same binary on the same machine trained a net
on the same 1,599,986 rows in what looked like six minutes, which is about 6,000
positions a second. The two differ by a factor of nine and the cause is not
known. The six-minute figure was never a measurement of training at all: it was
the gap between the label file's mtime and the net's mtime, and training almost
certainly started before the first of those. So the figure to plan on is 667
positions a second, and any future claim about training speed has to come from
the trainer's own progress lines.

Consequence: the pre-registered full-file match needs about 4.1 hours of CPU to
train both nets and about 3.7 hours to play, and this sandbox kills background
processes when it restarts, so the wall time is longer than the CPU time. It is
an overnight job, not an evening one.

## Teacher depth: both search teachers lose, and depth 5 loses less (25 December, corrected)

The depth-5 full-file match puts the static control about +80.6 modeled Elo above
the depth-5 candidate (1 sigma 19.7, 95 percent +42.9 to +120.4 over 329 games,
LLR +3.0893, accept H1), where the same control was +99.1 modeled Elo above the
depth-13 candidate over 252 games. Same positions, same architecture, same
7,899,930 steps, same seed, same control net byte for byte (md5
28ed0bf19e3237d6cfa633b043d749a4), same rule. The only thing that changed is the
depth of the teacher that produced the labels.

So both search teachers lose to the static evaluation in this network, and the
shallower one loses by about 18 modeled Elo less. That 18 is inside the 1 sigma
of either measurement, so this run does not establish that depth 5 is a better
teacher than depth 13; it establishes that neither is a better teacher than the
static evaluation at this budget.

This matches the 432k preview in direction and roughly in size: the preview had
depth 13 at -127 and depth 5 at -95, the full file has -99 and -80.6. The
preview's ordering was right and its magnitudes were pessimistic.

The obligation that follows: do not adopt a search teacher on this evidence. The
static evaluation is the better target at this budget, at both depths tested,
and the honest next question about labels is not "which depth" but "whether a
distilled search target can be made to pay at all in this architecture".

CORRECTION, 21:20: an earlier version of this entry said the depth-5 candidate
won by 83 and that data size had moved the lever by 178 Elo. That was a sign
error: side A of the match is the control, and side A scored 61.40 percent. The
counts were right, the sentence about whose they were was wrong. The corrected
reading is above.

## Threads are capped by the machine, not by the engine (25 December)

Lazy SMP is implemented and safe: a `Threads` option, per-thread search state, a
lock-free transposition table whose entries are verified by XOR, thread-local
NNUE accumulators, helpers that fill the table and never report. It stays in the
code **off by default** (`Threads` defaults to 1), and this entry exists so it is
not re-opened as a bug hunt in a month.

The reason is hardware. A Kaggle CPU session reports 4 logical CPUs with
`cpu cores: 2` and `siblings: 4`: two physical cores with two hyperthreads each.
Measured on that machine, nodes summed over every thread at a fixed time:

- 1 thread 813,211 nodes/s; 2 threads 1.80x; 4 threads 2.10x; 8 threads 2.12x
- the ratio is not limited by the transposition table: 4, 16, 128 and 512 MB
  tables all give 2.05x to 2.22x
- depth reached at a fixed time, which is what strength follows: 68 at one
  thread, 68-69 at two, 62-64 at four, across three different helper designs
  (independent deepening, join-at-depth, join-at-depth with a null window)

Four threads buy 2.1x the nodes and no depth, because the main thread's own share
of the CPU falls as helpers are added: four threads on two physical cores means
the main thread gets about half a machine. Strength follows the main thread's
depth, so the ceiling for a thread gain here is zero, whatever the helper design.
The game results agree: 2 threads +11.3 modeled Elo (undecided), 4 threads -51.6
modeled Elo with the interval's upper bound at about -17.

The obligation that follows: do not re-measure threads on a two-core machine and
do not treat these numbers as an engine verdict. A real test needs four physical
cores, where the main thread keeps a core of its own; `docs/measure_smp_on_four_cores.md`
is the runnable recipe and the pass criteria. The live question is search and
quiescence, which is where the collapse analysis pointed.

## The collapses are not a horizon effect (25 December)

The 481 collapses from the equal-resource match were re-searched four plies
deeper and judged the same way: 93 of 481 (19.3 percent) are avoided by the extra
depth. The deeper search changes its move in 189 of 481 (39.3 percent) but the
new move is usually still a collapse. By cause: king safety 14.3 percent avoided,
material 17.4, tactical miss 20.6, unclassified 28.1. By phase: opening 44.3,
middlegame 19.6, endgame 11.4.

The obligation: the collapse shape ("our move does not answer the immediate
reply") reads like a horizon, and at 13:26 on 25 December that reading was
reported as pointing at search and quiescence first. This measurement says four
more plies of our own search does not avoid the moves, so the depth explanation
is out and the planned checks-in-quiescence change is not the next step. The next
work is in the evaluation terms and in how the search turns depth into a decision,
and any claim about the horizon from now on has to be made against this number.

## No pruning rule is the lever (26 December)

The 481 collapse positions were re-searched with each pruning rule compiled out in
turn, at a fixed depth of 10: futility, SEE pruning, delta pruning and the coarse
late move reductions. The reference build already plays a different move in 288
of the 481 (59.9 percent), and switching any rule off makes the engine avoid
*fewer* collapses - futility 277, SEE pruning 285, delta pruning 277, late move
reductions 270. The unique contribution of each rule, positions it avoids that
the reference does not, is 27, 10, 12 and 32, or 2 to 7 percent of the set.

So no rule is mis-tuned and no rule is the fix. Together with the horizon result
(four more plies avoids 19.3 percent) and the eval result (the network already
prefers the better move in 68.7 percent), the picture is that the search is not
cutting the refutation with one over-eager rule - it is structurally not looking
at the reply. That is a larger piece of work than a margin change, and any future
proposal to loosen one pruning margin has to answer this measurement first.

Two limits to keep with it: "avoided" here means the move changed, not that it
improved - the horizon test shows most changed moves are still collapses - so the
true benefit of disabling a rule is smaller than the unique-contribution column.

## Spend the time budget (26 December)

The iterative deepening loop stopped as soon as 55 percent of the time allowance
was gone, so a move given 0.1 s finished in a median 0.077 s. A quarter of every
move's time was never spent. Raised to 85 percent.

Measured on sixty catalogue positions at 0.1 s a move, single thread: median wall
time 0.077 to 0.101 s, median nodes 95,630 to 116,616, and the tail of the depth
distribution moved - positions reaching depth 9 or more went from 23 in 80 to 28
while the median stayed at 8. Nothing else about the search changed, and an
iteration that cannot finish is abandoned when the budget expires, so a deeper
start cannot corrupt a result.

Two limits, stated because the temptation is to call this a fix. Fourteen percent
more nodes is about a tenth of a ply at the effective branching factor this
engine has, and the catalogue's errors need roughly seven more plies to become
visible. It ships because it is free, not because it is the answer.

Two other search changes were built and measured against the catalogue and both
lost. Ordering losing captures by SEE cut nodes 14 percent at depth 8 but cost 32
percent of throughput, so at a fixed time it searched less. A one-ply check
extension, the direct answer to "the search does not look at the reply", grew the
tree by about an order of magnitude: eighty positions at depth 8 did not finish
in two minutes against thirteen seconds for the reference. Recorded in
docs/search_experiments.md so neither is re-proposed as new.

## The time-budget change did not move the error catalogue (26 December)

Round 4 was the test: 5,000 games at 0.1 s a move against full-strength
Stockfish, judge depth 12, the fixed engine, replaying round 2's openings and
colours exactly, so the comparison is game for game.

| | round 2, before | round 4, after |
| --- | --- | --- |
| engine md5 | 038767dd | 6c66954d |
| positions judged | 216,527 | 216,748 |
| flagged above 150 cp | 17,706 (8.2 percent) | 17,669 (8.2 percent) |
| confirmed at depth 14 | 9,002 | 9,102 |
| errors per game | 1.800 | 1.820 |
| score against Stockfish | 1.0 percent | 1.0 percent |

Paired on the 4,917 openings both rounds played, errors per opening went from
1.831 to 1.851: a mean difference of +0.020 with a standard error of 0.023, nine
tenths of a sigma. Of those openings 1,842 had fewer errors after the change,
1,927 had more and 1,148 were unchanged.

So the change is null. It bought fourteen percent more nodes a move and about a
tenth of a ply, and a tenth of a ply does not show up in a catalogue whose errors
need seven more plies to become visible. It stays in because it costs nothing and
is not harmful, but it is recorded here as a measured null result rather than as
an improvement, and nothing downstream should treat the engine as fixed.

## The SEE re-test at the current evaluation: +2.6, inconclusive, stays off (28 December)

Pre-registered in `docs/prereg_search_retest_see.md`, committed as f966f1e
before the run. Two builds from one source, side A with `-DSEE_ORDER` and side
B without, both sides two threads, 0.1 s a move, 2,000 games over five shards on
the slice-2 openings.

    A 454 W / 1,107 D / 439 L, score 50.38 percent
    modeled +2.6 Elo, 1 sigma 5.2, 95 percent interval -7.6 to +12.8
    LLR -1.21 against H0 zero and H1 +15
    per shard: 49.00, 50.50, 51.38, 48.38, 52.62

Decision under the pre-registered rule: the interval contains zero, so this is
inconclusive and SEE stays off. Not adopted, not refuted.

**What this changes about the earlier rejection.** The 26 December rejection
was on cost, and it predicted a loss: 32 percent less throughput against 14.1
percent fewer nodes, which at a fixed clock searched 66,234 nodes instead of
95,630. On Elo that cost is invisible. The node saving and the throughput cost
cancel at 0.1 s, to within the interval. So the earlier reading, that SEE is a
bad trade, is not what the games say: it is a wash, and a wash with an interval
of plus or minus ten is not worth a compile flag.

**The obligation.** SEE stays off. It is not a candidate for a later
evaluation, because the mechanism is material exchange and no evaluation makes a
material exchange test more accurate. What would revisit it is a search that
reaches materially deeper, where the ordering pays more than the cost, and that
is not on the table at 0.1 s.

## The LMR table re-test at the current evaluation: +12.5, adopted (28 December)

Pre-registered in `docs/prereg_search_retest_lmr.md`, committed as fcf507c
before the run. Two builds from one source, side A with `-DLMR_TABLE` and side B
without, both sides two threads, 0.1 s a move, 2,000 games over five shards on
the slice-2 openings.

    A 457 W / 1,158 D / 385 L, score 51.80 percent
    modeled +12.5 Elo, 1 sigma 5.0, 95 percent interval +2.6 to +22.4
    LLR +1.25 against H0 zero and H1 +15
    per shard: 52.12, 51.38, 52.38, 53.63, 49.50

Decision under the pre-registered rule: the 95 percent lower bound is above
zero, so the table is adopted and is on by default from this commit. Build with
`-DLMR_TABLE_OFF` to get the coarse rule back.

**This reverses the earlier reading, and the reason it was worth re-testing is
the mechanism, not the sample.** Against the classical evaluation the table
scored minus 0.9 Elo with 1.94 percent fewer nodes and 0.050 ply more depth,
which the signature rule reads as a speed change that lost Elo. The
pre-registration said before the run that a late-move reduction is a bet the
evaluation cannot tell the reduced move from the best one, and a more accurate
evaluation makes that bet safer. That is what happened: the same change, on the
corpus net, is +12.5 with the interval clear of zero.

**Validity check that makes the node reading trustworthy.** The table is built
at startup, so a build with `-DLMR_TABLE -DLMR_TABLE_INVARIANT` fills the same
table with the coarse rule and comes out bit-identical to the baseline at a
fixed depth 7 on all three positions tried. The table is wired in correctly and
the difference in play comes from its numbers. The real table saved 1.3 to 14.3
percent of nodes on those three positions, more than the 1.94 percent in the
record, so the old node figure did not reproduce either.

**The obligation.** The table is now part of the shipped configuration, so every
later search comparison runs with it on both sides. If a future evaluation
change moves the LMR result again, that is the same mechanism and the same test.

## Countermove re-test at the current evaluation: -2.6, inconclusive, stays off (28 December)

Pre-registered in `docs/prereg_search_retest_countermove.md`, committed as
098adae before the run. Two builds from one source, side A with `-DCM_ENABLE`
and side B without, both sides carrying the LMR table, two threads, 0.1 s a
move, 2,000 games over five shards.

    A 386 W / 1,213 D / 401 L, score 49.63 percent
    modeled -2.6 Elo, 1 sigma 4.9, 95 percent interval -12.2 to +6.9
    LLR -2.51 against H0 zero and H1 +15
    per shard: 47.75, 48.38, 50.75, 52.38, 48.88

Decision under the pre-registered rule: the interval contains zero, so this is
inconclusive and countermove stays off.

**Why it failed this time.** Not the recorded reason. The record said it costs
nodes, 1.3 percent at depth 10 and 11.0 percent at depth 11, and blamed a
position-independent key in a transposition-heavy search. Before the run the
node cost did not reproduce: with the LMR table on both builds, countermove was
about 1 to 2 percent FEWER nodes at depth 7, 159,484 against 160,949 and 63,048
against 64,607. So this run does not confirm the cost story, and the point
estimate is still negative. What is left is that the ordering noise it adds
costs a little more than the order it buys, at a size the sample can only bound
to plus or minus ten. It is not worth a compile flag either way.

**The obligation.** Off. Unlike SEE, this one is not tied to the evaluation at
all, so there is no later evaluation that would justify re-running it as it
stands. What would justify one is a change to the ordering scheme around it,
which is a different experiment.

## Aspiration re-test at the current evaluation: +3.5, inconclusive, stays off (28 December)

Pre-registered in `docs/prereg_search_retest_aspiration.md`, committed as
ba681b1 before the run. Two builds from one source, side A with `-DASP_ENABLE`
and side B without, both sides carrying the LMR table, two threads, 0.1 s a
move, 2,000 games over five shards.

    A 410 W / 1,200 D / 390 L, score 50.50 percent
    modeled +3.5 Elo, 1 sigma 4.9, 95 percent interval -6.2 to +13.1
    LLR -1.00 against H0 zero and H1 +15
    per shard: 47.50, 50.25, 51.00, 53.63, 50.12

Decision under the pre-registered rule: the interval contains zero, so this is
inconclusive and aspiration stays off.

**Why it failed this time.** The recorded reason does not survive contact. The
record has a narrow window changing the score on 6 of 10 positions and raising
nodes 4 to 5 percent; at depth 7 with the LMR table on, this build used 1 to 18
percent fewer nodes. So the node-cost story is not what is happening. What is
left is that whatever the window saves in nodes, it gives back in re-searches,
and the total lands within plus or minus ten Elo of zero. The written mechanism,
window dependence inherent to PVS with the LMR re-search testing beta, is not
refuted by this run; it is simply not worth a compile flag at this size.

## The four search re-tests together: three washes and one adoption (28 December)

All four at 0.1 s a move, two threads a side, 2,000 games each, pre-registered
separately, run in the order SEE, LMR, countermove, aspiration.

    change        score    modeled Elo   95 percent interval    decision
    SEE           50.38%      +2.6        -7.6 to +12.8         inconclusive, off
    LMR table     51.80%     +12.5        +2.6 to +22.4         adopted, on
    countermove   49.63%      -2.6       -12.2 to +6.9          inconclusive, off
    aspiration    50.50%      +3.5        -6.2 to +13.1         inconclusive, off

**What this says about the earlier rejections.** All four were rejected against
the classical evaluation and deferred to a better one. On the corpus net three
of them are indistinguishable from zero, and the ones whose recorded reason was
a cost in nodes or throughput do not show that cost at all: SEE's 32 percent
throughput penalty, countermove's 1.3 to 11 percent node penalty and
aspiration's 4 to 5 percent node penalty all failed to reproduce on the current
engine. The old rejections were measured correctly and they were measured
against a different engine; what did not survive is the assumption that a small
cost measured then is a small cost now.

**What it says about the sample.** Each interval is about plus or minus ten Elo.
Nothing here can resolve an effect smaller than that, so "inconclusive" for
three of them means the effect is bounded, not that it is zero. The one adoption
clears zero at +2.6 and is a small gain, not a large one.

**The obligation.** LMR is in the shipped configuration from 6a26353, so every
later search comparison runs with it on both sides. SEE, countermove and
aspiration stay off, each with the note above saying why it is not worth a flag
rather than that it was disproved. Re-running any of them needs a change to the
mechanism, not another evaluation.

## Bookkeeping, 28 December: the bank stays the bank

Stated by the user and recorded as stated. The bank stays +182.8 as the one clean
single measurement of the current configuration against classical v4. The work of
28 December is recorded as an approximate delta with additivity assumed, not as a
new bank: LMR +12.5 adopted and the three washes (SEE +2.6, countermove -2.6,
aspiration +3.5). A clean bank update would need a current-against-classical
match, which is not being run and is not urgent.

The root-split thread match, +36.3, was measured on 27 December at 22:55 and is
not part of the 28 December delta.

## The data ladder's cost figure is wrong by a factor of twenty to forty (28 December)

`docs/prereg_data_ladder_v1.md` says each rung is 8,000,000 steps at about
29,000 steps per second, five minutes a rung, 25 minutes for the ladder. That
figure is a carried-forward number and it does not survive being measured, which
is the third time this exact failure has appeared in this record.

Measured on this sandbox, the trainer at `net-corpus/local/trainer` on
`tr.txt`, one process, nothing else running: 140,000 steps in 97.7 seconds of
CPU, which is 1,433 steps a second, so 8,000,000 steps is 1.6 hours a rung. The
record's earlier measurement of 667 positions a second gives 3.3 hours a rung.
So the ladder is 8 to 16 hours of CPU for five rungs, not 25 minutes, and the
pre-registered cost line is off by a factor of 20 to 40.

The plan that follows from it: measure the trainer's rate on the machine that
will run the ladder before starting it, run the five rungs concurrently rather
than in sequence, and report the measured rate rather than the pre-registered
one.

## Data ladder: a timing deviation, accepted, with its root cause (28 December)

The user accepted the timing deviation and asked for it recorded as a deviation
in time and not in the question or the metric. The five rungs, the nested
subsets, the fixed 8,000,000-step budget, the readout and the decision rule are
unchanged from `docs/prereg_data_ladder_v1.md`. Only the wall clock moves: 25
minutes pre-registered, 8 to 9.5 hours measured.

**Root cause, stated as the class of error rather than the factor.** The
pre-registered figure was 29,000 steps a second. That number came from the
corpus-net run note, which records 24,391 steps a second measured on this
sandbox. Neither reproduces: the same trainer, same data, same flags, measured
today, does about 1,200 to 1,400 steps a second here and the corpus note's own
Kaggle measurement was 578 a second. So a number was taken from one context,
where it may have been timed over a short warm window, and carried into another
as a planning premise. It is the same failure as the 6-minute net, the 3.3-hour
training estimate and the 6.4-million-position corpus: a figure becomes a
premise by being quoted, and quoting is not verification.

## The user's prediction for the ladder, recorded before the data (28 December)

His words, recorded as his and not as a finding: MAE falls as data grows; the
sweet spot is around 400k to 800k positions at 8,000,000 steps; the plateau
starts after 800k; and the whole curve sits above the 101.9 cp measured at the
older nets' larger step budgets, because 8,000,000 steps will not reach the same
convergence. If that holds, the ladder says nothing about the 21-million-step
regime.

**Where the record agrees and where it corrects the premise.** The 101.9 cp
figure belongs to the 4.2M net trained five epochs over 4.73 million rows,
about 23.7 million steps, and the 8.4M net at about 40 million. The net that
actually ships now, the corpus net, was trained at 7,600,959 steps, and the two
distillation nets at 7,899,930. So 8,000,000 steps is not below the budget the
current engine is trained at; it is that budget. The ladder therefore measures
the regime of the shipped net and does not transfer to the 19-to-40-million-step
regime the older nets used. Both halves of his prediction can be true at once:
the curve sits above 101.9 because of the step budget, and it is still the
budget the current net uses.

**The limitation that follows, stated before the run.** The ladder's teacher is
the static evaluation, because those labels exist. The shipped net is trained on
corpus labels, a different target. So the ladder answers whether data volume is
binding for this architecture at this step budget, and it does not answer it for
the label set the current net uses. Buying data on the strength of a falling
ladder would still need the same check on the corpus labels.

## The 1.8 cp comparison is withdrawn, and the clean number is 8.3 cp (28 December)

The claim that the ladder's top rung and the older 4.2M net were "the first two
points on the same held-out rows and the same teacher" was wrong, and the user
caught it.

    net                                     positions   steps      MAE on its own split
    4.2M net                                4.2M        ~23.7M     101.9 cp on 200,013 rows
    ladder top rung                         1.58M       8.0M       103.7 cp on 20,000 rows

Two different validation sets, one drawn from the 4.2M dataset's own split and
one the last 20,000 rows of this morning's seed-12345 shuffle. So the two numbers
were never comparable and the "1.8 cp for five times the budget" reading is
withdrawn rather than defended.

**The clean measurement.** `tools/evalnet.c` scores any net the trainer cannot
load, using the engine's own evaluation against a FEN-and-label file, and it
reproduces the trainer's held-out MAE to within 0.2 cp on the ladder's own rows
(103.9 against 103.7), which is what makes it usable as the same instrument. Run
on the ladder's exact 20,000 validation rows:

    ladder top rung, 1.58M positions at 8.0M steps     MAE 103.9 cp
    8.4M net, 8.4M positions at about 40M steps        MAE  95.4 cp

So the larger run is 8.3 cp better on the same rows, not 1.8 worse. The earlier
figure was an artefact of two splits, and the paradox the user spotted - more
budget appearing to buy less - dissolves once the rows are held fixed.

**What the corrected numbers say about the curve.** Inside the ladder, 400k to
1.6M bought 7.6 cp at a fixed budget. Across nets on the same rows, 1.6M to 8.4M
positions bought 8.3 cp, at five times the budget. So the data axis is still
paying at 8.4M positions, and it is not a hard plateau: the two gains are the
same size for a five-fold increase in data.

**The convention that made this hard, recorded so it is not rediscovered.**
`evaluate()` returns a side-to-move relative score and the label files are
white-relative. Compared directly, the ladder's best net reads MAE 455 cp, which
looks like a broken net rather than a broken comparison. Converted properly it
reads 103.9.

## The data-size ladder: data still helps, and the curve decelerates (28 December)

Pre-registered on 24 December in `docs/prereg_data_ladder_v1.md`, run on 28
December. Five rungs, one shuffled 1.6M-position file (seed 12345, built inside
each kernel so the shuffle is identical across rungs), nested prefixes, the last
20,000 rows held out as one shared validation split, and a fixed 8,000,000 total
optimisation steps per rung. Static teacher. Held-out MAE in centipawns, the
same 20,000 rows for every rung:

    100,000 positions,  80 epochs, 8,000,000 steps   r 0.925   MAE 151.9 cp   342 min
    200,000 positions,  40 epochs, 8,000,000 steps   r 0.947   MAE 127.3 cp   377 min
    400,000 positions,  20 epochs, 8,000,000 steps   r 0.959   MAE 111.3 cp   358 min
    800,000 positions,  10 epochs, 8,000,000 steps   r 0.963   MAE 105.5 cp   445 min
  1,579,986 positions,   5 epochs, 7,899,930 steps   r 0.964   MAE 103.7 cp   377 min

Successive doublings bought 24.6, 16.0, 5.8 and 1.8 centipawns. The curve is
strictly monotone and decelerating.

**The pre-registered decision.** g, the fractional MAE improvement from 400k to
1.6M, is (111.3 - 103.7) / 111.3 = 0.0683, which is above the 0.02 threshold and
the ladder is monotone, so the rule says data still helps. The capacity-binds
branch does not fire: it needs the last doubling under 0.005, and it was 0.0171.

**What the rule does not say, and should not be read into it.** The last
doubling on its own, 800k to 1.6M, bought 1.7 percent, which is below the 2
percent the rule uses for the whole 400k-to-1.6M stretch. So the honest reading
is that data still helps and is decelerating fast, not that another doubling
pays what the earlier ones did.

**Cross-check on the same rows, outside the ladder.** The 8.4M net, trained on
8.4M positions at about 40 million steps, scores MAE 95.4 cp on the ladder's own
20,000 rows, against the top rung's 103.9 measured the same way. So 1.6M to 8.4M
positions bought 8.3 cp, larger than the last doubling inside the ladder. The
data axis is still paying at 8.4M positions.

**The limits, stated before the run and unchanged.** MAE is a fit measure, not
strength; the only measured conversion is the bucketing run, where 3.7 percent
of MAE bought +9.6 modeled Elo with an interval of -24.5 to +43.7. And the
teacher here is the static evaluation because those labels exist; the shipped
net trains on corpus labels, whose overlap with this ladder's positions is 494
of 1,599,986, so this ladder does not transfer to the corpus label set without
the same run on it.

**The cost was wrong by 20 to 40 times** and the deviation is recorded above:
25 minutes pre-registered, 342 to 445 minutes per rung measured, five rungs
concurrently.

## The MAE-to-Elo conversion: 8.3 cp of MAE is worth +38 Elo (28 December)

Pre-registered as e413288 in `docs/prereg_match_mae_conversion.md` before the
run, with the user's thresholds written in first. Two nets, same architecture,
same static teacher, same quantisation, same engine source and flags, differing
only in how much static-labelled data they saw and the steps that came with it:

    side A  8.4M net, 8.4M positions, about 40M steps   MAE 95.4 cp
    side B  ladder top rung, 1.58M positions, 7.9M steps MAE 103.9 cp
    both measured on the ladder's own 20,000 held-out rows

2,000 games, 0.1 s a move, two threads a side, the slice-2 openings, five shards
of 400, both binaries verified by md5 before the first game.

    A 495 W / 1,228 D / 277 L, score 55.45 percent
    modelled +38.0 Elo, 1 sigma 4.8, 95 percent interval +28.6 to +47.4
    LLR +7.64 against H0 zero and H1 +15
    per shard: 54.37, 53.87, 57.25, 55.75, 56.00

**The decision under the pre-registered rule.** The 95 percent lower bound is
+28.6, at or above the +15 threshold, so the MAE-to-Elo conversion is
established and a corpus ladder is justified.

**The conversion rate.** 8.3 cp on a 103.9 cp base is 8.0 percent of MAE, and
+38 Elo is 4.75 Elo per percent of MAE. The only earlier conversion point, the
bucketing run, gave 2.6 Elo per percent from a single measurement with a 95
percent interval of -24.5 to +43.7. So the new rate is nearly twice the old
point estimate, and the old point estimate is inside the new interval's
neighbourhood rather than contradicted by it.

**What this does not establish.** The pair differs in data volume and in the
steps that came with it, because both were trained five epochs over their own
sets. So the conversion measured is "8.3 cp of MAE, however it was obtained, is
worth about 38 Elo", which is what the data axis needs, and it is not a claim
that data alone at a fixed budget would buy the same. The ladder's own
400k-to-1.6M gain was 7.6 cp at a fixed budget, a slightly smaller MAE gain than
this pair's, and its Elo value is not measured directly; the honest statement is
that the conversion at this size of MAE difference is around 38 Elo, not that
every 8 cp is 38 Elo.

**The obligation.** A corpus ladder is now justified: the shipped net trains on
corpus labels and the overlap between the ladder's positions and the corpus is
494 of 1,599,986, so the ladder has to be repeated on corpus labels before any
decision to buy corpus data. That is the next thing the data axis needs, and it
is a labelling cost, not a training cost.

## 29 December: the depth-14 teacher fails its readout, and the node is attributed

**The depth-14 teacher run.** 844,551 positions relabelled at depth 14, nine
epochs, 7,600,959 steps, the depth-5 corpus net's recipe with the teacher as the
only variable. Wall clock 5.96 hours. The trainer's held-out readout is
correlation 0.733 and MAE 598.5 cp, against an expected 95 to 105 and against
the depth-5 control's 165.2 cp and 0.848. The engine's own readout on the
20,000 depth-14 validation rows agrees at 598.6 cp and r 0.531.

The labels were checked and are sound: correlation 0.9372 with the depth-5
labels on the same rows, 0.9359 to 0.9388 in every 100,000-row block, means
aligned, 0.04 percent sign disagreements. The failure is not an offset either,
since the mean prediction is 14.0 cp against a label mean of 36.7 and removing
it leaves the error at 598.5.

What the numbers say: the shipped net, trained only on depth-5 labels, ranks
these depth-14 rows at r 0.889, while the net trained on depth-14 labels ranks
them at r 0.531. Training on the target made the net worse at that target than
training on a different one. The reading, as a hypothesis, is overfitting to a
sharper target under nine passes per position; the depth-5 control with the same
nine passes does not overfit, so the recipe and the corpus alone are not the
cause.

The user parked the depth-14 line rather than retraining. The net is kept at md5
`eee3c1769036d12ca1c1ceec2c648c00`, no strength match was run, and the five-epoch
retrain is recorded as optional if the line reopens.

**The node is now fully attributed.** The 865 ns that had never been broken down
is accounted for, with the caveat that the machine is about 2.2 times faster
than the one the 1302 ns node came from (580 ns per node now on the same build
and harness), so the shares transfer and the absolute numbers do not. Evaluation
35.2 percent, NNUE accumulator 12.6, move ordering 14.1, move generation 12.2,
attack detection 8.8, table probe 7.9, table store 1.1, make and unmake 3.3,
search control 4.8. The NNUE work in total is 47.8 percent.

Two things that changes. The table probe costs 189 ns in a real search against
4.3 ns in the primitive benchmark, a 44-fold gap that is cache misses against a
128 MB table, so the old accounting understated it by treating the benchmark
number as the cost. And the evaluation is 35 percent because it is expensive per
call, not because it is called often: a counter inside the evaluation reads 0.885
calls per node, and the same position evaluated twice at the same ply happens on
2.1 percent of evaluations, so a within-node evaluation cache would save under
1 percent and is not worth building.

**What is next, by value per hour.** The partial sort in move ordering, then
making the dense layer cheaper. The code read for the first of those is in
`docs/node_profile.md`: the current ordering is a full insertion sort at every
node with no staging, 0.41 sorts per node, 58 to 63 percent of them quiescence
capture lists, and both killers rank below every capture, so any K-limited cut
drops them while the table move is safe.

## 29 December: the dense layer blocked over four columns

`nn_layer2` was already AVX2 and load-bound, one `vpmaddwd` per 16 int16 and one
weight load plus one activation load per 16 MACs. Blocking four output columns
per pass makes one activation load serve four columns, five loads per 64 MACs
instead of eight, and removes the stack copy of the activations and a redundant
register move that the single-column form carried.

    layer2 per call       198.9 -> 91.0 ns    (2.19x)
    evaluation per call   220.0 -> 102.5 ns   (2.15x)
    search at 500 ms      1,480,931 -> 1,764,326 nps   (+19.1 percent)

Bit identical on 40,000 positions scored through the engine's own integer
evaluation, 20,000 depth-14 and 20,000 depth-5 validation rows, every value
equal. Four columns is a register-pressure ceiling, not a tuning choice: four
accumulators, one activation vector and four weight vectors use nine of sixteen
ymm registers.

The match: 2,000 games, 0.1 s, two threads a side, +473 =1180 -347, score
0.5315, modeled Elo +21.9 with 1 sigma 7.8 and 95 percent +6.7 to +37.2, LLR
+2.81 against a bound of 2.944, so no SPRT stop. The point estimate clears the
+10 acceptance bar and the interval's lower bound does not, so by the rule set
before the run this is not accepted. The change is kept because it is a pure
speed change with a bit-identical evaluation and a positive measurement; the
acceptance question needs about 4,000 games, which would put the lower bound
near +11 if the point estimate holds.

## 30 December: the killer Option A proxy is inconclusive

A capture whose victim is a pawn and whose attacker is not a pawn now orders
below the killers at 1<<19, with every other capture unchanged above them and no
SEE. Pre-registered before the run at +3 to +7 expected, +5 to accept, dropped
below +3.

2,000 games at 0.1 s: +437 =1164 -399, score 0.5095, modeled Elo +6.6 with a
1 sigma of 7.8 and a 95 percent interval of -8.6 to +21.8. LLR +0.34 at H0 zero
against H1 five, so no SPRT stop.

The point estimate clears +5 and the interval includes zero and reaches below
the +3 drop threshold, which the pre-registration named as the case not to
accept. So it is inconclusive rather than adopted.

The node reading that motivated it does not carry the weight it was given. On
ten positions at fixed depth 10 the total falls 16.5 percent, but the
per-position ratios run from 0.6453 to 1.2077 with a standard deviation of
0.1921, five positions worse and four better; the 33 percent figure that started
the discussion came from one probe position and was the outlier.

16.5 percent fewer nodes produced a +6.6 point estimate whose interval includes
zero. A node reduction describes the tree, not the strength.

## 30 December: capture-only generation in quiescence, and where the evaluation's attacks come from

Quiescence now calls `gen_tactical`, which walks the board in the same order as
`gen_moves` and emits only captures and promotions, instead of generating every
move and filtering. The tree is identical, checked three ways: the move lists
agree sequence for sequence over 3,000 positions (6,228 tactical moves, zero
mismatches), perft 5 is 4,865,609 nodes on both builds, and fixed depth 10 over
the ten gate positions is 6,516,920 on both. Speed is +1.38 percent, four
alternating trials all positive (1.0139, 1.0098, 1.0077, 1.0239, sd 0.0062).

It is the default and it ships without a match, on the same reasoning as the
dense-layer blocking: an identical tree cannot change strength, so a match would
measure nothing.

**The evaluation does not use attack detection.** `square_attacked` in
`board.c` is called by `in_check` and by the castling legality test in
`movegen.c`, and by nothing else. The evaluation computes its own attacks inside
`eval.c`, in `mobility()` with the `zone_mask()` helper: it walks the same rays
and counts attacked squares in the king zone directly. So moving attack
detection to bitboards would not touch the evaluation at all, and that work
would be a pure speed change rather than an evaluation change.

## 30 December: the transposition table default becomes 64 MB, with no match run

The built-in `Hash` default moves from 16 MB to 64 MB. The engine had been
running 16 while the gate scripts pinned 64 and the strength kernels pinned 128,
so the default was the one value no measurement used. It now matches the gate.

The measurement: fixed depth 11 over six positions, three sweeps with the order
alternated (128-64-32, then 32-64-128, then 128-64-32), all in one session.
Time to the same depth, as a ratio against 128 MB in the same sweep:

    64 MB  0.9808  0.9771  0.9679  mean 0.9753  sd 0.0067
    32 MB  1.0278  1.0140  1.0096  mean 1.0172  sd 0.0095

Node counts at that depth are deterministic across sweeps: 128 MB 10,262,537,
64 MB 10,387,832 (+1.2 percent), 32 MB 10,895,254 (+6.2 percent). NPS alone
misleads here, because the smaller table buys throughput and pays it back in
extra nodes; time to the same depth is the number that decides it. 64 MB is
faster, 32 MB is not.

**Why no match.** The expected gain is +2 to +3 Elo, and 2,000 games resolve
about plus or minus 15 at 95 percent, so the match could not tell that from zero.
Spending 10 hours to resolve it is not worth it for a change this size. What
does carry the decision is the speed measurement, which is objective and
consistent across three trials, and the size of the tree change, which is small
at +1.2 percent nodes rather than the kind of reshuffle the killer proxy made at
-16.5 percent with a per-position spread of 0.6453 to 1.2077.

**Review flag.** This is the first change in the release line whose strength
rests on a speed measurement over a small tree change rather than on a match or
on an identical tree. If the next match lands below expectation, suspect the
64 MB table first: setting `Hash` back to 128 is a one-line revert and the
comparison above is the only evidence behind it.

The strength kernels now configure our engine at 64 and leave Stockfish at 128,
which is the value every prior match used, so the opponent is fixed and only our
side moves.

## 30 December: the pawn cache speeds the handcrafted evaluation, which is not the match path

A pawn-structure cache is implemented behind `-DPAWNHASH` and proven
tree-identical: 20,000 positions bit-identical across all 25 features and the
final score, perft 5 identical at 4,865,609, fixed depth 10 over the ten gate
positions identical at 6,516,920 in nodes, scores and PVs, and depth 11 over six
positions identical at 7,675,054 nodes. It is 8.7 percent faster on the
handcrafted evaluation (six alternating trials, mean ratio 0.9133, sd 0.0098)
with an 89.1 percent hit rate inside a search.

It does not touch match strength, and that is the point worth recording:
matches run `Eval nnue`, the network path never calls `eval_features`, and a
depth-12 search under `Eval nnue` registers zero hits and zero misses. The
handcrafted evaluation is the engine's UCI default and the surface the feature
weights are tuned against, so this is a speedup for that path only.

**It is the default** (`-DPAWNHASH_OFF` restores the inline path). It ships
without a match and without a review flag, and the reason is narrower than for
the changes above it: it cannot change a tree, and it is not reached at all
under `Eval nnue`, so there is nothing for a match to measure and nothing to
watch afterwards. It is recorded as handcrafted-path speed, not as strength.

## Standing rule: a speed measurement is taken on the shipping path

Any speed measurement is taken on the path the binary actually plays with,
which is `Eval nnue` in every match. A change that does not touch that path is
recorded as debug speed, not strength, however large the number is.

The rule comes from four cases in two days, all the same fault: a value measured
on one path and shipped on another. Stockfish was measured through a mount that
needed a permission fix to work at all. Python-chess worked in the parent and
failed in the workers. The transposition table was measured at 64 and 128 MB
while the binary shipped 16. The pawn cache is 8.7 percent faster on the
handcrafted evaluation and exactly zero on the network path that plays the
matches. Every manifest now records the binary's own option defaults
(`DEFAULTS_A` and `DEFAULTS_B`), so a measurement pinned to one value against a
binary that ships another shows up as a diff instead of a surprise.

## 31 December: slider attack detection over an occupancy bitboard, behind a flag

`-DOCC_BB` adds an occupancy bitboard and piece bitboards to `Position`,
maintained in `make_move` and `unmake_move` with the mailbox as the source of
truth, and answers the slider part of `square_attacked` from precomputed attack
tables indexed by PEXT where the CPU has BMI2 and by a portable bit-compress
where it does not. `-DOCC_VERIFY` recomputes both bitboards from the mailbox
after every make and unmake and aborts on a mismatch, because a wrong occupancy
changes the tree silently rather than crashing.

Proven identical four ways: 2.56 million `square_attacked` comparisons over
20,000 positions agree with the mailbox version, perft 5 is 4,865,609 on the
plain, flag and verify builds with no mismatch across 4.9 million make and
unmake pairs, fixed depth 10 over the ten gate positions is identical in nodes,
scores and PVs at 6,516,920, and the evaluation over 20,000 positions is
bit-identical.

It measures 6.4 percent at fixed depth 11 on the network path (mean ratio
0.9361, sd 0.0048, six alternating trials, nodes identical at 10,387,832) and
0.9349 at depth 12 (nodes identical at 22,139,299), against a 3 percent
acceptance line. `square_attacked` itself falls from 38.1 to 12.0 ns a call.

**It is the default** (`-DOCC_BB_OFF` restores the mailbox ray walks) and it
ships without a match: an identical tree cannot change strength, so there is
nothing for a match to measure. It carries no review flag for the same reason.
BMI2 is used when the CPU reports it and the portable table index is kept and
reachable through `-DOCC_NO_BMI2`, tested rather than assumed.

The leaper-only tables were rejected before this on the same measurement that
motivated this change: they are 16 percent of the function and the sliders were
84 percent.

The ceiling figures that came before the implementation were wrong and the
correction is recorded with the result: they read 28.6 ns for the full function
and 5.3 ns for the leapers, taken from a bench compiled against a stale
`chess.h` in the scratch directory that shadowed the real header. The true values
are 38.1 and 6.0. The ratios held, so the decision to skip the leapers and go for
the sliders stood, but the absolute numbers were about a quarter low.

## 31 December: a measurement records the inputs it was verified against

The manifest used to record build flags and, since yesterday, the binary's own
option defaults. It now records the inputs as well, because the fifth
measurement fault in two days was a source-identity fault: a bench compiled in
the scratch directory included a stale copy of `chess.h` that sat next to it,
which shadowed the real header and gave that program a different `Position`
layout from the engine's. The numbers were wrong by a quarter and nothing said
so.

What exists now:

- `tools/build_guard.py` computes a sha256 over the relative path and content of
  every `.c` and `.h` under `src/`, so two copies of the same source at different
  paths give the same stamp and any edit changes it.
- The stamp is compiled into the binary (`-DBUILD_STAMP`, set by the Makefile)
  and printed in the `uci` reply, so a binary can say which source it came from.
- `tools/sprt.py` refuses to start unless the binary's stamp matches the source
  tree, and records `IDENT_A`, `IDENT_B`, `BINARY_A sha256` and `BINARY_B
  sha256` in the manifest beside the build flags and defaults.
- `build_guard.py --check` asks the compiler which headers each source actually
  includes (`gcc -MM`) and refuses any that resolve outside `src/`, and it scans
  for copies of a project header sitting in a directory that also holds a `.c`
  file, which is the arrangement that caused the fault.

The rule this completes, after the shipping-path rule: a measurement records
what it was built from, what it ran, and what it was configured with. State that
is assumed rather than verified is how all five faults got through.

## 1 January: the king-move accumulator rebuild is skipped by default

`nnue_push` invalidated the moving side's accumulator on every king move and
`nn_ensure` rebuilt it at the next evaluation. With `NN_BUCKETS` at 1 the feature
row index never depends on the king square, so a king move is remove-one,
add-one, and the rebuild was wasted work. It is skipped unless the bucket actually
changes, which keeps the guard correct if king buckets are ever turned on.
`-DNO_KING_REBUILD` restores the old behaviour.

Tree-identical, proven four ways: `NNUE_CHECK` recomputed the accumulator from
scratch and compared it against the incremental one at every evaluation, 7,419,397
evaluations over three depth-13 searches with zero mismatches and zero not-ready;
the network evaluation over 20,000 positions is identical; perft 5 is 4,865,609 on
both builds; fixed depth 10 over the ten gate positions is identical in nodes,
scores and PVs at 6,516,920. Rebuilds fall from 106,881 and 536,872 to zero on the
two measured positions, with push counts and king-move counts unchanged.

Speed on the network path, node counts identical: 1.8 percent at depth 11 (mean
ratio 0.9819, sd 0.0078, six alternating trials) and 1.6 percent at depth 12
(0.9844 over three pairs). The profile had predicted 3.1 percent, taking `nn_full`
at about 240 ns a call; the measured gain of about 10 ns a node implies the
rebuild is nearer 140 ns. It ships without a match, because an identical tree
cannot change strength.

**The rule this produced.** A profile has to be taken on the same workload as the
measurement, not on one position, or the counter has to be split so that per-call
cost and call count are visible separately. The 3.1 percent came from one
position's rebuild rate applied to six different positions.


## Legality pre-test (king-safety branch, not released)

The make-then-test loop pays a make, an in_check and an unmake for every
pseudo-legal move it rejects. The pre-test decides a move without making it, in
two levels: the side to move's pins (a king-ray scan; a pinned piece may only
move along the line through the king and the pinner), and the post-make in_check
exemption (a move the pre-test proves legal cannot expose the king, so the test
is skipped). King moves are decided by an attacked-destination test on the
occupancy without the king. In check, en passant and castling are left to
make-and-test.

Identity, three ways. The perft suite passes every position. The ten gate
positions at depth 10 give 6,516,920 nodes with identical scores and PVs. A
3,000-position differential (full FENs, depth 3) walks 101,697,186 nodes both
ways with 97,160 moves judged and 0 disagreements; a build with
-DLEGAL_PRETEST_VERIFY, which runs make-and-test beside the pre-test and aborts
on the first disagreement, is clean at gate depth 12.

The named edge cases, each checked against `divide` (make-and-test) move for
move: en passant with a pinned-looking pawn (both the rank pin and the diagonal
case where only the captured pawn blocks); double check, where only king moves
survive; castling through an attacked square; a pinned rook capturing the rook
pinning it; and a king stepping into a knight, bishop or rook attack.

**The number, and why it is not the number the arithmetic predicted.** Speed on
the network path, node counts identical, six positions, depth 11, alternating:
pins alone 1.0093 (0.9 percent slower), full 0.9898 in one run and 0.9840 in a
longer one, so about 1 to 1.6 percent faster. The arithmetic had predicted 8 to
11 percent from 0.32 illegal make/unmake pairs a node at 190 ns each.

The pre-test's own counters say why: outside check it rejects 0.004 to 0.012
moves a node, not 0.32. The reference's illegal rejections are 0.16 to 1.45 a
node, but the side to move is in check at only 2.3 to 8.3 percent of nodes, and
those nodes carry many moves each, most of them illegal. Level 2 deliberately
leaves in-check nodes alone, so the 8.7 percent legality-reject share sits
almost entirely where this change does not reach. What is left is the in_check
call itself, 0.8 to 0.95 a node at about 11 ns, against a pin scan of about the
same cost.

**The rule this produced.** A cost attributed by a profile to a mechanism has to
be checked against that mechanism's own count before an estimate is built on it.
"Legality rejects 8.7 percent" was true and still did not describe the nodes the
fix could touch.

**Release addendum (2 Jan).** The move-generation counters and the pre-test's own
counters increment inside the per-move path, so they are compiled out of a release
build (`-DINSTRUMENT` turns them back on, and `make instrument` builds them). The
shipping comparison is therefore against `main` itself, not against the
instrumented branch tip: depth 11, six positions, alternating, node counts
identical, ratio 0.9786 (sd 0.0027 over three pairs), so 2.1 percent faster than
`main`. The flag is `-DLEGAL_PRETEST_OFF`, which restores make-and-test.


## Evasion generation (release)

In check, the search used to generate every pseudo-legal move and throw away the
ones that did not answer the check. It now keeps only king moves, captures of the
checking piece and blocks of its line, with double check reduced to king moves and
en passant kept for make-and-test. The filter compacts the generated list in place,
so the scoring and ordering work that follows also runs over five moves instead of
thirty at those nodes.

Identity, four ways. The perft suite is unchanged. The ten gate positions at depth
10 give 6,516,920 nodes with identical scores and PVs. A differential command
(`evasioncheck`) walks the tree and at every in-check node compares the legal set
with and without the filter: 111 million nodes over 3,000 positions at depth 3,
107,941 in-check nodes, 3,024,561 moves dropped, zero disagreements. And the four
named edge cases are checked against `divide`, which is make-and-test: double check
gives exactly four king moves; an en passant capture that takes the checking pawn
is kept; castling is absent while in check; a pinned rook capturing the rook that
pins it stays legal.

Speed on the network path, six positions, depth 11, alternating, node counts
identical: thirteen ratios across three runs in one session, mean 0.8685, sd
0.017, so 13.2 percent faster (best single run 0.8798, sd 0.0104 over six pairs).
The estimate was 5 to 8 percent. The extra comes from the ordering and scoring
work that is skipped when the list is five moves long rather than thirty, not only
from the make and unmake of moves that could never be legal.

Where the cost was: the side to move is in check at 2.3, 5.4 and 8.3 percent of
nodes on the three measured positions, and those nodes carried 0.16 to 1.45
illegal rejections each. This is the share the legality pre-test could not reach,
and it is now collected.


## Move generation over the bitboards (release)

The generator used to visit all 64 squares at every node and read the board once
per square. It now walks the side's own piece bitboard and dispatches per square
exactly as the mailbox does, so the emitted list is identical move for move: the
same order, the same flags. What the bitboards buy is that empty squares are never
visited and the slider rays come from the attack table instead of a walk. A
type-grouped generator would be faster still but emits a different order, which
moves the tree and would need a match rather than an identity proof; it was not
done.

Identity, four ways. A `genhash` command hashes every generated move list in a
tree walk, from, to, promotion and flags in emission order: 3,088,441 lists and
110,625,860 moves over 3,000 positions at depth 3, hash 2ccbcd222f51ac6a in both
builds. The perft suite is unchanged, the ten gate positions at depth 10 give
6,516,920 nodes with identical scores and PVs, and the evasioncheck differential
is clean.

Speed on the network path, six positions, alternating, node counts identical:
depth 11 gives 0.9680 (sd 0.0019, four pairs) and 0.9737 (sd 0.0036, four pairs)
in two runs, depth 12 gives 0.9686 (two pairs), so about 3 percent. That is well
under the 18 to 19 percent the profile attributed to generation, and the reason is
plain: the mailbox scan was not the expensive part. The board reads were L1 hits,
and the per-piece work is the same in both generators, so removing the empty
squares and the ray walks recovers about a sixth of the bucket.

**The rule this produced.** A profile bucket attributes cost to a phase; it does
not say which part of that phase is expensive. The generation bucket was 18 to 19
percent, and replacing the scan with bitboards recovered 3 percent of the node,
which is the difference between "generation costs this" and "generation's work
costs this".
