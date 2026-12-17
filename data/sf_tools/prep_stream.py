import numpy as np, sys, time
# usage: prep_stream.py OUTX OUTY SRC [SRC...]
outx, outy = sys.argv[1], sys.argv[2]; srcs = sys.argv[3:]
P = {'P':0,'N':1,'B':2,'R':3,'Q':4,'K':5,'p':6,'n':7,'b':8,'r':9,'q':10,'k':11}
total = 0
for s in srcs:
    total += sum(1 for _ in open(s))
print("lines", total, flush=True)
X = np.lib.format.open_memmap(outx, mode='w+', dtype=np.uint8, shape=(total, 96))
Y = np.lib.format.open_memmap(outy, mode='w+', dtype=np.float32, shape=(total,))
bits = np.zeros(768, np.uint8)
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
        bits[:] = 0; r = 0; f = 0; ok = True
        for ch in board:
            if ch == '/': r += 1; f = 0
            elif ch.isdigit(): f += int(ch)
            else:
                pi = P.get(ch)
                if pi is None or r > 7 or f > 7: ok = False; break
                bits[pi*64 + (7-r)*8 + f] = 1; f += 1
        if not ok or r != 7: bad += 1; continue
        X[i] = np.packbits(bits)
        if black: cp = -cp                      # to white perspective
        Y[i] = max(-1500, min(1500, cp)); i += 1
        if i % 500000 == 0: print("rows", i, "%.0fs" % (time.time()-t0), flush=True)
X.flush(); Y.flush()
print("valid", i, "skipped", bad, "sec", round(time.time()-t0,1), "mean|cp|", round(float(np.abs(np.asarray(Y[:i])).mean()),0))
