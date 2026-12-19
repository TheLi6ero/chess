#!/usr/bin/env python3
"""Unit tests for the static exchange evaluation.

Each case is a position, the square being captured on, and the value the swap
sequence should return for the side to move.

Two implementations are checked. `seereplay` replays the exchange through the move
generator and tests every capture for legality, so it is the exact reference and
its values are asserted. `see` is the attack-table version the search calls, which
deliberately skips the legality test (no pin or check detection); its values are
printed next to the reference for comparison and are not asserted. A difference is
expected wherever a capture is illegal, and the point of the column is to show that
the differences are rare and understood.
"""
import subprocess, sys, os
HERE=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.dirname(HERE)
ENGINE=os.path.join(ROOT,"engine")

# (name, fen, to-square, expected, note)
CASES=[
 ("pawn takes rook, rook defended by a pawn",
  "4k3/8/5p2/4r3/3P4/8/8/4K3 w - - 0 1", 36, 400,
  "500 for the rook minus 100 for our pawn recaptured on e5"),
 ("rook takes pawn, pawn defended by a pawn",
  "4k3/8/4p3/3p4/8/8/8/3RK3 w - - 0 1", 35, -400,
  "100 for the pawn minus 500 for our rook"),
 ("knight takes bishop, bishop defended by a knight",
  "4k3/4n3/8/3b4/8/2N5/8/4K3 w - - 0 1", 35, 10,
  "330 minus 320 with our 320/330 piece values"),
 ("bishop takes pawn on f7, pawn defended by the king",
  "4k3/5p2/8/8/2B5/8/8/4K3 w - - 0 1", 53, -230,
  "100 minus 330"),
 ("rook takes knight defended by a bishop and a pawn",
  "4k3/8/2p5/3n4/8/4b3/8/3RK3 w - - 0 1", 35, -180,
  "320 minus 500: whichever defender recaptures, what it wins is our rook"),
 ("x-ray: rook behind a rook on the file",
  "r3k3/8/8/r7/R7/8/8/R3K3 w - - 0 1", 32, 500,
  "Rxa5, Rxa5, and the rook on a1 is revealed for the third capture"),
 ("pawn promotes on capture, undefended rook",
  "r3k3/1P6/8/8/8/8/8/4K3 w - - 0 1", 56, 500,
  "bxa8=Q and nothing recaptures"),
 ("pawn promotes on capture, rook defended by the king",
  "rk6/1P6/8/8/8/8/8/4K3 w - - 0 1", 56, -400,
  "500 for the rook minus 900 for the new queen"),
 ("king cannot capture a defended pawn",
  "4k3/8/4p3/3p4/4K3/8/8/8 w - - 0 1", 35, 0,
  "Kxd5 is illegal, so there is no legal attacker"),
]

def value(fen, to, cmd="see"):
    out=subprocess.run([ENGINE,cmd,fen,str(to)],capture_output=True,text=True)
    return int(out.stdout.strip())

def main():
    bad=0; differ=0
    print("%-52s %8s %8s %8s  %s" % ("case","expected","replay","tables","note"))
    for name,fen,to,exp,note in CASES:
        got=value(fen,to,"seereplay")
        fast=value(fen,to,"see")
        ok = got==exp
        if not ok: bad+=1
        if fast!=got: differ+=1
        print("%-52s %8d %8d %8d  %s%s" % (name,exp,got,fast,note,"" if ok else "   <-- FAIL"))
    print()
    print("attack-table differs from the replay reference on %d of %d cases" % (differ,len(CASES)))
    if bad:
        print("FAIL: %d of %d reference cases" % (bad,len(CASES)))
        return 1
    print("PASS: all %d reference cases" % len(CASES))
    return 0

if __name__=="__main__":
    sys.exit(main())
