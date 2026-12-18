#!/usr/bin/env python3
"""Regression test for the match scoring path.

The harness once recorded white's score instead of the candidate's, which made
every match measure the colour asymmetry between the two paired games. Both
bugs of that kind were invisible in the totals, so this test pins the contract
down with two games whose result is not in doubt: engine A at 20k nodes against
engine B at 2k nodes, once with each colour. A must score close to 1.0 both
times. If the score is white's, the second game reports 0.0 and this fails.
"""
import json, os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ENGINE = os.path.join(ROOT, "tools", "engine_baseline")

def run():
    out = tempfile.mktemp(suffix=".jsonl")
    cmd = [sys.executable, os.path.join(HERE, "depthgate.py"),
           "--a", ENGINE, "--b", ENGINE,
           "--nodes-a", "20000", "--nodes-b", "2000",
           "--no-sprt", "--max-games", "2", "--out", out, "--quiet"]
    subprocess.run(cmd, check=True, capture_output=True, text=True)
    rows = [json.loads(l) for l in open(out)]
    os.unlink(out)
    return rows

def main():
    rows = run()
    assert len(rows) == 2, "expected two games, got %d" % len(rows)
    colours = sorted(r["a_colour"] for r in rows)
    assert colours == ["black", "white"], colours
    bad = []
    for r in rows:
        if r["score"] < 0.75:
            bad.append(r)
    for r in rows:
        print("A with %s: score %.1f" % (r["a_colour"], r["score"]))
    if bad:
        print("FAIL: A is much stronger and must score near 1.0 from both colours")
        print("A record with the wrong perspective shows up as 0.0 when A had black.")
        return 1
    print("PASS: the recorded score is engine A's from both colours")
    return 0

if __name__ == "__main__":
    sys.exit(main())
