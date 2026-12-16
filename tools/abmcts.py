import chess, chess.engine, sys, json, time
OURS = "/home/sandbox/chess-engine/engine"
NODES = int(sys.argv[1]); MAXPLY = int(sys.argv[2]); OUT = sys.argv[3]
OPENINGS = [
 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
 "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3",
 "rnbqkb1r/ppp2ppp/3p1n2/4p3/3PP3/5N2/PPP2PPP/RNBQKB1R w KQkq - 0 4",
 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 6 5",
 "rnbq1rk1/ppp1bppp/4pn2/3p4/2PP4/2N1PN2/PP3PPP/R1BQKB1R w KQ - 0 6",
 "r2q1rk1/pp1bbppp/2np1n2/2p1p3/2P1P3/2NP1N2/PPB2PPP/R1BQ1RK1 w - - 0 8",
 "rnbqkb1r/1p2pppp/p2p1n2/8/3NP3/2N5/PPP2PPP/R1BQKB1R w KQkq - 0 6",
 "r3k2r/pppq1ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPPBQPPP/R3K2R w KQkq - 8 8",
]
res = []
t0 = time.time()
for oi, fen in enumerate(OPENINGS):
    for colour in (chess.WHITE, chess.BLACK):
        b = chess.Board(fen)
        ab = chess.engine.SimpleEngine.popen_uci(OURS)
        mc = chess.engine.SimpleEngine.popen_uci([OURS, "mcts"])
        eng = {chess.WHITE: (ab if colour == chess.WHITE else mc), chess.BLACK: (mc if colour == chess.WHITE else ab)}
        plies = 0; err = None
        try:
            while not b.is_game_over(claim_draw=False) and plies < MAXPLY:
                r = eng[b.turn].play(b, chess.engine.Limit(nodes=NODES))
                if r.move not in b.legal_moves: err = "illegal " + str(r.move); break
                b.push(r.move); plies += 1
        except Exception as ex:
            err = repr(ex)
        ab.quit(); mc.quit()
        out = "ERROR:"+err if err else (b.outcome().result() if b.is_game_over(claim_draw=False) else "*")
        res.append({"o": oi, "ab": "white" if colour == chess.WHITE else "black", "plies": plies, "r": out})
        print(oi, res[-1]["ab"], plies, out, flush=True)
w = sum(1 for x in res if (x["r"]=="1-0" and x["ab"]=="white") or (x["r"]=="0-1" and x["ab"]=="black"))
l = sum(1 for x in res if (x["r"]=="0-1" and x["ab"]=="white") or (x["r"]=="1-0" and x["ab"]=="black"))
d = sum(1 for x in res if x["r"]=="1/2-1/2"); u = sum(1 for x in res if x["r"]=="*")
print("SUMMARY ab_wins",w,"mcts_wins",l,"draws",d,"unfinished",u,"sec",round(time.time()-t0,1))
json.dump(res, open(OUT,"w"))
