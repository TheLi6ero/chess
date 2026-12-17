import chess, chess.engine, random, subprocess, sys, time, os, json, re
import numpy as np
STAGE = sys.argv[2] if len(sys.argv) > 2 else "all"
GEN = int(sys.argv[1]); NGAMES = 100; NODES = 8000; CLOCK = 0.05; MGAMES = 8
ENG = "/home/sandbox/chess-engine/engine"
RLENG = "/home/sandbox/chess-engine/engine_rl"
OPENINGS = [
 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
 "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3",
 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 6 5",
 "r2q1rk1/pp1bbppp/2np1n2/2p1p3/2P1P3/2NP1N2/PPB2PPP/R1BQ1RK1 w - - 0 8",
]
BOOK = [
 "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6","e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 c2c3 g8f6",
 "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6","e2e4 e7e6 d2d4 d7d5 b1c3 g8f6 e4e5 f6d7",
 "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 c8f5","d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7",
 "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6","d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 e2e3 e8g8",
 "c2c4 e7e5 b1c3 g8f6 g2g3 d7d5 c4d5 f6d5","d2d4 d7d5 c1f4 g8f6 e2e3 c7c5 c2c3 b8c6",
 "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 e7e6","e2e4 d7d5 e4d5 d8d5 b1c3 d5a5 d2d4 g8f6",
 "e2e4 g8f6 e4e5 f6d5 d2d4 d7d6 g1f3 d6e5","e2e4 e7e5 b1c3 g8f6 f2f4 d7d5 f4e5 f6e4",
 "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 g8f6","d2d4 g8f6 c2c4 c7c5 d4d5 b7b5 c4b5 a7a6",
 "d2d4 g8f6 c2c4 e7e6 g2g3 d7d5 f1g2 f8e7","d2d4 g8f6 c1g5 e7e6 e2e4 h7h6 g5f6 d8f6",
 "e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g7g6","e2e4 e7e5 f2f4 e5f4 g1f3 g7g5 h2h4 g5g4",
 "d2d4 f7f5 g2g3 g8f6 f1g2 e7e6 g1f3 f8e7","e2e4 g7g6 d2d4 f8g7 b1c3 d7d6 c1e3 a7a6",
]
random.seed(1000 + GEN)
os.makedirs("/tmp/rl", exist_ok=True)
def load_set(path):
    s = set()
    try:
        for l in open(path): s.add(l.strip())
    except FileNotFoundError: pass
    return s
seen = load_set("/tmp/rl/seen.txt"); open12 = load_set("/tmp/rl/open12.txt")

if STAGE == "gen":
    eng = chess.engine.SimpleEngine.popen_uci(RLENG)
    out = open("/tmp/rl/data.txt","a"); seenf = open("/tmp/rl/seen.txt","a"); of = open("/tmp/rl/open12.txt","a")
    t0=time.time(); done=0; kept=0; dropped=0; tries=0
    while done < NGAMES and tries < NGAMES*20:
        tries += 1
        b = chess.Board(); opening_key = None; game=[]; ply=0
        if random.random() < 0.5:
            for mv in random.choice(BOOK).split(): b.push(chess.Move.from_uci(mv))
            for _ in range(random.randint(1,4)):
                if b.is_game_over(): break
                b.push(random.choice(list(b.legal_moves)))
        else:
            for _ in range(random.randint(6,10)):
                if b.is_game_over(): break
                b.push(random.choice(list(b.legal_moves)))
        if ply < 12:
            opening_key = " ".join(b.fen().split()[:4])
            if opening_key in open12: continue
        open12.add(opening_key); of.write(opening_key+"\n"); of.flush()
        while not b.is_game_over(claim_draw=False) and ply < 160:
            r = eng.play(b, chess.engine.Limit(nodes=NODES))
            if r.move not in b.legal_moves: break
            b.push(r.move); ply += 1
            if ply >= 12: game.append(b.fen())
        if not b.is_game_over(claim_draw=False): continue
        done += 1
        res = b.outcome().result(); sc = 1.0 if res=="1-0" else (0.0 if res=="0-1" else 0.5)
        newl=[]
        for fen in game:
            k=" ".join(fen.split()[:4])
            if k in seen: dropped+=1; continue
            seen.add(k); newl.append("%s 0 %.1f" % (fen, sc)); seenf.write(k+"\n")
        kept += len(newl); out.write("\n".join(newl)+"\n"); out.flush(); seenf.flush()
    out.close(); seenf.close(); of.close(); eng.quit()
    gen_sec = time.time()-t0
    print("gen-stage done: games %d kept %d dup %.1f%%" % (done, kept, 100.0*dropped/max(dropped+kept,1)))
    raise SystemExit(0)
