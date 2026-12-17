import chess, sys
POS="/tmp/sf_pos3.txt"; LAB="/tmp/sf_lab2.txt"
done=sum(1 for _ in open(LAB))
lines=[l.rstrip("\n") for l in open(POS)]
print("pos3", len(lines), "labelled", done, flush=True)
head=lines[:done]; tail=lines[done:]
b=chess.Board(); keep=[]; bad=[]
for l in tail:
    f=l.split()
    ok=False
    if len(f)==6:
        try:
            b.set_fen(l)
            ok=b.is_valid()
        except Exception:
            ok=False
    if ok: keep.append(l)
    else: bad.append(l)
print("tail", len(tail), "kept", len(keep), "dropped", len(bad), flush=True)
for x in bad[:5]: print("BAD:", x[:100])
with open(POS,"w") as fo:
    fo.write("\n".join(head+keep)+"\n")
with open(POS+".keys","w") as kf:
    for l in head+keep: kf.write(" ".join(l.split()[:4])+"\n")
with open("/tmp/bad_fens.txt","w") as bf:
    for x in bad: bf.write(x+"\n")
print("new pos3", len(head)+len(keep), flush=True)
