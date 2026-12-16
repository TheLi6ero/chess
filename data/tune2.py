import numpy as np
data = np.loadtxt('/tmp/tune_feat.txt')
X = data[:, :-1]; y = data[:, -1]
names = ["mat_p","mat_n","mat_b","mat_r","mat_q","pst_p","pst_n","pst_b","pst_r","pst_q","pst_kmg","pst_keg",
         "mob_n","mob_b","mob_r","mob_q","doubled","isolated","passed","bishoppair","shield","tempo"]
w0 = np.array([100,320,330,500,900,1,1,1,1,1,1,1,3,3,2,1,-12,-15,1,30,1,10], dtype=float)
rng = np.random.default_rng(7); idx = rng.permutation(len(y)); cut = int(0.9*len(y))
tr, va = idx[:cut], idx[cut:]
std = X[tr].std(axis=0) + 1e-9
Xs = X / std
free = np.ones(len(w0), dtype=bool)
free[5:12] = False                      # keep the piece-square tables at their designed scale
lo = np.array([50,250,260,380,700,1,1,1,1,1,1,1,0.5,0.5,0.5,0.2,-30,-30,0,0,0.2,0], float)/std
hi = np.array([150,420,420,600,1100,1,1,1,1,1,1,1,6,6,4,3,0,0,2.5,60,2.5,25], float)/std
def loss(w, K, rows):
    s = Xs[rows] @ w / K
    p = 1.0/(1.0+np.exp(-s))
    return float(np.mean((p - y[rows])**2))
def train(K, epochs=600, lr=0.02, lam=0.002):
    w = w0/std; m = np.zeros_like(w); v = np.zeros_like(w)
    for t in range(1, epochs+1):
        s = Xs[tr] @ w / K
        p = 1.0/(1.0+np.exp(-s))
        g = (2.0/len(tr)) * (Xs[tr].T @ ((p - y[tr]) * p * (1-p))) / K + lam*(w - w0/std)
        g[~free] = 0.0
        m = 0.9*m + 0.1*g; v = 0.999*v + 0.001*g*g
        w -= lr * (m/(1-0.9**t)) / (np.sqrt(v/(1-0.999**t)) + 1e-8)
        w = np.clip(w, lo, hi); w[~free] = w0[~free]/std[~free]
    return w
best=None
for K in [300,400,500,600,800]:
    w = train(K); lv = loss(w,K,va); lt = loss(w,K,tr)
    print("K=%4d train %.5f val %.5f" % (K,lt,lv))
    if best is None or lv < best[0]: best=(lv,K,w)
lv,K,w = best; wo = w*std
print("\nchosen K =", K)
print("default   train %.5f val %.5f" % (loss(w0/std,K,tr), loss(w0/std,K,va)))
print("tuned     train %.5f val %.5f" % (loss(w,K,tr), lv))
print("\nfeature           default      tuned")
for n,a,b in zip(names,w0,wo): print("%-14s %9.3f %9.3f" % (n,a,b))
np.savetxt('/tmp/tuned_w.txt', wo, fmt='%.6f')
open('/tmp/tuned_K.txt','w').write(str(K))
