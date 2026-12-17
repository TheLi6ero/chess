import chess, numpy as np, sys, time
SRC = sys.argv[1]; OUTX = sys.argv[2]; OUTY = sys.argv[3]
t0 = time.time()
rows = []
bad = 0
b = chess.Board()
for line in open(SRC):
    p = line.rsplit(' ', 2)
    if len(p) != 3: bad += 1; continue
    try:
        b.set_fen(p[0])
    except Exception:
        bad += 1; continue
    if not b.is_valid(): bad += 1; continue
    rows.append((p[0], int(p[1])))
n = len(rows)
X = np.zeros((n, 96), dtype=np.uint8); y = np.zeros(n, dtype=np.float32)
for i, (fen, cp) in enumerate(rows):
    b.set_fen(fen)
    bits = np.zeros(768, dtype=np.uint8)
    for sq in range(64):
        pc = b.piece_at(sq)
        if pc is None: continue
        idx = (0 if pc.color else 6) + (pc.piece_type - 1)
        bits[idx * 64 + sq] = 1
    X[i] = np.packbits(bits)
    y[i] = max(-1500.0, min(1500.0, float(cp)))
np.save(OUTX, X); np.save(OUTY, y)
print("valid", n, "skipped", bad, "sec", round(time.time()-t0,1))
