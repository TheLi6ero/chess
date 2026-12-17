import numpy as np, sys, time
# usage: prep_b16_stream.py PREFIX SRC [SRC...]  -> PREFIX.bucket.npy .idx.npy .mask.npy .y.npy
pref = sys.argv[1]; srcs = sys.argv[2:]
P = {'P':0,'N':1,'B':2,'R':3,'Q':4,'K':5,'p':6,'n':7,'b':8,'r':9,'q':10,'k':11}
total = 0
for s in srcs: total += sum(1 for _ in open(s))
print("lines", total, flush=True)
BK = np.lib.format.open_memmap(pref+".bucket.npy", mode='w+', dtype=np.int8, shape=(total,))
IX = np.lib.format.open_memmap(pref+".idx.npy", mode='w+', dtype=np.uint16, shape=(total, 32))
MK = np.lib.format.open_memmap(pref+".mask.npy", mode='w+', dtype=np.uint16, shape=(total, 32))
Y = np.lib.format.open_memmap(pref+".y.npy", mode='w+', dtype=np.float32, shape=(total,))
i = 0; bad = 0; t0 = time.time()
for s in srcs:
    for line in open(s):
        t = line.rsplit(' ', 1)
        if len(t) != 2: bad += 1; continue
        fen, cps = t
        try: cp = int(cps)
        except ValueError: bad += 1; continue
        if i >= total: break
        fld = fen.split()
        if len(fld) < 2: bad += 1; continue
        board = fld[0]; black = (fld[1] == 'b')
        white = not black
        r = 0; f = 0; feats = []; ksq = None; ok = True
        for ch in board:
            if ch == '/': r += 1; f = 0; continue
            if ch.isdigit(): f += int(ch); continue
            pi = P.get(ch)
            if pi is None or r > 7 or f > 7: ok = False; break
            sq = (7-r)*8 + f
            isw = pi < 6
            if isw == white:
                pidx = pi; s2 = sq
            else:
                pidx = pi + 6 if isw else pi - 6; s2 = sq ^ 56
            feats.append(pidx*64 + s2)
            if ch == 'K' and white: ksq = sq
            if ch == 'k' and black: ksq = sq
            f += 1
        if not ok or r != 7 or ksq is None or len(feats) > 32: bad += 1; continue
        m = ksq if white else (ksq ^ 56)
        BK[i] = ((m & 7)//2) + 4*((m >> 3)//2)
        row = np.zeros(32, np.uint16); mrow = np.zeros(32, np.uint16)
        for j, ft in enumerate(feats): row[j] = ft; mrow[j] = 1
        IX[i] = row; MK[i] = mrow
        Y[i] = max(-1500, min(1500, cp)); i += 1
        if i % 500000 == 0: print("rows", i, "%.0fs" % (time.time()-t0), flush=True)
for a in (BK, IX, MK, Y): a.flush()
print("valid", i, "skipped", bad, "sec", round(time.time()-t0,1), "mean|cp|", round(float(np.abs(np.asarray(Y[:i])).mean()),0))
