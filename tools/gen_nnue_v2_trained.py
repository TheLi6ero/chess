#!/usr/bin/env python3
"""Emit src/nnue_weights_v2.h from a trained weight dump (tools/train_nnue.c --save).

Quantisation chain, matching src/nnue.c exactly:
    acc[j] = b1[j] + sum over active features of w1[row][j]      (int16)
    h1[j]  = max(acc[j], 0)
    h2[j]  = max((sum_i w2[j][i]*h1[i]) >> SH2, 0)               (int16)
    o      = b3 + sum_j w3[j]*h2[j]                              (int32)
    cp     = o * NN_SCALE

Scales are chosen from the trained magnitudes so each stage uses its integer
range without overflowing: w1 uses int8 up to 100 of 127, w2 uses int16 up to
2000 so 512 products of at most 320 (h1) stay far inside int32, and h2 is
shifted down to about 3000. The script then re-runs both the float and the
integer pipeline over a sample and prints their correlation, so the header is
verified before it is used rather than after.
"""
import os
import sys, math

H1, H2, IN = 256, int(os.environ.get("NN_H2", "16")), 768

def load(path):
    v = {}
    lines = [l.strip() for l in open(path) if l.strip()]
    i = 0
    while i < len(lines):
        t = lines[i].split()
        i += 1
        if t[0] == "W1":
            n = int(t[1]) * int(t[2]); v["W1"] = [float(x) for x in lines[i:i+n]]; i += n
        elif t[0] == "B1":
            n = int(t[1]); v["B1"] = [float(x) for x in lines[i:i+n]]; i += n
        elif t[0] == "W2":
            n = int(t[1]) * int(t[2]); v["W2"] = [float(x) for x in lines[i:i+n]]; i += n
        elif t[0] == "B2":
            n = int(t[1]); v["B2"] = [float(x) for x in lines[i:i+n]]; i += n
        elif t[0] == "W3":
            n = int(t[1]); v["W3"] = [float(x) for x in lines[i:i+n]]; i += n
        elif t[0] == "B3":
            v["B3"] = float(t[1])
    return v

