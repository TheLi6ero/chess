import chess, chess.engine, sys, json, os, statistics, time
OUR=sys.argv[1].split(); SKILL=int(sys.argv[2]); TM=float(sys.argv[3]); MAXPLY=int(sys.argv[4]); OUT=sys.argv[5]; NOPEN=int(sys.argv[6]) if len(sys.argv)>6 else 8
SF="/tmp/sf/stockfish/stockfish-linux-x86-64-universal"
OPENINGS=["rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
 "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3",
 "rnbqkb1r/ppp2ppp/3p1n2/4p3/3PP3/5N2/PPP2PPP/RNBQKB1R w KQkq - 0 4",
 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 6 5",
 "rnbq1rk1/ppp1bppp/4pn2/3p4/2PP4/2N1PN2/PP3PPP/R1BQKB1R w KQ - 0 6",
 "r2q1rk1/pp1bbppp/2np1n2/2p1p3/2P1P3/2NP1N2/PPB2PPP/R1BQ1RK1 w - - 0 8",
 "rnbqkb1r/1p2pppp/p2p1n2/8/3NP3/2N5/PPP2PPP/R1BQKB1R w KQkq - 0 6",
 "r3k2r/pppq1ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPPBQPPP/R3K2R w KQkq - 8 8"]
done=set()
if os.path.exists(OUT):
    for l in open(OUT):
        try:
            d=json.loads(l); done.add((d["oi"],d["our_colour"]))
        except Exception: pass
print("resuming, already done:", sorted(done), flush=True)
def mat(b):
    v=0
    for sq in chess.SQUARES:
        p=b.piece_at(sq)
        if p is None: continue
        val={1:1,2:3,3:3,4:5,5:9,6:0}[p.piece_type]
        v += val if p.color==chess.WHITE else -val
    return v
for oi,fen in enumerate(OPENINGS[:NOPEN]):
    for colour in ("white","black"):
        if (oi,colour) in done: continue
        b=chess.Board(fen)
        ours=chess.engine.SimpleEngine.popen_uci(OUR)
        sf=chess.engine.SimpleEngine.popen_uci(SF)
        if SKILL < 0:
            sf.configure({"UCI_LimitStrength":False,"Skill Level":20,"Threads":1,"Hash":16})
        else:
            sf.configure({"UCI_LimitStrength":True,"Skill Level":SKILL,"Threads":1,"Hash":16})
        eng={chess.WHITE: ours if colour=="white" else sf, chess.BLACK: sf if colour=="white" else ours}
        depths=[]; plies=0; err=None; traj=[]
        t0=time.time()
        try:
            while not b.is_game_over(claim_draw=False) and plies<MAXPLY:
                r=eng[b.turn].analyse(b, chess.engine.Limit(time=TM))
                if eng[b.turn] is ours and "depth" in r: depths.append(r["depth"])
                mv=r["pv"][0] if r.get("pv") else r.get("move")
                if mv is None or mv not in b.legal_moves: err="illegal"; break
                b.push(mv); plies+=1
                if plies%10==0: traj.append([plies, mat(b)])
        except Exception as ex: err=repr(ex)
        ours.quit(); sf.quit()
        over=b.is_game_over(claim_draw=False)
        res=b.outcome().result() if over else "*"
        rec={"oi":oi,"our_colour":colour,"plies":plies,"result":res,"capped":(not over),
             "our_mean_depth":(statistics.mean(depths) if depths else None),
             "our_max_depth":(max(depths) if depths else None),
             "final_material_white_minus_black":mat(b),"final_fen":b.fen(),"traj":traj,
             "err":err,"sec":round(time.time()-t0,1)}
        with open(OUT,"a") as f: f.write(json.dumps(rec)+"\n")
        print(oi, colour, plies, res, "cap" if not over else "", "depth %.1f"%(rec["our_mean_depth"] or 0), flush=True)
print("done", flush=True)
