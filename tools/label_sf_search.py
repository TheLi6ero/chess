#!/usr/bin/env python3
"""Relabel positions with Stockfish's search evaluation at a fixed depth.

Teacher: Stockfish search, `go depth N`, score cp from the last info line before
bestmove. UCI reports that score from the side to move, so it is negated for
black to give the white-relative centipawns the data files use (train_nnue.c
flips to side-to-move relative itself). Clipped to +-3000 cp, the range of the
existing labels.

Resumable: the output file is counted on start and that many source rows skipped.
"""
import argparse, subprocess, sys, time

SF = '/tmp/sf/stockfish/stockfish-linux-x86-64-universal'
SF_MD5 = 'bf0d994cd40282eb56308d334cbfcdd9'
CLIP_CP = 3000.0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--in', dest='inp', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--depth', type=int, required=True)
    ap.add_argument('--stride', type=int, default=1)
    ap.add_argument('--progress', type=int, default=50000)
    ap.add_argument('--shard-n', type=int, default=1, help='split the input into this many shards')
    ap.add_argument('--shard-i', type=int, default=0, help='which shard this process takes')
    a = ap.parse_args()

    done = 0
    try:
        with open(a.out) as f:
            for _ in f:
                done += 1
    except FileNotFoundError:
        pass

    p = subprocess.Popen([SF], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         stderr=subprocess.DEVNULL, text=True, bufsize=1)
    p.stdin.write("uci\n"); p.stdin.flush()
    while True:
        l = p.stdout.readline()
        if not l:
            sys.exit("stockfish exited during handshake")
        if l.startswith('uciok'):
            break

    t0 = time.time()
    written = skipped = 0
    with open(a.inp) as src, open(a.out, 'a') as out:
        for idx, line in enumerate(src):
            if a.stride > 1 and idx % a.stride:
                continue
            if a.shard_n > 1 and (idx // a.stride) % a.shard_n != a.shard_i:
                continue
            if idx // a.stride < done:
                skipped += 1
                continue
            parts = line.rstrip('\n').split('\t')
            if len(parts) < 2:
                continue
            fen = parts[0]
            side = fen.split()[1]
            p.stdin.write("position fen %s\ngo depth %d\n" % (fen, a.depth)); p.stdin.flush()
            last = None
            while True:
                l = p.stdout.readline()
                if not l:
                    sys.exit("stockfish exited at row %d" % idx)
                if l.startswith('info') and ' score cp ' in l:
                    last = l
                if l.startswith('bestmove'):
                    break
            cp = 0.0
            if last:
                t = last.split()
                cp = float(t[t.index('cp') + 1])
            if side == 'b':
                cp = -cp
            if cp > CLIP_CP:
                cp = CLIP_CP
            if cp < -CLIP_CP:
                cp = -CLIP_CP
            out.write("%s\t%d\n" % (fen, int(round(cp))))
            written += 1
            if a.progress and written % a.progress == 0:
                el = time.time() - t0
                print("labelled %d (%.1f pos/s, %.1f min elapsed)" % (written, written / el, el / 60), flush=True)
    p.stdin.write("quit\n"); p.stdin.flush()
    el = time.time() - t0
    print("done: wrote %d skipped %d in %.1f min (%.1f pos/s)" % (written, skipped, el / 60, written / max(el, 1e-9)), flush=True)


if __name__ == '__main__':
    main()
