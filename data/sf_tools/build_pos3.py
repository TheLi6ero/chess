import os
POS2="/tmp/sf_pos2.txt"; LAB2="/tmp/sf_lab2.txt"; OUT="/tmp/sf_pos3.txt"
SF_LAB="/home/sandbox/chess-engine/data/sf_labels.txt"
def key(fen): 
    p=fen.split()
    return " ".join(p[:4])
labelled=set()
for path in (SF_LAB, LAB2):
    for line in open(path):
        t=line.split()
        if len(t)>=4: labelled.add(" ".join(t[:4]))
print("labelled keys", len(labelled), flush=True)
done=sum(1 for _ in open(LAB2))
lines=[l.rstrip("\n") for l in open(POS2)]
print("pos2 lines", len(lines), "done", done, flush=True)
head=lines[:done]; rest=lines[done:]
queued=set()
for l in lines:
    queued.add(key(l))
reuse=[]; skipped=0
SRC=["/home/sandbox/chess-engine/data/selfplay.txt",
     "/home/sandbox/chess-engine/data/q_labels.txt",
     "/home/sandbox/chess-engine/data/deep_labels.txt",
     "/home/sandbox/chess-engine/data/rl_state/data.txt",
     "/tmp/games1000.txt","/tmp/all.txt","/tmp/data_a.txt","/tmp/data_b.txt",
     "/tmp/d2a.txt","/tmp/d2b.txt","/tmp/d2c.txt","/tmp/d2d.txt"]
for path in SRC:
    if not os.path.exists(path): continue
    n=0; added=0
    for line in open(path):
        t=line.split()
        if len(t)<6: continue
        n+=1
        fen=" ".join(t[:6]); k=" ".join(t[:4])
        if k in labelled or k in queued: continue
        queued.add(k); reuse.append(fen); added+=1
    print(path, "lines", n, "added", added, flush=True)
print("reuse total", len(reuse), flush=True)
with open(OUT,"w") as f:
    f.write("\n".join(head)+"\n")
    f.write("\n".join(reuse)+"\n")
    f.write("\n".join(rest)+"\n")
# keys file: union of pos2 keys and reuse keys, in pos3 order
with open(OUT+".keys","w") as kf:
    for l in head: kf.write(key(l)+"\n")
    for fen in reuse: kf.write(key(fen)+"\n")
    for l in rest: kf.write(key(l)+"\n")
print("pos3 lines", len(head)+len(reuse)+len(rest), flush=True)
