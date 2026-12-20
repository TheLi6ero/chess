import json, sys
import numpy as np
from scipy.optimize import lsq_linear

terms = [json.loads(l) for l in open("/tmp/eval/terms_now.jsonl")]
sf = {}
for l in open("/tmp/eval/sf_ref2.jsonl"):
    d = json.loads(l)
    sf[d["fen"]] = d["sf_static"]

names = ["mat_p","mat_n","mat_b","mat_r","mat_q","pst_p","pst_n","pst_b","pst_r","pst_q","pst_kmg","pst_keg",
         "mob_n","mob_b","mob_r","mob_q","doubled","isolated","passed","bishoppair","shield","develop","kingsafe","tempo"]
default = np.array([100,320,330,500,900,1,1,1,1,1,1,1,4.5,4.5,1.5,0.75,-12,-15,1.0,30,1.0,0,0,10], dtype=float)
free = list(range(5, 21))          # pst_p .. shield; develop and kingsafe stay pinned at 0
lam = float(sys.argv[1]) if len(sys.argv) > 1 else 1.0

def fit(rows):
    F = []; y = []
    for r in rows:
        f = np.array([r["terms"][n] for n in names], dtype=float)
        target = sf[r["fen"]] - f[:5].sum()     # material held at its default 1.0
        F.append(f[free]); y.append(target)
    F = np.array(F); y = np.array(y)
    d = default[free]
    lo = np.where(d >= 0, 0.0, 8.0 * d)
    hi = np.where(d >= 0, 8.0 * d, 0.0)
    # ridge toward the default weights, expressed as extra rows
    A = np.vstack([F, np.sqrt(lam) * np.eye(len(free))])
    b = np.concatenate([y, np.sqrt(lam) * d])
    res = lsq_linear(A, b, bounds=(lo, hi), max_iter=200)
    return res.x

def report(tag, rows):
    w = fit(rows)
    return w

out = {}
for ph in ("opening", "middlegame", "endgame"):
    rows = [r for r in terms if r["phase"] == ph and r["fen"] in sf]
    half1 = rows[0::2]; half2 = rows[1::2]
    w1 = report(ph + " h1", half1); w2 = report(ph + " h2", half2); wf = report(ph + " all", rows)
    out[ph] = (w1, w2, wf)
    c = np.corrcoef(w1, w2)[0, 1]
    signs = sum(1 for a, b in zip(w1, w2) if np.sign(a) == np.sign(b))
    both = sum(1 for a, b in zip(w1, w2) if abs(a - b) <= 0.5 * max(abs(a), abs(b), 1e-9))
    print("\n== %s (n=%d, halves %d and %d, lambda %g)" % (ph, len(rows), len(half1), len(half2), lam))
    print("correlation between halves over the %d fitted terms: %.3f" % (len(free), c))
    print("same sign: %d of %d; within 50%% of each other: %d of %d" % (signs, len(free), both, len(free)))
    print("%-11s %9s %9s %9s %9s" % ("term", "half1", "half2", "all", "default"))
    for i, idx in enumerate(free):
        print("%-11s %9.3f %9.3f %9.3f %9.3f" % (names[idx], w1[i], w2[i], wf[i], default[idx]))
    zeros1 = sum(1 for a in w1 if abs(a) < 1e-6); zeros2 = sum(1 for a in w2 if abs(a) < 1e-6)
    print("terms pinned at zero: half1 %d, half2 %d, full sample %d of %d" % (zeros1, zeros2, sum(1 for a in wf if abs(a) < 1e-6), len(free)))
