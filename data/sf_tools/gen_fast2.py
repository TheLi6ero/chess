import chess, chess.engine, random, sys, time, hashlib, os
ENGINE="/home/sandbox/chess-engine/engine"; OUT=sys.argv[1]; NODES=int(sys.argv[2]); BUDGET=float(sys.argv[3]); SEED=int(sys.argv[4])
BLOOM=OUT+".bloom"; NBITS=1<<27; NBYTES=NBITS>>3
def hs(k):
    d=hashlib.blake2b(k.encode(), digest_size=16).digest()
    return int.from_bytes(d[:8],'little')%NBITS, int.from_bytes(d[8:],'little')%NBITS
if os.path.exists(BLOOM):
    bits=bytearray(open(BLOOM,'rb').read())
else:
    bits=bytearray(NBYTES); seeded=0
    try:
        for l in open(OUT+".keys"):
            a,b=hs(l.strip()); bits[a>>3]|=1<<(a&7); bits[b>>3]|=1<<(b&7); seeded+=1
    except FileNotFoundError: pass
    print("bloom seeded", seeded, flush=True)
def seen(a,b):
    return ((bits[a>>3]>>(a&7))&1) and ((bits[b>>3]>>(b&7))&1)
def put(a,b):
    bits[a>>3]|=1<<(a&7); bits[b>>3]|=1<<(b&7)
random.seed(SEED)
BOOK=["e2e4 e7e5 g1f3 b8c6 f1b5 a7a6","e2e4 e7e5 g1f3 b8c6 f1c4 f8c5","e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4",
 "e2e4 e7e6 d2d4 d7d5","e2e4 c7c6 d2d4 d7d5","d2d4 d7d5 c2c4 e7e6","d2d4 g8f6 c2c4 g7g6",
 "d2d4 g8f6 c2c4 e7e6","c2c4 e7e5","d2d4 d7d5 c1f4","d2d4 d7d5 c2c4 c7c6","e2e4 d7d5 e4d5 d8d5",
 "e2e4 g8f6","e2e4 e7e5 b1c3","e2e4 e7e5 g1f3 b8c6 d2d4","d2d4 g8f6 c2c4 c7c5","e2e4 c7c5 g1f3 b8c6",
 "d2d4 f7f5","e2e4 g7g6","d2d4 d7d5 e2e4","g1f3 d7d5","e2e4 e7e5 f2f4","d2d4 g8f6 c1g5","e2e4 e7e6"]
eng=chess.engine.SimpleEngine.popen_uci(ENGINE)
out=open(OUT,"a"); kf=open(OUT+".keys","a")
t0=time.time(); kept=0; games=0; last_save=-1e9
while time.time()-t0 < BUDGET:
    b=chess.Board()
    if random.random()<0.5:
        for mv in random.choice(BOOK).split(): b.push(chess.Move.from_uci(mv))
        for _ in range(random.randint(0,3)):
            if b.is_game_over(): break
            b.push(random.choice(list(b.legal_moves)))
    else:
        for _ in range(random.randint(4,10)):
            if b.is_game_over(): break
            b.push(random.choice(list(b.legal_moves)))
    ply=0; buf=[]
    while not b.is_game_over(claim_draw=False) and ply<140:
        r=eng.play(b, chess.engine.Limit(nodes=NODES))
        if r.move not in b.legal_moves: break
        b.push(r.move); ply+=1
        if ply>=10: buf.append(b.fen())
    games+=1
    if time.time()-t0-last_save>20:
        open(BLOOM,'wb').write(bytes(bits)); last_save=time.time()-t0
    new=[]; newk=[]
    for fen in buf:
        k=" ".join(fen.split()[:4]); a,bb=hs(k)
        if seen(a,bb): continue
        put(a,bb); new.append(fen); newk.append(k)
    if new:
        out.write("\n".join(new)+"\n"); out.flush()
        kf.write("\n".join(newk)+"\n"); kf.flush()
        kept+=len(new)
print("games %d kept %d sec %.0f" % (games, kept, time.time()-t0))
eng.quit()
open(BLOOM,'wb').write(bytes(bits))
