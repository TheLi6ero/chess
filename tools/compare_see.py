#!/usr/bin/env python3
"""Compare the attack-table SEE against the replay reference.

Walks 500 book positions, plays a few random moves in each, and for every legal
capture compares three implementations: see() (attack tables, no legality test),
see_replay() (move generator plus a legality test on every capture) and see_slow()
(the board-copy reference). Prints how often each pair disagrees, how many of the
disagreements keep the same sign, and the first few examples.
"""
import chess, random, subprocess, sys, collections
ENGINE="./engine"
random.seed(7)
fens=[]
for line in open("tools/book/2moves_v1.epd"):
    line=line.strip()
    if not line or line.startswith("#"): continue
    fens.append(" ".join(line.split()[:4])+" 0 1")
random.shuffle(fens)
total=0
mism_new_replay=[]; mism_new_slow=[]; mism_replay_slow=[]
by_sign=collections.Counter()
for fen in fens[:500]:
    b=chess.Board(fen)
    for _ in range(random.randint(0,14)):
        if b.is_game_over(): break
        b.push(random.choice(list(b.legal_moves)))
    if b.is_game_over(): continue
    for m in b.legal_moves:
        if not b.is_capture(m): continue
        to=chess.square_name(m.to_square)
        to_sq=m.to_square
        out=subprocess.run([ENGINE,"see3",b.fen(),str(to_sq)],capture_output=True,text=True).stdout.split()
        if len(out)!=3: continue
        fast,rep,slow=int(out[0]),int(out[1]),int(out[2])
        total+=1
        if fast!=rep:
            mism_new_replay.append((b.fen(),to,fast,rep,slow))
            by_sign[(rep>0)==(fast>0)]+=1
        if fast!=slow: mism_new_slow.append((b.fen(),to,fast,rep,slow))
        if rep!=slow: mism_replay_slow.append((b.fen(),to,fast,rep,slow))
print("captures compared: %d"%total)
print("attack-table vs replay  : %d mismatches (%.2f%%)"%(len(mism_new_replay),100*len(mism_new_replay)/total))
print("attack-table vs slow    : %d mismatches (%.2f%%)"%(len(mism_new_slow),100*len(mism_new_slow)/total))
print("replay vs slow          : %d mismatches (%.2f%%)"%(len(mism_replay_slow),100*len(mism_replay_slow)/total))
same_sign=sum(1 for a in mism_new_replay if (a[3]>0)==(a[2]>0))
print("of the attack-table differences, %d keep the same sign as the replay version"%same_sign)
for a in mism_new_replay[:8]:
    print("  DIFF fen=%s to=%s new=%d replay=%d slow=%d"%a)
