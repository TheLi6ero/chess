import chess, chess.engine, sys
ENG="/home/sandbox/chess-engine/engine"; RL="/home/sandbox/chess-engine/engine_rl"
CLOCK=float(sys.argv[1]); CAP=int(sys.argv[2]); LO=int(sys.argv[3]); HI=int(sys.argv[4])
OPENINGS=["rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 6 5",
 "r2q1rk1/pp1bbppp/2np1n2/2p1p3/2P1P3/2NP1N2/PPB2PPP/R1BQ1RK1 w - - 0 8",
 "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"]
w=l=dr=cap=0
for oi,fen in list(enumerate(OPENINGS))[LO:HI]:
    for colour in (chess.WHITE, chess.BLACK):
        b=chess.Board(fen); hc=chess.engine.SimpleEngine.popen_uci(ENG); nn=chess.engine.SimpleEngine.popen_uci(RL)
        e={chess.WHITE:(hc if colour==chess.WHITE else nn), chess.BLACK:(nn if colour==chess.WHITE else hc)}
        plies=0
        while not b.is_game_over(claim_draw=False) and plies<CAP:
            r=e[b.turn].analyse(b, chess.engine.Limit(time=CLOCK)); mv=r["pv"][0]
            if mv not in b.legal_moves: break
            b.push(mv); plies+=1
        hc.quit(); nn.quit()
        res=b.outcome().result() if b.is_game_over(claim_draw=False) else "*"
        side="hc" if colour==chess.WHITE else "nn"
        if res=="*": cap+=1
        elif res=="1/2-1/2": dr+=1
        elif (res=="1-0" and side=="hc") or (res=="0-1" and side=="nn"): w+=1
        else: l+=1
        print(oi, side, plies, res, flush=True)
print("DEEP hc %d nn %d draws %d capped %d" % (w,l,dr,cap))
