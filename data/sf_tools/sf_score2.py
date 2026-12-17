import subprocess, sys, time, re
SF="/tmp/sf/stockfish/stockfish-linux-x86-64-universal"
NODES=int(sys.argv[1]); OUT=sys.argv[2]; BUDGET=float(sys.argv[3]); SRC=sys.argv[4]
def struct_ok(fen):
    f=fen.split()
    if len(f) not in (4,6): return False
    ranks=f[0].split('/')
    if len(ranks)!=8: return False
    for r in ranks:
        n=0
        for ch in r:
            if ch.isdigit(): n+=int(ch)
            else: n+=1
        if n!=8: return False
    return True
fens=[]
for line in open(SRC):
    line=line.strip()
    if not line: continue
    f=line.split()
    if len(f)==6: fens.append(line)
    elif len(f)==4: fens.append(line)   # bare FEN without move counters, Stockfish accepts it
    else:
        q=line.rsplit(' ',2)
        if len(q)==3: fens.append(q[0])
try:
    done=sum(1 for _ in open(OUT))
except FileNotFoundError:
    done=0
out=open(OUT,"a"); badf=open("/tmp/bad_fens.txt","a")
def spawn():
    p=subprocess.Popen([SF],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
    p.stdin.write("uci\n"); p.stdin.flush()
    while True:
        l=p.stdout.readline()
        if not l or l.startswith("uciok"): break
    for c in ("setoption name Threads value 1","setoption name Hash value 16",
              "setoption name UCI_LimitStrength value false","isready"):
        p.stdin.write(c+"\n"); p.stdin.flush()
    while True:
        l=p.stdout.readline()
        if not l or l.startswith("readyok"): break
    return p
p=spawn(); t0=time.time(); n=0; restarts=0; skipped=0
for fen in fens[done:]:
    if time.time()-t0>BUDGET: break
    if not struct_ok(fen):
        badf.write(fen+"\n"); out.write("%s 0\n"%fen); skipped+=1; continue
    score=None
    try:
        p.stdin.write("position fen "+fen+"\n"); p.stdin.flush()
        p.stdin.write("go nodes %d\n"%NODES); p.stdin.flush()
        while True:
            l=p.stdout.readline()
            if not l: raise BrokenPipeError("eof")
            if l.startswith("bestmove"): break
            m=re.search(r"score (cp|mate) (-?\d+)",l)
            if m:
                if m.group(1)=="cp": score=int(m.group(2))
                else:
                    v=int(m.group(2)); score=(3000-v*10) if v>0 else (-3000-v*10)
    except (BrokenPipeError, OSError):
        try: p.kill()
        except Exception: pass
        restarts+=1
        badf.write(fen+"\n"); out.write("%s 0\n"%fen); out.flush(); skipped+=1
        p=spawn()
        continue
    if score is None:
        badf.write(fen+"\n"); out.write("%s 0\n"%fen); skipped+=1; continue
    score=max(-1500,min(1500,score))
    out.write("%s %d\n"%(fen,score)); n+=1
    if n%500==0: out.flush()
out.flush(); out.close(); badf.close()
try: p.kill()
except Exception: pass
print("scored %d in %.0fs (%.1f/s) total now %d restarts %d skipped %d"%(n,time.time()-t0,n/max(time.time()-t0,1),done+n,restarts,skipped))
