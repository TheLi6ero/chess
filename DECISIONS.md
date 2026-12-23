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
