import chess, chess.engine, sys, json, statistics
A=sys.argv[1].split(); B=sys.argv[2].split(); NODES=int(sys.argv[3]); MAXPLY=int(sys.argv[4]); OUT=sys.argv[5]
OPENINGS=["rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
 "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3",
 "rnbqkb1r/ppp2ppp/3p1n2/4p3/3PP3/5N2/PPP2PPP/RNBQKB1R w KQkq - 0 4",
 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 6 5",
 "rnbq1rk1/ppp1bppp/4pn2/3p4/2PP4/2N1PN2/PP3PPP/R1BQKB1R w KQ - 0 6",
 "r2q1rk1/pp1bbppp/2np1n2/2p1p3/2P1P3/2NP1N2/PPB2PPP/R1BQ1RK1 w - - 0 8",
 "rnbqkb1r/1p2pppp/p2p1n2/8/3NP3/2N5/PPP2PPP/R1BQKB1R w KQkq - 0 6",
 "r3k2r/pppq1ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPPBQPPP/R3K2R w KQkq - 8 8"]
w=l=dr=cap=0; D={"A":[],"B":[]}
for oi,fen in enumerate(OPENINGS):
    for colour in (chess.WHITE, chess.BLACK):
        b=chess.Board(fen)
        ea=chess.engine.SimpleEngine.popen_uci(A); eb=chess.engine.SimpleEngine.popen_uci(B)
        e={chess.WHITE:(ea if colour==chess.WHITE else eb), chess.BLACK:(eb if colour==chess.WHITE else ea)}
        tag={chess.WHITE:("A" if colour==chess.WHITE else "B"), chess.BLACK:("B" if colour==chess.WHITE else "A")}
        plies=0; err=None
        try:
            while not b.is_game_over(claim_draw=False) and plies<MAXPLY:
                r=e[b.turn].analyse(b, chess.engine.Limit(nodes=NODES))
                if "depth" in r: D[tag[b.turn]].append(r["depth"])
                mv=r["pv"][0]
                if mv not in b.legal_moves: err="illegal"; break
                b.push(mv); plies+=1
        except Exception as ex: err=repr(ex)
        ea.quit(); eb.quit()
        res="ERROR" if err else (b.outcome().result() if b.is_game_over(claim_draw=False) else "*")
        side="A" if colour==chess.WHITE else "B"
        if res=="*": cap+=1
        elif res=="1/2-1/2": dr+=1
        elif (res=="1-0" and side=="A") or (res=="0-1" and side=="B"): w+=1
        else: l+=1
        print(oi, side, plies, res, flush=True)
def st(v): return "mean %.2f max %d"%(statistics.mean(v),max(v)) if v else "none"
print("RESULT A_wins %d B_wins %d draws %d capped %d | depth A %s | B %s" % (w,l,dr,cap,st(D["A"]),st(D["B"])))
