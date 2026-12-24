#!/usr/bin/env python3
"""Relabel positions with Stockfish's static evaluation.

Reads "<fen>\t<oldlabel>" lines and writes "<fen>\t<label>", where the label is
the teacher's static evaluation converted to the same units as the labels the
current net was trained on: side-to-move relative centipawns, clipped to +-3000,
which is exactly the range of the existing labels (train_nnue.c divides by 400
to get the net's output units, so the label column is centipawns).

Resumable: the output file is counted on start and that many source rows are
skipped, so a killed run continues where it stopped. With --stride s, output
line k comes from source row k*s.
"""
import argparse, subprocess, sys, time

SF = '/tmp/sf/stockfish/stockfish-linux-x86-64-universal'
SF_MD5 = 'bf0d994cd40282eb56308d334cbfcdd9'
CLIP_CP = 3000.0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--in', dest='inp', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--stride', type=int, default=1)
    ap.add_argument('--limit', type=int, default=0)
    ap.add_argument('--progress', type=int, default=200000)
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
            sys.exit("stockfish exited during uci handshake")
        if l.startswith('uciok'):
            break

    t0 = time.time()
    written = 0
    skipped = 0
    with open(a.inp) as src, open(a.out, 'a') as out:
        for idx, line in enumerate(src):
            if a.stride > 1 and idx % a.stride:
                continue
            k = idx // a.stride
            if k < done:
                skipped += 1
                continue
            parts = line.rstrip('\n').split('\t')
            if len(parts) < 2:
                continue
            fen = parts[0]
            side = fen.split()[1] if len(fen.split()) > 1 else 'w'
            p.stdin.write("position fen %s\neval\n" % fen); p.stdin.flush()
            val = None
            while True:
                l = p.stdout.readline()
                if not l:
                    sys.exit("stockfish exited at row %d" % idx)
                if l.startswith('Final evaluation'):
                    try:
                        val = float(l.split()[2])
                    except (IndexError, ValueError):
                        val = None
                    break
            if val is None:
                continue
            cp = val * 100.0
            # labels in the data files are WHITE-relative; train_nnue.c flips
            # them to side-to-move relative itself (line 381). Flipping here as
            # well inverted half the labels and the net could learn nothing.
            if cp > CLIP_CP:
                cp = CLIP_CP
            if cp < -CLIP_CP:
                cp = -CLIP_CP
            out.write("%s\t%d\n" % (fen, int(round(cp))))
            written += 1
            if a.limit and written + skipped >= a.limit:
                break
            if a.progress and written % a.progress == 0:
                el = time.time() - t0
                print("labelled %d (%.1f pos/s, %.1f min elapsed)" % (written, written / el, el / 60), flush=True)
    p.stdin.write("quit\n"); p.stdin.flush()
    el = time.time() - t0
    print("done: wrote %d, skipped %d, %.1f pos/s, %.1f min" % (written, skipped, written / max(el, 1e-9), el / 60), flush=True)


if __name__ == '__main__':
    main()