def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "/tmp/nnue/net.txt"
    w = load(src)
    W1, B1, W2, B2, W3, B3 = w["W1"], w["B1"], w["W2"], w["B2"], w["W3"], w["B3"]

    # bucket count is inferred from the dump, so a bucketed dump cannot be
    # converted as if it were plain: rows = NB * IN
    NB = max(1, len(W1) // H1 // IN)
    if len(W1) != NB * IN * H1:
        sys.exit("W1 is %d values, not a multiple of IN*H1" % len(W1))

    m1 = max(abs(x) for x in W1) or 1.0
    s1 = m1 / 100.0
    w1 = [int(round(x / s1)) for x in W1]
    b1 = [int(round(x / s1)) for x in B1]

    m2 = max(abs(x) for x in W2) or 1.0
    s2w = m2 / 2000.0
    # h2 magnitude in float is unknown until we run it; shift so it lands near 3000
    sh2 = 0
    s2 = s1 * s2w
    w2 = [int(round(x / s2w)) for x in W2]
    b2 = [int(round(x / s2)) for x in B2]

    m3 = max(abs(x) for x in W3) or 1.0
    s3w = m3 / 100.0
    w3 = [int(round(x / s3w)) for x in W3]

    # choose SH2 from the largest h2 the float net produces on the sample
    sample = []
    for line in open("/tmp/nnue/test.txt"):
        p = line.split("\t")
        if len(p) != 2: continue
        sample.append(p[0])
        if len(sample) >= 4000: break

    import chess
    def king_bucket(b, persp):
        k = b.king(chess.WHITE if persp == chess.WHITE else chess.BLACK)
        if k is None: return 0
        s = k if persp == chess.WHITE else (k ^ 56)
        return (((s & 7) >= 4) + (2 if (s >> 3) >= 4 else 0)) & (NB - 1)

    def feats(b, persp):
        out = []
        base = king_bucket(b, persp) * IN
        for sq in range(64):
            pc = b.piece_at(sq)
            if not pc: continue
            own = 0 if (pc.color == chess.WHITE) == (persp == chess.WHITE) else 6
            t = pc.piece_type
            s = sq if persp == chess.WHITE else (sq ^ 56)
            out.append(base + (own + t - 1) * 64 + s)
        return out

    def h1_both(b):
        a = [B1[j] for j in range(H1)]
        for f in feats(b, b.turn):
            r = f * H1
            for j in range(H1): a[j] += W1[r + j]
        c = [B1[j] for j in range(H1)]
        for f in feats(b, not b.turn):
            r = f * H1
            for j in range(H1): c[j] += W1[r + j]
        return [x if x > 0 else 0.0 for x in a] + [x if x > 0 else 0.0 for x in c]

    h2max = 0.0
    for fen in sample[:1500]:
        h1 = h1_both(chess.Board(fen))
        for j in range(H2):
            s = B2[j]; r = j * 2 * H1
            for i in range(2 * H1):
                s += W2[r + i] * h1[i]
            if s > h2max: h2max = s
    sh2 = max(0, int(round(math.log2(max(1e-9, h2max / (s1 * s2w * 3000.0))))))
    s2 = s1 * s2w * (1 << sh2)
    b2 = [int(round(x / s2 * (1 << sh2))) for x in B2]   # bias is added before the shift
    s3 = s2 * s3w
    NN_SCALE = s3 * 400.0
    b3 = int(round(B3 / s3))

    # verify: float pipeline vs integer pipeline on the same positions
    def fwd_float(b):
        own = feats(b, b.turn); opp = feats(b, not b.turn)
        h1 = [B1[j] for j in range(H1)]
        for f in own:
            r = f * H1
            for j in range(H1): h1[j] += W1[r + j]
        h1 = [x if x > 0 else 0.0 for x in h1]
        h1b = [B1[j] for j in range(H1)]
        for f in opp:
            r = f * H1
            for j in range(H1): h1b[j] += W1[r + j]
        h1 = h1 + [x if x > 0 else 0.0 for x in h1b]
        h2 = []
        for j in range(H2):
            s = B2[j]; r = j * 2 * H1
            for i in range(2 * H1): s += W2[r + i] * h1[i]
            h2.append(s if s > 0 else 0.0)
        o = B3
        for j in range(H2): o += W3[j] * h2[j]
        return o * 400.0

    def fwd_int(b):
        acc = [b1[j] for j in range(H1)]
        for f in feats(b, b.turn):
            r = f * H1
            for j in range(H1): acc[j] += w1[r + j]
        accb = [b1[j] for j in range(H1)]
        for f in feats(b, not b.turn):
            r = f * H1
            for j in range(H1): accb[j] += w1[r + j]
        h1 = [x if x > 0 else 0 for x in acc] + [x if x > 0 else 0 for x in accb]
        h2 = []
        for j in range(H2):
            s = b2[j]; r = j * 2 * H1
            for i in range(2 * H1): s += w2[r + i] * h1[i]
            h2.append((s >> sh2) if s > 0 else 0)
        o = b3
        for j in range(H2): o += w3[j] * h2[j]
        return o * NN_SCALE

    N = 600
    a, bb = [], []
    for fen in sample[:N]:
        b = chess.Board(fen)
        a.append(fwd_float(b)); bb.append(fwd_int(b))
    ma, mb = sum(a) / N, sum(bb) / N
    sa = math.sqrt(sum((x - ma) ** 2 for x in a)); sb = math.sqrt(sum((y - mb) ** 2 for y in bb))
    r = sum((x - ma) * (y - mb) for x, y in zip(a, bb)) / (sa * sb)
    mae = sum(abs(x - y) for x, y in zip(a, bb)) / N
    print("scales: s1 %.6f s2w %.6f SH2 %d s2 %.6f s3w %.6f s3 %.6f NN_SCALE %.8f"
          % (s1, s2w, sh2, s2, s3w, s3, NN_SCALE))
    print("int8 w1 max %d (limit 127), int16 w2 max %d, int8 w3 max %d, h2 float max %.1f"
          % (max(abs(x) for x in w1), max(abs(x) for x in w2), max(abs(x) for x in w3), h2max))
    print("float vs integer pipeline on %d positions: r %.6f  MAE %.2f cp" % (N, r, mae))

    def emit(name, ctype, vals, per=20):
        out = ["static const %s %s[%d] = {" % (ctype, name, len(vals))]
        for i in range(0, len(vals), per):
            out.append("  " + ",".join(str(v) for v in vals[i:i+per]) + ",")
        out.append("};")
        return "\n".join(out)

    with open("src/nnue_weights_v2.h", "w") as f:
        f.write("/* generated by tools/gen_nnue_v2_trained.py from %s */\n" % src)
        f.write("#define NN_H1 %d\n#define NN_H2 %d\n#define NN_IN %d\n#define NN_BUCKETS %d\n" % (H1, H2, IN, NB))
        f.write("#define NN_SH2 %d\n#define NN_SCALE %.10ff\n" % (sh2, NN_SCALE))
        f.write("#define NN_TWO_PERSP 1\n\n")
        f.write(emit("nn_w1", "signed char", w1) + "\n")
        f.write(emit("nn_b1", "int", b1) + "\n")
        f.write(emit("nn_w2_16", "short", w2) + "\n")
        f.write(emit("nn_b2", "int", b2) + "\n")
        f.write(emit("nn_w3", "signed char", w3) + "\n")
        f.write("static const int nn_b3 = %d;\n" % b3)
    print("wrote src/nnue_weights_v2.h")

main()
