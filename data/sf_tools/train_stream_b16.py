import numpy as np, sys, time
# usage: train_stream_b16.py PREFIX [epochs] [out.npz]
pref = sys.argv[1]
EPOCHS = int(sys.argv[2]) if len(sys.argv) > 2 else 8
OUT = sys.argv[3] if len(sys.argv) > 3 else "/tmp/nn_weights_b16_full.npz"
BK = np.load(pref+".bucket.npy", mmap_mode='r'); IX = np.load(pref+".idx.npy", mmap_mode='r')
MK = np.load(pref+".mask.npy", mmap_mode='r'); y = np.load(pref+".y.npy", mmap_mode='r')
n = len(y); rng = np.random.default_rng(3); allidx = np.arange(n)
hold = (allidx % 20 == 0); tr = allidx[~hold]; va = allidx[hold]
print("rows", n, "train", len(tr), "val", len(va), flush=True)
t = np.asarray(y, np.float32)/400.0
H1 = H2 = 64; NF = 16*768
W1 = (rng.standard_normal((NF, H1))*0.01).astype(np.float32); B1 = np.zeros(H1, np.float32)
W2 = (rng.standard_normal((H1, H2))/np.sqrt(H1)).astype(np.float32); B2 = np.zeros(H2, np.float32)
W3 = (rng.standard_normal((H2, 1))/np.sqrt(H2)).astype(np.float32); B3 = np.zeros(1, np.float32)
P = [W1, B1, W2, B2, W3, B3]; M = [np.zeros_like(p) for p in P]; V = [np.zeros_like(p) for p in P]
BATCH = 1024; lr = 1e-3; step = 0
ar = np.arange(BATCH)
def dense(rows):
    m = len(rows)
    bk = np.asarray(BK[rows]).astype(np.int64); fi = np.asarray(IX[rows]).astype(np.int64); mk = np.asarray(MK[rows])
    Xb = np.zeros((m, 768), np.float32); a = np.arange(m)
    for k in range(32):
        nz = mk[:, k].astype(bool)
        if nz.any(): Xb[a[nz], fi[nz, k]] = 1.0
    return Xb, bk
def fwd(Xb, bk):
    a1 = np.zeros((len(bk), H1), np.float32)
    for b in range(16):
        sel = np.nonzero(bk == b)[0]
        if len(sel) == 0: continue
        a1[sel] = Xb[sel] @ W1[b*768:(b+1)*768]
    h1 = np.maximum(a1 + B1, 0); h2 = np.maximum(h1 @ W2 + B2, 0)
    return h1, h2, h2 @ W3 + B3
def rmse(idx):
    tot = 0.0
    for i in range(0, len(idx), 2048):
        r = idx[i:i+2048]; Xb, bk = dense(r); _, _, o = fwd(Xb, bk)
        tot += float(np.sum((o.reshape(-1) - t[r])**2))
    return 400*np.sqrt(tot/len(idx))
for ep in range(1, EPOCHS+1):
    t0 = time.time(); perm = rng.permutation(len(tr)); tot = 0.0
    for i in range(0, len(tr), BATCH):
        rows = tr[perm[i:i+BATCH]]
        Xb, bk = dense(rows); tb = t[rows].reshape(-1, 1)
        h1, h2, o = fwd(Xb, bk)
        d = (o - tb)*(2.0/len(rows))
        gW3 = h2.T @ d; gB3 = d.sum(0); dh2 = d @ W3.T; dh2[h2 <= 0] = 0
        gW2 = h1.T @ dh2; gB2 = dh2.sum(0); dh1 = dh2 @ W2.T; dh1[h1 <= 0] = 0
        gW1 = np.zeros_like(W1)
        for b in range(16):
            sel = np.nonzero(bk == b)[0]
            if len(sel) == 0: continue
            gW1[b*768:(b+1)*768] = Xb[sel].T @ dh1[sel]
        gB1 = dh1.sum(0)
        step += 1
        for k, (p_, g_) in enumerate(zip(P, [gW1, gB1, gW2, gB2, gW3, gB3])):
            M[k] = 0.9*M[k] + 0.1*g_; V[k] = 0.999*V[k] + 0.001*g_*g_
            p_ -= lr*(M[k]/(1-0.9**step))/(np.sqrt(V[k]/(1-0.999**step))+1e-8)
        tot += float(np.sum((o - tb)**2))
    print("epoch %2d train_rmse %.1f cp val_rmse %.1f cp (%.0fs)" % (ep, 400*np.sqrt(tot/len(tr)), rmse(va), time.time()-t0), flush=True)
np.savez(OUT, W1=W1, B1=B1, W2=W2, B2=B2, W3=W3, B3=B3)
print("saved", OUT, flush=True)
