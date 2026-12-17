import chess, chess.engine, sys
SF="/tmp/sf/stockfish/stockfish-linux-x86-64-universal"; OURS="/home/sandbox/chess-engine/engine"
SKILL=int(sys.argv[1]); LO=int(sys.argv[2]); HI=int(sys.argv[3]); CLOCK=float(sys.argv[4]); CAP=int(sys.argv[5])
OPENINGS=["rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
 "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3",
 "rnbqkb1r/ppp2ppp/3p1n2/4p3/3PP3/5N2/PPP2PPP/RNBQKB1R w KQkq - 0 4",
 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 6 5",
 "rnbq1rk1/ppp1bppp/4pn2/3p4/2PP4/2N1PN2/PP3PPP/R1BQKB1R w KQ - 0 6",
 "r2q1rk1/pp1bbppp/2np1n2/2p1p3/2P1P3/2NP1N2/PPB2PPP/R1BQ1RK1 w - - 0 8",
 "rnbqkb1r/1p2pppp/p2p1n2/8/3NP3/2N5/PPP2PPP/R1BQKB1R w KQkq - 0 6",
 "r3k2r/pppq1ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPPBQPPP/R3K2R w KQkq - 8 8",
 "rnbqkbnr/pp1ppppp/8/2p5/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 2",
 "r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4"]
w=l=dr=cap=0
for oi,fen in list(enumerate(OPENINGS))[LO:HI]:
    for colour in (chess.WHITE, chess.BLACK):
        b=chess.Board(fen)
        ours=chess.engine.SimpleEngine.popen_uci(OURS)
        sf=chess.engine.SimpleEngine.popen_uci(SF)
        sf.configure({"UCI_LimitStrength":True,"Skill Level":SKILL,"Threads":1,"Hash":16})
        e={chess.WHITE:(ours if colour==chess.WHITE else sf), chess.BLACK:(sf if colour==chess.WHITE else ours)}
        plies=0
        while not b.is_game_over(claim_draw=False) and plies<CAP:
            r=e[b.turn].analyse(b, chess.engine.Limit(time=CLOCK)); mv=r["pv"][0]
            if mv not in b.legal_moves: break
            b.push(mv); plies+=1
        ours.quit(); sf.quit()
        res=b.outcome().result() if b.is_game_over(claim_draw=False) else "*"
        side="ours" if colour==chess.WHITE else "sf"
        if res=="*": cap+=1
        elif res=="1/2-1/2": dr+=1
        elif (res=="1-0" and side=="ours") or (res=="0-1" and side=="sf"): w+=1
        else: l+=1
        print(oi, side, plies, res, flush=True)
print("CURRICULUM skill %d: ours %d wins, sf %d wins, draws %d, capped %d" % (SKILL,w,l,dr,cap))
