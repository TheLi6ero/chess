import chess, numpy as np, sys, time
SRC="/tmp/sf_lab.txt"; OUT="/tmp/bucket16_data.npz"
t0=time.time(); b=chess.Board()
buckets=[]; idxs=[]; masks=[]; ys=[]
for line in open(SRC):
    p=line.rsplit(' ',1)
    if len(p)!=2: continue
    try: b.set_fen(p[0])
    except Exception: continue
    if not b.is_valid(): continue
    cp=int(p[1])                      # already from the side to move
    white = (b.turn==chess.WHITE)
    ksq = b.king(chess.WHITE if white else chess.BLACK)
    if ksq is None: continue
    m = ksq if white else (ksq ^ 56)
    bucket = ((m & 7)//2) + 4*(((m >> 3))//2)   # 16 coarse king regions
    feats=[]
    for sq in range(64):
        pc=b.piece_at(sq)
        if pc is None: continue
        if white:
            pi=(0 if pc.color else 6)+(pc.piece_type-1); s=sq
        else:
            pi=(0 if not pc.color else 6)+(pc.piece_type-1); s=sq^56
        feats.append(pi*64+s)
    mask=[1]*len(feats)
    while len(feats)<32: feats.append(0); mask.append(0)
    buckets.append(bucket); idxs.append(feats[:32]); masks.append(mask[:32]); ys.append(max(-1500,min(1500,cp)))
np.savez(OUT, bucket=np.array(buckets,np.int16), idx=np.array(idxs,np.int16), mask=np.array(masks,np.int8), y=np.array(ys,np.float32))
print("rows",len(ys),"sec",round(time.time()-t0,1),"mean|cp|",round(float(np.abs(ys).mean()),0))
