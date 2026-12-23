#!/usr/bin/env python3
"""Validate the SPRT LLR arithmetic against theory on synthetic games.

No engine, no positions: only the likelihood ratio. If the harness's LLR does
not match theory here, every undecided result in the record is suspect for a
reason that has nothing to do with where H1 was placed.

Two things are checked.
  1. The expected LLR per game against the closed form for the normal
     approximation the harness uses, (e1-e0)*(p-(e0+e1)/2)/var.
  2. The games needed to cross, across placements of H1 relative to the true
     score. Theory says the growth rate is maximised when H1 sits on the true
     effect and falls off in both directions, because a hypothesis far from the
     truth is a poor model of it.
"""
import importlib.util, os, random, statistics, sys

here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("sprtmod", os.path.join(here, "sprt.py"))
sprtmod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sprtmod)
Sprt = sprtmod.Sprt

def p_of(elo):
    return 1.0 / (1.0 + 10.0 ** (-elo / 400.0))

def run(true_elo, h1_elo, trials=1000, max_games=6000, seed=7):
    p = p_of(true_elo)
    rnd = random.Random(seed)
    acc1 = acc0 = undec = 0
    games = []
    llr_sum = 0.0
    llr_n = 0
    for _ in range(trials):
        t = Sprt(0.0, h1_elo, 0.05, 0.05)
        g = 0
        while g < max_games:
            sc = 1.0 if rnd.random() < p else 0.0
            t.update(sc)
            g += 1
            if g <= 100:
                llr_sum += 0.0  # per-game increments measured below
            d = t.decision()
            if d != "continue":
                break
        d = t.decision()
        if d == "accept-H1":
            acc1 += 1
        elif d == "accept-H0":
            acc0 += 1
        else:
            undec += 1
        games.append(g)
    # per-game expected LLR, measured on a fresh long run at the same score
    t = Sprt(0.0, h1_elo, 0.05, 0.05)
    for _ in range(20000):
        t.update(1.0 if rnd.random() < p else 0.0)
    per_game = t.llr / t.n
    e0, e1 = t.e0, t.e1
    var = p * (1.0 - p)
    theory = (e1 - e0) * (p - (e0 + e1) / 2.0) / var
    return dict(true=true_elo, h1=h1_elo, acc1=acc1 / trials, acc0=acc0 / trials,
                undec=undec / trials, med=statistics.median(games),
                per_game=per_game, theory=theory, upper=t.upper)

print("true  H1    P(acceptH1) P(acceptH0) P(undecided) median games  LLR/game  theory  ratio")
cells = [(37.5, 5.0), (37.5, 37.5), (37.5, 150.0), (0.0, 25.0), (17.8, 25.0), (182.8, 150.0)]
for true_elo, h1 in cells:
    r = run(true_elo, h1)
    print("%5.1f %6.1f   %8.3f   %8.3f    %8.3f     %7.0f      %+7.5f %+7.5f  %5.3f"
          % (r["true"], r["h1"], r["acc1"], r["acc0"], r["undec"], r["med"],
             r["per_game"], r["theory"], r["per_game"] / r["theory"] if r["theory"] else float("nan")))
