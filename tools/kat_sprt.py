#!/usr/bin/env python3
"""Known-answer test for the SPRT orientation.

The point of this test is that it can fail. Every other guard in this project
compares two routes to the same number and catches a fault in execution; none
of them can catch a fault in interpretation, because when the code does what it
says there is nothing to disagree with. The test-side bug was exactly that
shape: sprt.py correctly recorded A's score and correctly computed an LLR on
it, and answered a different question than we thought we were asking.

So: put a random-move engine on side A and a real engine on side B. B must win
essentially every game, so the LLR must run positive for B and cross the upper
bound. If it runs to the bound in favour of A instead, the question is
inverted and this exits non-zero without anyone having to read the code.

It also covers the variance floor: a saturated score is exactly the case where
an unfloored variance freezes the LLR at zero, so a missing floor hangs here
rather than passing.
"""
import argparse
import importlib.util
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("sprt", os.path.join(HERE, "sprt.py"))
sprt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sprt)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True, help="the real engine, played as B")
    ap.add_argument("--games", type=int, default=20)
    ap.add_argument("--nodes", type=int, default=2000)
    ap.add_argument("--test-side", default="b")
    ap.add_argument("--mode", choices=["saturated", "equal"], default="saturated",
                    help="saturated: a random-move opponent must lose and the LLR must cross the upper bound. "
                         "equal: the same engine on both sides, where the true difference is zero, so the "
                         "LLR must wander without crossing either bound.")
    a = ap.parse_args()

    out = "/tmp/kat_sprt.jsonl"
    if os.path.exists(out):
        os.remove(out)
    if a.mode == "equal":
        # same engine both sides: the true difference is exactly zero, which is
        # the regime every real match runs in. This is the case that catches a
        # broken LLR update, a sign error visible only near an even score, or an
        # accumulator that resets. A symmetric match should cross a bound about
        # alpha of the time; crossing often means the test is miscalibrated.
        side_a = a.engine
        games = max(a.games, 200)
    else:
        side_a = "%s %s" % (sys.executable, os.path.join(HERE, "random_engine.py"))
        games = a.games
    cmd = [sys.executable, os.path.join(HERE, "sprt.py"),
           "--a", side_a,
           "--b", a.engine,
           "--book", os.path.join(HERE, "book/2moves_v1.epd"),
           # openings x 2 colours must exceed the games asked for, or the harness
           # hangs looking for an unplayed pair
           "--book-limit", "300" if a.mode == "equal" else "24",
           "--nodes", str(a.nodes), "--no-sprt", "--max-games", str(games),
           "--test-side", a.test_side, "--out", out, "--quiet",
           # without this the inner run would re-enter this test and recurse
           "--skip-kat"]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)

    import json
    rows = [json.loads(l) for l in open(out)]
    t = sprt.Sprt(0.0, 5.0, 0.05, 0.05)
    for r in rows:
        t.update(r["score"] if a.test_side == "a" else 1.0 - r["score"])
    n, w, d, l, pct, elo, err, llr = t.report()
    if a.mode == "equal":
        ok = t.decision() == "continue"
        print("KAT sprt equal: %d games, side %s scored %.1f%%, LLR %+.2f, decision %s -> %s"
              % (n, a.test_side, pct, llr, t.decision(), "PASS" if ok else "FAIL"))
        if not ok:
            print("KAT FAILED: the same engine on both sides has a true difference of zero, so a "
                  "bound crossing means the test is miscalibrated, not that one side is better.")
            return 1
        return 0
    ok = t.decision() == "accept-H1" and llr >= t.upper
    print("KAT sprt: %d games, side %s scored %.1f%%, LLR %+.2f, decision %s -> %s"
          % (n, a.test_side, pct, llr, t.decision(), "PASS" if ok else "FAIL"))
    if not ok:
        print("KAT FAILED: a random-move opponent should not be beating the engine. "
              "Either the LLR is oriented to the wrong side or it cannot terminate.")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
