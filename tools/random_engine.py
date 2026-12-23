#!/usr/bin/env python3
"""A UCI engine that plays random legal moves. It exists only for the
known-answer test: against a real engine it should lose essentially every game,
which makes the correct answer to the SPRT obvious without any computation."""
import os
import random
import sys
import chess

def main():
    board = chess.Board()
    rnd = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
    for line in sys.stdin:
        line = line.strip()
        if line == "uci":
            print("id name random", flush=True)
            # advertise the same option set as the real engine, so the harness can
            # configure both sides identically without special-casing this one
            print("option name Hash type spin default 16 min 1 max 512", flush=True)
            print("option name Threads type spin default 1 min 1 max 1", flush=True)
            print("option name SearchType type combo default alpha-beta var alpha-beta var mcts", flush=True)
            print("option name Eval type combo default handcrafted var handcrafted var nnue", flush=True)
            print("option name MultiPV type spin default 1 min 1 max 8", flush=True)
            print("option name OwnBook type check default true", flush=True)
            print("option name BookFile type string default ", flush=True)
            print("uciok", flush=True)
        elif line == "isready":
            print("readyok", flush=True)
        elif line.startswith("position"):
            if os.environ.get("RAND_DEBUG"):
                with open("/tmp/rand_dbg.log", "a") as f:
                    f.write("POS %s\n" % line)
            parts = line.split()
            if "startpos" in parts:
                board = chess.Board()
                if "moves" in parts:
                    for m in parts[parts.index("moves") + 1:]:
                        board.push_uci(m)
            elif "fen" in parts:
                i = parts.index("fen") + 1
                j = parts.index("moves") if "moves" in parts else len(parts)
                board = chess.Board(" ".join(parts[i:j]))
                if "moves" in parts:
                    for m in parts[parts.index("moves") + 1:]:
                        board.push_uci(m)
        elif line.startswith("go"):
            if os.environ.get("RAND_DEBUG"):
                with open("/tmp/rand_dbg.log", "a") as f:
                    f.write("%s\n" % line)
            moves = list(board.legal_moves)
            mv = rnd.choice(moves) if moves else None
            # the harness reads the move from the reported pv, not from bestmove,
            # so the pv has to be there for this engine to be playable at all
            if mv is not None:
                print("info depth 1 score cp 0 pv %s" % mv.uci(), flush=True)
            print("bestmove %s" % (mv.uci() if mv else "0000"), flush=True)
        elif line == "quit":
            break

main()
