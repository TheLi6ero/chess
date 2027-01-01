#!/usr/bin/env python3
"""Check what a binary can actually do, from the binary itself.

A pruning flag that is silently absent is the same class of fault as a bypassed
gate: the code is right, the configuration is wrong, and nothing compares the
two. Futility was measured at +35.5 Elo in December and then left out of the
reference build entirely, which no match log would have shown.

The engine answers a `buildinfo` command with the flags it was compiled with, so
this reads that rather than the build line. Exit 1 on any mismatch.
"""
import argparse
import subprocess
import sys


def buildinfo(binary):
    cmd = binary.split() + ["nnue"] if binary.endswith(".sh") else binary.split()
    p = subprocess.run(cmd, input="uci\nbuildinfo\nquit\n", capture_output=True, text=True, timeout=60)
    for line in p.stdout.splitlines():
        if line.startswith("info string build "):
            out = {}
            for tok in line.split()[3:]:
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    out[k] = v
            return out
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--binary", required=True)
    ap.add_argument("--require", action="append", default=[],
                    help="FLAG=VALUE that must match, e.g. FUTILITY=1")
    a = ap.parse_args()
    info = buildinfo(a.binary)
    if info is None:
        # with nothing required there is nothing to enforce, so a binary that
        # does not answer buildinfo is only a note; with a requirement it fails
        print("%s %s does not answer buildinfo" % ("FAIL" if a.require else "NOTE", a.binary))
        return 1 if a.require else 0
    print("%s: %s" % (a.binary, " ".join("%s=%s" % (k, v) for k, v in info.items())))
    bad = 0
    for req in a.require:
        k, v = req.split("=", 1)
        got = info.get(k)
        if got != v:
            print("FAIL %s: required %s=%s, binary has %s" % (a.binary, k, v, got))
            bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
