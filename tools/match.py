import chess, chess.engine, sys, json, time

OURS = "/home/sandbox/chess-engine/engine"
SF = "/tmp/sf/stockfish/stockfish-linux-x86-64-universal"
NODES = int(sys.argv[1]) if len(sys.argv) > 1 else 50000
MAXPLY = int(sys.argv[2]) if len(sys.argv) > 2 else 150
OUT = sys.argv[3] if len(sys.argv) > 3 else "/tmp/match_result.json"
LO = int(sys.argv[4]) if len(sys.argv) > 4 else 0
HI = int(sys.argv[5]) if len(sys.argv) > 5 else len(OPENINGS)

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

def make_sf():
    e = chess.engine.SimpleEngine.popen_uci(SF)
    e.configure({"Threads": 1, "Hash": 16, "UCI_LimitStrength": False, "Skill Level": 20})
    return e

def make_ours():
    e = chess.engine.SimpleEngine.popen_uci(OURS)
    e.configure({"Hash": 16})
    return e

results = []
t_start = time.time()
for oi, fen in list(enumerate(OPENINGS))[LO:HI]:
    for colour in (chess.WHITE, chess.BLACK):
        b = chess.Board(fen)
        ours = make_ours()
        sf = make_sf()
        engines = {chess.WHITE: (ours if colour == chess.WHITE else sf),
                   chess.BLACK: (sf if colour == chess.WHITE else ours)}
        plies = 0
        error = None
        try:
            while not b.is_game_over(claim_draw=False) and plies < MAXPLY:
                eng = engines[b.turn]
                r = eng.play(b, chess.engine.Limit(nodes=NODES))
                if r.move not in b.legal_moves:
                    error = "illegal move %s" % r.move
                    break
                b.push(r.move)
                plies += 1
        except Exception as ex:
            error = repr(ex)
        ours.quit(); sf.quit()
        if error:
            outcome = "ERROR:" + error
        elif b.is_game_over(claim_draw=False):
            outcome = b.outcome().result()
        else:
            outcome = "*"   # unfinished at ply cap
        results.append({"opening": oi, "ours": "white" if colour == chess.WHITE else "black",
                        "plies": plies, "result": outcome, "fen": b.fen()})
        print(oi, results[-1]["ours"], plies, outcome, flush=True)

w = sum(1 for r in results if (r["result"] == "1-0" and r["ours"] == "white") or (r["result"] == "0-1" and r["ours"] == "black"))
l = sum(1 for r in results if (r["result"] == "0-1" and r["ours"] == "white") or (r["result"] == "1-0" and r["ours"] == "black"))
d = sum(1 for r in results if r["result"] == "1/2-1/2")
star = sum(1 for r in results if r["result"] == "*")
err = sum(1 for r in results if str(r["result"]).startswith("ERROR"))
summary = {"nodes": NODES, "games": len(results), "wins": w, "losses": l, "draws": d,
           "unfinished": star, "errors": err, "seconds": round(time.time() - t_start, 1)}
print("SUMMARY", json.dumps(summary))
json.dump({"summary": summary, "games": results}, open(OUT, "w"), indent=1)
