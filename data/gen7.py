import chess, chess.engine, random, sys, time, os
ENGINE = "/home/sandbox/chess-engine/engine"
NGAMES = int(sys.argv[1]); NODES = int(sys.argv[2]); OUT = sys.argv[3]; SEED = int(sys.argv[4])
BUDGET = float(sys.argv[5]) if len(sys.argv) > 5 else 1e9
random.seed(SEED)
BOOK = [
 "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6","e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 c2c3 g8f6",
 "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6","e2e4 e7e6 d2d4 d7d5 b1c3 g8f6 e4e5 f6d7",
 "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 c8f5","d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7",
 "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6","d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 e2e3 e8g8",
 "c2c4 e7e5 b1c3 g8f6 g2g3 d7d5 c4d5 f6d5","d2d4 d7d5 c1f4 g8f6 e2e3 c7c5 c2c3 b8c6",
 "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 e7e6","d2d4 g8f6 c2c4 g7g6 b1c3 d7d5 c4d5 f6d5",
 "e2e4 d7d5 e4d5 d8d5 b1c3 d5a5 d2d4 g8f6","e2e4 g8f6 e4e5 f6d5 d2d4 d7d6 g1f3 d6e5",
 "e2e4 e7e5 b1c3 g8f6 f2f4 d7d5 f4e5 f6e4","e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 g8f6",
 "e2e4 e7e5 g1f3 g8f6 f3e5 d7d6 e5f3 f6e4","d2d4 g8f6 c2c4 c7c5 d4d5 b7b5 c4b5 a7a6",
 "d2d4 g8f6 c2c4 e7e6 g2g3 d7d5 f1g2 f8e7","g1f3 d7d5 c2c4 e7e6 g2g3 g8f6 f1g2 f8e7",
 "d2d4 g8f6 c1g5 e7e6 e2e4 h7h6 g5f6 d8f6","e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g7g6",
 "d2d4 d7d5 e2e4 d5e4 b1c3 g8f6 f2f3 e4f3","e2e4 e7e6 d2d4 d7d5 b1d2 g8f6 e4e5 f6d7",
 "e2e4 e7e5 f2f4 e5f4 g1f3 g7g5 h2h4 g5g4","d2d4 d7d5 c2c4 b8c6 g1f3 c8g4 c4d5 g4f3",
 "e2e4 g7g6 d2d4 f8g7 b1c3 d7d6 c1e3 a7a6","d2d4 f7f5 g2g3 g8f6 f1g2 e7e6 g1f3 f8e7",
 "e2e4 e7e5 g1f3 b8c6 f1b5 g8f6 e1g1 f8c5","d2d4 d7d5 c2c4 e7e5 d4e5 d5c4 d1d8 e8d8",
]
eng = chess.engine.SimpleEngine.popen_uci(ENGINE)
lines = []; seen = set(); dropped = 0; finished = 0
try:
    for line in open(OUT):
        p = line.rsplit(' ', 2)
        if len(p) == 3: seen.add(" ".join(p[0].split()[:4]))
except FileNotFoundError:
    pass
t0 = time.time()
out = open(OUT, "a")
for g in range(NGAMES):
    if time.time() - t0 > BUDGET: break
    b = chess.Board()
    book = random.random() < 0.4
    if book:
        for mv in random.choice(BOOK).split():
            b.push(chess.Move.from_uci(mv))
        for _ in range(random.randint(0, 4)):
            if b.is_game_over(): break
            b.push(random.choice(list(b.legal_moves)))
    else:
        for _ in range(random.randint(4, 8)):
            if b.is_game_over(): break
            b.push(random.choice(list(b.legal_moves)))
    game = []
    ply = 0
    start_ply = 12 if book else 6
    while not b.is_game_over(claim_draw=False) and ply < 160:
        r = eng.analyse(b, chess.engine.Limit(nodes=NODES))
        mv = r["pv"][0] if r.get("pv") else None
        if mv is None or mv not in b.legal_moves: break
        sc = r.get("score")
        cp = None
        if sc is not None:
            try: cp = sc.pov(chess.WHITE).score()
            except Exception: cp = None
        b.push(mv); ply += 1
        if cp is not None and ply >= start_ply:
            game.append((b.fen(), cp))
    if not b.is_game_over(claim_draw=False):
        continue
    finished += 1
    res = b.outcome().result()
    score = 1.0 if res == "1-0" else (0.0 if res == "0-1" else 0.5)
    newlines = []
    for fen, cp in game:
        key = " ".join(fen.split()[:4])
        if key in seen:
            dropped += 1
            continue
        seen.add(key)
        newlines.append("%s %d %.1f" % (fen, cp, score))
    lines.extend(newlines)
    out.write("\n".join(newlines) + "\n"); out.flush()
out.write("\n".join(lines) + "\n"); out.flush()
print("games", NGAMES, "finished", finished, "kept", len(lines), "dropped", dropped, "sec", round(time.time()-t0,1))
eng.quit()
