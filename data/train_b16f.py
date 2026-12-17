import numpy as np, time
X = np.load("/tmp/Xb16.npy"); y = np.load("/tmp/yb16.npy")
n = len(y); rng = np.random.default_rng(3); idx = rng.permutation(n)
cut = int(0.95*n); tr, va = idx[:cut], idx[cut:]
t = y / 400.0
H1, H2 = 64, 64
W1 = (rng.standard_normal((8*X.shape[1], H1)) * (1.0/np.sqrt(8*X.shape[1]))).astype(np.float32); B1 = np.zeros(H1, np.float32)
W2 = (rng.standard_normal((H1, H2)) * (1.0/np.sqrt(H1))).astype(np.float32); B2 = np.zeros(H2, np.float32)
W3 = (rng.standard_normal((H2, 1)) * (1.0/np.sqrt(H2))).astype(np.float32); B3 = np.zeros(1, np.float32)
P = [W1, B1, W2, B2, W3, B3]
M = [np.zeros_like(p) for p in P]; V = [np.zeros_like(p) for p in P]
BATCH = 2048; EPOCHS = 10; lr = 2e-3
def fwd(Xb):
    a1 = Xb @ W1 + B1; h1 = np.maximum(a1, 0)
    a2 = h1 @ W2 + B2; h2 = np.maximum(a2, 0)
    o = h2 @ W3 + B3
    return h1, h2, o
step = 0
for ep in range(1, EPOCHS+1):
    t0 = time.time(); perm = rng.permutation(len(tr)); tot = 0.0
    for i in range(0, len(tr), BATCH):
        rows = tr[perm[i:i+BATCH]]
        Xb = np.unpackbits(X[rows], axis=1).astype(np.float32)
        tb = t[rows].reshape(-1, 1)
        h1, h2, o = fwd(Xb)
        d = (o - tb) * (2.0 / len(rows))
        gW3 = h2.T @ d; gB3 = d.sum(0)
        dh2 = d @ W3.T; dh2[h2 <= 0] = 0
        gW2 = h1.T @ dh2; gB2 = dh2.sum(0)
        dh1 = dh2 @ W2.T; dh1[h1 <= 0] = 0
        gW1 = Xb.T @ dh1; gB1 = dh1.sum(0)
        grads = [gW1, gB1, gW2, gB2, gW3, gB3]
        step += 1
        for k, (p, g) in enumerate(zip(P, grads)):
            M[k] = 0.9*M[k] + 0.1*g; V[k] = 0.999*V[k] + 0.001*g*g
            p -= lr * (M[k]/(1-0.9**step)) / (np.sqrt(V[k]/(1-0.999**step)) + 1e-8)
        tot += float(np.mean((o - tb)**2)) * len(rows)
    trmse = tot/len(tr)
    vloss = 0.0
    for i in range(0, len(va), BATCH):
        rows = va[i:i+BATCH]
        Xb = np.unpackbits(X[rows], axis=1).astype(np.float32)
        _, _, o = fwd(Xb)
        vloss += float(np.mean((o - t[rows].reshape(-1,1))**2)) * len(rows)
    vmse = vloss/len(va)
    print("epoch %2d train_rmse %.1f cp  val_rmse %.1f cp  (%.0fs)" % (ep, 400*np.sqrt(trmse), 400*np.sqrt(vmse), time.time()-t0), flush=True)
np.savez("/tmp/nn_weights_b16.npz", W1=W1, B1=B1, W2=W2, B2=B2, W3=W3, B3=B3)
print("saved weights")
