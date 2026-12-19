#!/usr/bin/env python3
"""How often does the attack-table SEE change a pruning decision?

Pruning is a sign test (see < 0), so what matters is not how many values differ
but how many captures change sign. Samples random positions deeper than the book
and compares the sign of see() against see_replay() on every legal capture.
"""
import chess, random, subprocess, sys
ENGINE="./engine"
random.seed(11)
fens=[]
for line in open("tools/book/2moves_v1.epd"):
    line=line.strip()
    if not line or line.startswith("#"): continue
    fens.append(" ".join(line.split()[:4])+" 0 1")
random.shuffle(fens)
total=0; valdiff=0; flip=0; examples=[]
for fen in fens[:300]:
    b=chess.Board(fen)
    for _ in range(random.randint(20,60)):
        if b.is_game_over(): break
        b.push(random.choice(list(b.legal_moves)))
    if b.is_game_over(): continue
    for m in b.legal_moves:
        if not b.is_capture(m): continue
        out=subprocess.run([ENGINE,"see3",b.fen(),str(m.to_square)],capture_output=True,text=True).stdout.split()
        if len(out)!=3: continue
        fast,rep=int(out[0]),int(out[1])
        total+=1
        if fast!=rep:
            valdiff+=1
            if (fast<0)!=(rep<0):
                flip+=1
                if len(examples)<5: examples.append((b.fen(),chess.square_name(m.to_square),fast,rep))
print("captures compared: %d over 300 random positions"%total)
print("values differing : %d (%.2f%%)"%(valdiff,100*valdiff/total))
print("pruning decision flipped (sign differs): %d (%.3f%%)"%(flip,100*flip/total))
for e in examples: print("  FLIP fen=%s to=%s tables=%d replay=%d"%e)