if STAGE == "train":
    rows=[]
    for line in open("/tmp/rl/data.txt"):
        p=line.rsplit(' ',2)
        if len(p)!=3: continue
        rows.append((p[0], float(p[2])))
    if len(rows) > 800000: rows = rows[-800000:]
    import chess as _c
    b=_c.Board(); X=np.zeros((len(rows),96),np.uint8); y=np.zeros(len(rows),np.float32)
    valid=[]
    for i,(fen,res) in enumerate(rows):
        try: b.set_fen(fen)
        except Exception: continue
        if not b.is_valid(): continue
        bits=np.zeros(768,np.uint8)
        for sq in range(64):
            pc=b.piece_at(sq)
            if pc is None: continue
            idx=(0 if pc.color else 6)+(pc.piece_type-1); bits[idx*64+sq]=1
        X[i]=np.packbits(bits); y[i]=(res-0.5)*2*800.0
        valid.append(i)
    X=X[valid]; y=y[valid]
    d=np.load("/tmp/rl/weights.npz") if os.path.exists("/tmp/rl/weights.npz") else np.load("/tmp/nn_weights_ev.npz")
    W1,B1,W2,B2,W3,B3=[d[k].copy() for k in ("W1","B1","W2","B2","W3","B3")]
    rng=np.random.default_rng(1); n=len(y); idx=rng.permutation(n); cut=int(0.9*n)
    tr,va=idx[:cut],idx[cut:]
    M=[np.zeros_like(p) for p in (W1,B1,W2,B2,W3,B3)]; V=[np.zeros_like(p) for p in (W1,B1,W2,B2,W3,B3)]
    P=[W1,B1,W2,B2,W3,B3]; lr=3e-4; step=0; B=2048
    def rmse(rows_):
        tot=0.0
        for i in range(0,len(rows_),B):
            r_=rows_[i:i+B]; Xb=np.unpackbits(X[r_],axis=1).astype(np.float32)
            h1=np.maximum(Xb@W1+B1,0); h2=np.maximum(h1@W2+B2,0); o=(h2@W3+B3).reshape(-1)
            tot+=float(np.mean((o*400.0-y[r_])**2))*len(r_)
        return np.sqrt(tot/max(len(rows_),1))
    t1=time.time()
    for ep in range(2):
        perm=rng.permutation(len(tr))
        for i in range(0,len(tr),B):
            r_=tr[perm[i:i+B]]; Xb=np.unpackbits(X[r_],axis=1).astype(np.float32); tb=(y[r_]/400.0).reshape(-1,1)
            h1=np.maximum(Xb@W1+B1,0); h2=np.maximum(h1@W2+B2,0); o=h2@W3+B3
            dd=(o-tb)*(2.0/len(r_))
            gW3=h2.T@dd; gB3=dd.sum(0); dh2=dd@W3.T; dh2[h2<=0]=0
            gW2=h1.T@dh2; gB2=dh2.sum(0); dh1=dh2@W2.T; dh1[h1<=0]=0
            gW1=Xb.T@dh1; gB1=dh1.sum(0)
            step+=1
            for k,(p_,g_) in enumerate(zip(P,[gW1,gB1,gW2,gB2,gW3,gB3])):
                M[k]=0.9*M[k]+0.1*g_; V[k]=0.999*V[k]+0.001*g_*g_
                p_ -= lr*(M[k]/(1-0.9**step))/(np.sqrt(V[k]/(1-0.999**step))+1e-8)
    tr_rmse=rmse(tr); va_rmse=rmse(va)
    train_sec=time.time()-t1
    np.savez("/tmp/rl/weights.npz",W1=W1,B1=B1,W2=W2,B2=B2,W3=W3,B3=B3)
    
    
    subprocess.run(["python3","/tmp/export_rl.py"],check=True,capture_output=True)
    subprocess.run(["/tmp/build_variant.sh","nnue_rl.h","engine_rl"],check=True,capture_output=True)
    print("train-stage done: rows %d train_rmse %.0f val_rmse %.0f" % (len(y), tr_rmse, va_rmse))
    open("/tmp/rl/last_train.txt","w").write("%d %.0f %.0f" % (len(y), tr_rmse, va_rmse))
    raise SystemExit(0)
if STAGE == "match":
    res=[]
    for oi,fen in enumerate(OPENINGS):
        for colour in (chess.WHITE, chess.BLACK):
            bb=chess.Board(fen)
            hc=chess.engine.SimpleEngine.popen_uci(ENG)
            nn=chess.engine.SimpleEngine.popen_uci(RLENG)
            e={chess.WHITE:(hc if colour==chess.WHITE else nn), chess.BLACK:(nn if colour==chess.WHITE else hc)}
            plies=0; err=None
            try:
                while not bb.is_game_over(claim_draw=False) and plies<120:
                    r=e[bb.turn].analyse(bb, chess.engine.Limit(time=CLOCK))
                    mv=r["pv"][0]
                    if mv not in bb.legal_moves: err="illegal"; break
                    bb.push(mv); plies+=1
            except Exception as ex: err=repr(ex)
            hc.quit(); nn.quit()
            res.append("ERROR" if err else (bb.outcome().result() if bb.is_game_over(claim_draw=False) else "*"))
            res[-1]=res[-1]+"|"+("hc" if colour==chess.WHITE else "nn")
    w=l=dr=cap=0
    for x in res:
        r,side=x.split("|")
        if r=="*": cap+=1
        elif r=="1/2-1/2": dr+=1
        elif (r=="1-0" and side=="hc") or (r=="0-1" and side=="nn"): w+=1
        else: l+=1
    row="%d,%d,%d,%d,%d,%d" % (GEN,w,l,dr,cap,0)
    open("/tmp/rl/results.csv","a").write(row+"\n")
    print("MATCHRESULT gen %d hc %d nn %d draws %d capped %d" % (GEN,w,l,dr,cap))
