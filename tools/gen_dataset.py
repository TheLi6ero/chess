#!/usr/bin/env python3
"""Generate training positions and label them with Stockfish's static eval.

Positions come from self-play at a fixed node budget, starting from lines in the
opening book, so the distribution is the kind of position the engine will
actually meet. Each position is labelled with Stockfish's static evaluation
(the `eval` command's final evaluation), which is a much stronger signal per
position than a game outcome.

Resumable: the output file is appended to and the run stops when the target line
count is reached, so a killed run loses at most the current game.
"""
import argparse, random, subprocess, sys, os
import chess

SF = "/tmp/sf/stockfish/stockfish-linux-x86-64-universal"
ENG = "/tmp/eval/lmr_book"          # the current classical build, for self-play
BOOK = "/tmp/book/book.txt"

def spawn(binary):
    p = subprocess.Popen([binary], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         text=True, bufsize=1)
    p.stdin.write("uci\n"); p.stdin.flush()
    while True:
        if p.stdout.readline().startswith("uciok"): break
    return p

def sf_static(p, fen):
    p.stdin.write("position fen %s\neval\n" % fen); p.stdin.flush()
    while True:
        l = p.stdout.readline()
        if not l: return None
        if "Final evaluation" in l:
            # the line reads like: Final evaluation  +0.31 (white side to move)
            # in pawns, so scale to centipawns
            t = l.split()
            try:
                i = t.index("evaluation")
            except ValueError:
                return None
            tok = t[i + 1] if i + 1 < len(t) else ""
            if tok.lower().startswith("mate") or "mate" in tok.lower():
                return None
            try:
                v = float(tok) * 100.0
            except ValueError:
                return None
            # clip at 3000 cp; mate scores are dropped by the token check above
            if v > 3000: v = 3000
            if v < -3000: v = -3000
            return int(v)

def pos_key(fen):
    """A position is the first four FEN fields: the counters do not change it."""
    return " ".join(fen.split()[:4])

def opening_move(b, sf, rnd):
    """Random pick among the three best of a sample of legal moves, scored by
    Stockfish's static eval from the mover's point of view."""
    moves = list(b.legal_moves)
    if len(moves) <= 1:
        return moves[0] if moves else None
    if len(moves) > 8:
        moves = rnd.sample(moves, 8)
    scored = []
    for mv in moves:
        b.push(mv)
        v = sf_static(sf, b.fen())
        b.pop()
        if v is None:
            continue
        rel = v if b.turn == chess.WHITE else -v
        scored.append((rel, mv))
    if not scored:
        return rnd.choice(moves)
    scored.sort(key=lambda x: -x[0])
    return rnd.choice(scored[:3])[1]

def eng_move(p, fen, nodes):
    p.stdin.write("position fen %s\ngo nodes %d\n" % (fen, nodes)); p.stdin.flush()
    while True:
        l = p.stdout.readline()
        if not l: return None
        if l.startswith("bestmove"):
            m = l.split()[1]
            return None if m in ("0000", "(none)") else m

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="/tmp/nnue/data.jsonl")
    ap.add_argument("--target", type=int, default=2000000)
    ap.add_argument("--nodes", type=int, default=1000)
    ap.add_argument("--maxply", type=int, default=160)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--time-budget", type=float, default=1e9, help="seconds")
    ap.add_argument("--unique-target", type=int, default=0,
                    help="stop once this many distinct positions are in the file")
    ap.add_argument("--open-plies", type=str, default="8,12",
                    help="randomise this many opening plies, min,max")
    a = ap.parse_args()
    import time
    t0 = time.time()

    done = 0
    game0 = 0
    seen = set()
    if os.path.exists(a.out):
        with open(a.out) as f:
            for line in f:
                done += 1
                parts = line.split("\t")
                if len(parts) > 2:
                    try: game0 = max(game0, int(parts[0]))
                    except ValueError: pass
                if len(parts) > 1:
                    seen.add(pos_key(parts[1]))
    if done >= a.target or (a.unique_target and len(seen) >= a.unique_target):
        print("already at %d rows, %d unique" % (done, len(seen))); return
    pmin, pmax = (int(x) for x in a.open_plies.split(","))

    lines = [l.strip() for l in open(BOOK) if l.strip()]
    # Self-play at a fixed node budget is deterministic, so the same opening
    # produces the same game every time. Drawing openings at random therefore
    # repeated whole games: 4808 games from 3198 openings, one opening played
    # 498 times, and 42 percent of all rows were duplicate positions. Openings
    # already used are recorded and skipped, and the node budget is jittered a
    # little per game, so the marginal rows are new positions.
    used_path = a.out + ".openings"
    used = set()
    if os.path.exists(used_path):
        used = {l.strip() for l in open(used_path) if l.strip()}
    rnd = random.Random(a.seed + done)
    sf = spawn(SF); eng = spawn(ENG)
    out = open(a.out, "a")
    games = 0
    while done < a.target and time.time() - t0 < a.time_budget:
        if a.unique_target and len(seen) >= a.unique_target:
            break
        gid = game0 + games + 1
        # start from an unused book position, or the start position
        fen = None
        if rnd.random() < 0.9 and lines:
            for _ in range(200):
                cand = rnd.choice(lines).split("|")[0].strip()
                if cand not in used:
                    fen = cand
                    break
        b = chess.Board(fen) if fen else chess.Board()
        if fen:
            used.add(fen)
            with open(used_path, "a") as uf:
                uf.write(fen + "\n")
        if not b.is_valid(): continue
        games += 1
        # Openings are generated, not looked up. A fixed book of 6837 openings
        # ran out and the duplicates came back, so for the first 8 to 12 plies
        # the mover picks at random among the three best of a sample of legal
        # moves scored by Stockfish's static eval. The number of distinct
        # openings this can produce is effectively unbounded, and every opening
        # played is a position the book does not contain.
        open_plies = rnd.randint(pmin, pmax)
        for ply in range(a.maxply):
            if b.is_game_over(claim_draw=True): break
            if ply < open_plies:
                mv = opening_move(b, sf, rnd)
                if mv is None: break
                b.push(mv)
            else:
                mv = eng_move(eng, b.fen(), a.nodes + rnd.randint(-200, 200))
                if mv is None: break
                try:
                    b.push(chess.Move.from_uci(mv))
                except Exception:
                    break
            if b.is_game_over(claim_draw=True): break
            v = sf_static(sf, b.fen())
            key = pos_key(b.fen())
            if v is not None and key not in seen:
                # game id first, so the split can be made by game rather than by
                # position: positions from one game are correlated and a random
                # position split leaks them across train and validation
                out.write("%d\t%s\t%d\n" % (gid, b.fen(), v))
                seen.add(key)
                done += 1
                if done >= a.target or (a.unique_target and len(seen) >= a.unique_target):
                    break
        out.flush()
    out.close()
    sf.stdin.write("quit\n"); sf.stdin.flush(); sf.stdin.close()
    eng.stdin.write("quit\n"); eng.stdin.flush(); eng.stdin.close()
    print("games %d, rows %d, unique %d, elapsed %.1f s" % (games, done, len(seen), time.time() - t0))

if __name__ == "__main__":
    main()
