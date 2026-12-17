import numpy as np, time
d=np.load("/tmp/bucket_data.npz")
bucket=d["bucket"].astype(np.int64); idx=d["idx"].astype(np.int64); y=d["y"].astype(np.float32)
n=len(y); rng=np.random.default_rng(11); perm=rng.permutation(n); cut=int(0.95*n)
tr,va=perm[:cut],perm[cut:]
H1,H2=64,64; NF=64*768
W1=(rng.standard_normal((NF,H1))*0.01).astype(np.float32); B1=np.zeros(H1,np.float32)
W2=(rng.standard_normal((H1,H2))/np.sqrt(H1)).astype(np.float32); B2=np.zeros(H2,np.float32)
W3=(rng.standard_normal((H2,1))/np.sqrt(H2)).astype(np.float32); B3=np.zeros(1,np.float32)
P=[W1,B1,W2,B2,W3,B3]; M=[np.zeros_like(p) for p in P]; V=[np.zeros_like(p) for p in P]
B=512; EPOCHS=3; lr=1e-3; step=0
def fwd(rows):
    bk=bucket[rows]; fi=idx[rows]; m=len(rows)
    acc=np.tile(B1,(m,1))
    for k in range(32):
        acc += W1[bk*768+fi[:,k]]
    h1=np.maximum(acc,0); h2=np.maximum(h1@W2+B2,0); o=h2@W3+B3
    return h1,h2,o,fi,bk
def rmse(rows):
    tot=0.0
    for i in range(0,len(rows),B):
        r_=rows[i:i+B]; _,_,o,_,_=fwd(r_); tot+=float(np.mean((o.reshape(-1)-y[r_])**2))*len(r_)
    return np.sqrt(tot/len(rows))
for ep in range(1,EPOCHS+1):
    t0=time.time(); order=rng.permutation(len(tr)); tot=0.0
    for i in range(0,len(tr),B):
        rows=tr[order[i:i+B]]; h1,h2,o,fi,bk=fwd(rows)
        tb=(y[rows]/400.0).reshape(-1,1); dd=(o-tb)*(2.0/len(rows))
        gW3=h2.T@dd; gB3=dd.sum(0); dh2=dd@W3.T; dh2[h2<=0]=0
        gW2=h1.T@dh2; gB2=dh2.sum(0); dh1=dh2@W2.T; dh1[h1<=0]=0
        # sparse gradient for the bucketed first layer
        rowsF=(bk[:,None]*768+fi).reshape(-1)                     # (m*32,)
        vals=np.repeat(dh1,32,axis=0)                             # (m*32,H1)
        lin=(rowsF[:,None]*H1+np.arange(H1)[None,:]).reshape(-1)
        gW1=np.bincount(lin,weights=vals.reshape(-1),minlength=NF*H1).astype(np.float32).reshape(NF,H1)
        gB1=dh1.sum(0)
        step+=1
        for k,(p_,g_) in enumerate(zip(P,[gW1,gB1,gW2,gB2,gW3,gB3])):
            M[k]=0.9*M[k]+0.1*g_; V[k]=0.999*V[k]+0.001*g_*g_
            p_ -= lr*(M[k]/(1-0.9**step))/(np.sqrt(V[k]/(1-0.999**step))+1e-8)
    print("epoch %d train %.0f val %.0f (%.0fs)" % (ep, rmse(tr), rmse(va), time.time()-t0), flush=True)
np.savez("/tmp/bucket_w.npz",W1=W1,B1=B1,W2=W2,B2=B2,W3=W3,B3=B3)
print("saved", W1.shape, "params", NF*H1+H1*H2+H2)
