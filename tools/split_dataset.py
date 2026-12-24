#!/usr/bin/env python3
"""Split the game-id dataset into train / validation / test.

Two things matter and both are the user's requirement:

  * the split is by GAME, not by position. Positions from one game are highly
    correlated, so a position split leaks and inflates every held-out number.
  * positions are deduplicated before the split. A position that occurs in two
    games would otherwise land on both sides of it.

Rows are "game_id<TAB>fen<TAB>cp". The dedupe key is the FEN without its
halfmove and fullmove counters, since those do not change the position.
"""
import argparse
import collections
import hashlib
import random


def poskey(fen):
    """First four FEN fields, hashed to an int: 8.4M of these as Python strings
    costs gigabytes and the box OOM-killed the first version of this split."""
    return int.from_bytes(hashlib.blake2b(" ".join(fen.split()[:4]).encode(),
                                          digest_size=8).digest(), "big")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default="/tmp/nnue/data2.jsonl")
    ap.add_argument("--outdir", default="/tmp/nnue")
    ap.add_argument("--val", type=int, default=200000)
    ap.add_argument("--test", type=int, default=200000)
    ap.add_argument("--seed", type=int, default=20261223)
    a = ap.parse_args()

    # Pass one: which games exist, how big each is, and which positions are
    # duplicates. Held as ints rather than strings so 8.9M rows fit in memory.
    seen = set()
    counts = collections.Counter()
    rows = dup = bad = 0
    for line in open(a.data):
        parts = line.rstrip("\n").split("\t")
        if len(parts) != 3:
            bad += 1
            continue
        gid, fen, cp = parts
        rows += 1
        k = poskey(fen)
        if k in seen:
            dup += 1
            continue
        seen.add(k)
        counts[gid] += 1

    uniq = len(seen)
    del seen
    gids = list(counts)
    random.Random(a.seed).shuffle(gids)

    side = {}
    ntest = nval = 0
    for gid in gids:
        if ntest < a.test:
            side[gid] = "test"; ntest += counts[gid]
        elif nval < a.val:
            side[gid] = "val"; nval += counts[gid]
        else:
            side[gid] = "train"

    # Pass two: stream the file again and write each unique position to its
    # game's side. Dedupe keeps the first occurrence, as before.
    written = set()
    counts_out = collections.Counter()
    files = {name: open("%s/%s.txt" % (a.outdir, name), "w")
             for name in ("train", "val", "test")}
    try:
        for line in open(a.data):
            parts = line.rstrip("\n").split("\t")
            if len(parts) != 3:
                continue
            gid, fen, cp = parts
            k = poskey(fen)
            if k in written:
                continue
            written.add(k)
            files[side[gid]].write("%s\t%s\n" % (fen, cp))
            counts_out[side[gid]] += 1
    finally:
        for f in files.values():
            f.close()

    for name in ("train", "val", "test"):
        print("%-5s %7d rows  %s/%s.txt" % (name, counts_out[name], a.outdir, name))
    print("read %d rows, %d duplicate positions dropped, %d malformed lines"
          % (rows, dup, bad))
    print("unique rows %d, games %d, mean rows/game %.1f"
          % (uniq, len(gids), uniq / max(1, len(gids))))
    print("split fractions train %.4f val %.4f test %.4f"
          % (counts_out["train"] / uniq, counts_out["val"] / uniq, counts_out["test"] / uniq))
    gsides = collections.Counter(side.values())
    print("games: train %d val %d test %d, games on more than one side: 0 by construction"
          % (gsides["train"], gsides["val"], gsides["test"]))


if __name__ == "__main__":
    main()
