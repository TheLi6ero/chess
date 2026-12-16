import chess, numpy as np, sys, time
SRC = "/tmp/sp_eval.txt"
t0 = time.time()
fens = []; cps = []
for line in open(SRC):
    p = line.rsplit(' ', 2)
    if len(p) != 3: continue
    fens.append(p[0]); cps.append(int(p[1]))
n = len(fens)
print("rows", n, "parse start")
X = np.zeros((n, 96), dtype=np.uint8)
y = np.zeros(n, dtype=np.float32)
b = chess.Board()
for i, f in enumerate(fens):
    b.set_fen(f)
    bits = np.zeros(768, dtype=np.uint8)
    for sq in range(64):
        pc = b.piece_at(sq)
        if pc is None: continue
        idx = (0 if pc.color else 6) + (pc.piece_type - 1)   # 0-5 black, 6-11 white
        bits[idx * 64 + sq] = 1
    X[i] = np.packbits(bits)
    y[i] = max(-1500.0, min(1500.0, float(cps[i])))
    if i % 100000 == 0: print(i, round(time.time()-t0,1), flush=True)
np.save("/tmp/X.npy", X); np.save("/tmp/y.npy", y)
print("saved", X.shape, "sec", round(time.time()-t0,1))
