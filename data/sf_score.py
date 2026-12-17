import subprocess, sys, time, re
SF="/tmp/sf/stockfish/stockfish-linux-x86-64-universal"
NODES=int(sys.argv[1]); OUT=sys.argv[2]; BUDGET=float(sys.argv[3]); SRC=sys.argv[4]; SKIP=int(sys.argv[5]) if len(sys.argv)>5 else 0
fens=[]
for line in open(SRC):
    p=line.rsplit(' ',2)
    if len(p)==3: fens.append(p[0])
try:
    done=sum(1 for _ in open(OUT))
except FileNotFoundError:
    done=0
p=subprocess.Popen([SF],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
def send(c): p.stdin.write(c+"\n"); p.stdin.flush()
send("uci"); 
while True:
    l=p.stdout.readline()
    if l.startswith("uciok"): break
send("setoption name Threads value 1"); send("setoption name Hash value 16")
send("setoption name UCI_LimitStrength value false")
send("isready")
while True:
    l=p.stdout.readline()
    if l.startswith("readyok"): break
out=open(OUT,"a"); t0=time.time(); n=0
for fen in fens[done:]:
    if time.time()-t0>BUDGET: break
    send("position fen "+fen)
    send("go nodes %d"%NODES)
    score=None
    while True:
        l=p.stdout.readline()
        if not l: break
        if l.startswith("bestmove"): break
        m=re.search(r"score (cp|mate) (-?\d+)",l)
        if m:
            if m.group(1)=="cp": score=int(m.group(2))
            else:
                v=int(m.group(2)); score=(3000-v*10) if v>0 else (-3000-v*10)
    if score is None: continue
    score=max(-1500,min(1500,score))
    out.write("%s %d\n"%(fen,score)); n+=1
    if n%500==0: out.flush()
out.flush(); out.close(); p.kill()
print("scored %d in %.0fs (%.1f/s) total now %d"%(n,time.time()-t0,n/max(time.time()-t0,1),done+n))
