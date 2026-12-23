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
import random


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default="/tmp/nnue/data2.jsonl")
    ap.add_argument("--outdir", default="/tmp/nnue")
    ap.add_argument("--val", type=int, default=200000)
    ap.add_argument("--test", type=int, default=200000)
    ap.add_argument("--seed", type=int, default=20261223)
    a = ap.parse_args()

    seen = set()
    games = collections.OrderedDict()
    rows = dup = bad = 0
    for line in open(a.data):
        parts = line.rstrip("\n").split("\t")
        if len(parts) != 3:
            bad += 1
            continue
        gid, fen, cp = parts
        key = " ".join(fen.split()[:4])
        rows += 1
        if key in seen:
            dup += 1
            continue
        seen.add(key)
        games.setdefault(gid, []).append((fen, cp))

    uniq = sum(len(v) for v in games.values())
    gids = list(games)
    random.Random(a.seed).shuffle(gids)

    test, val, train = [], [], []
    gtest, gval, gtrain = [], [], []
    for gid in gids:
        if len(test) < a.test:
            test.extend(games[gid])
            gtest.append(gid)
        elif len(val) < a.val:
            val.extend(games[gid])
            gval.append(gid)
        else:
            train.extend(games[gid])
            gtrain.append(gid)

    for name, part in (("train", train), ("val", val), ("test", test)):
        path = "%s/%s.txt" % (a.outdir, name)
        with open(path, "w") as f:
            for fen, cp in part:
                f.write("%s\t%s\n" % (fen, cp))
        print("%-5s %7d rows  %s" % (name, len(part), path))

    print("read %d rows, %d duplicate positions dropped, %d malformed lines"
          % (rows, dup, bad))
    print("unique rows %d, games %d, mean rows/game %.1f"
          % (uniq, len(games), uniq / max(1, len(games))))
    print("split fractions train %.4f val %.4f test %.4f"
          % (len(train) / uniq, len(val) / uniq, len(test) / uniq))
    overlap = (set(gtrain) & set(gval)) | (set(gtrain) & set(gtest)) | (set(gval) & set(gtest))
    print("games: train %d val %d test %d, games on more than one side: %d"
          % (len(gtrain), len(gval), len(gtest), len(overlap)))


if __name__ == "__main__":
    main()
