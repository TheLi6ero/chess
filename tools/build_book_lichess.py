#!/usr/bin/env python3
"""Build the engine's opening book from Lichess's masters explorer.

Source: https://explorer.lichess.ovh/masters - the Lichess masters database,
which contains only games by players rated 2200 or above. Each position's moves
come with the number of games played, and that count is the weight. The book is
therefore a derived work of aggregate statistics, not of the games.

Breadth-first from the start position to --max-ply plies. At each position keep
moves with at least --min-games games, at most --max-moves of them, and recurse.
Output is the engine's own book format, one position per line:

    <fen> | e2e4:12345 d2d4:6789

Every explorer response is cached under --cache, so a killed run resumes without
re-querying and the crawl is deterministic. One request per second, which is the
explorer's stated courtesy limit.
"""
import argparse, hashlib, json, os, sys, time, urllib.parse, urllib.request
import chess

API = 'https://explorer.lichess.ovh/masters'


def fetch(fen, cache, moves=8):
    key = hashlib.sha1(fen.encode()).hexdigest()
    path = os.path.join(cache, key + '.json')
    if os.path.exists(path):
        with open(path) as f:
            return json.load(f)
    url = API + '?' + urllib.parse.urlencode({'fen': fen, 'moves': moves, 'topGames': 0})
    data = None
    for attempt in range(6):
        try:
            req = urllib.request.Request(url, headers={'User-Agent': 'instinct-chess-book/1.0 (book builder)'})
            with urllib.request.urlopen(req, timeout=30) as r:
                body = r.read()
            data = json.loads(body)
            break
        except Exception as e:
            # a rate-limit or error page is not JSON; back off and retry rather
            # than dying with the crawl half done
            sys.stderr.write('retry %d for %s: %r\n' % (attempt + 1, fen[:40], e))
            time.sleep(5 * (attempt + 1))
    if data is None:
        sys.stderr.write('giving up on %s\n' % fen[:60])
        return {'white': 0, 'draws': 0, 'black': 0, 'moves': []}
    with open(path, 'w') as f:
        json.dump(data, f)
    time.sleep(1.5)
    return data


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default='tools/book/lichess_masters_2200_12ply.txt')
    ap.add_argument('--cache', default='/tmp/book_cache')
    ap.add_argument('--max-ply', type=int, default=12)
    ap.add_argument('--min-games', type=int, default=50)
    ap.add_argument('--max-moves', type=int, default=4)
    ap.add_argument('--max-positions', type=int, default=12000)
    ap.add_argument('--progress', type=int, default=200)
    a = ap.parse_args()
    os.makedirs(a.cache, exist_ok=True)

    start = chess.Board()
    queue = [(start, 0)]
    seen = {start.fen()}
    lines = []
    t0 = time.time()
    done = 0
    while queue and len(lines) < a.max_positions:
        board, ply = queue.pop(0)
        fen = board.fen()
        data = fetch(fen, a.cache)
        total = data.get('white', 0) + data.get('draws', 0) + data.get('black', 0)
        if total < a.min_games:
            done += 1
            continue
        picked = []
        for m in data.get('moves', []):
            g = m.get('white', 0) + m.get('draws', 0) + m.get('black', 0)
            if g < a.min_games:
                continue
            picked.append((m['uci'], g))
            if len(picked) >= a.max_moves:
                break
        if not picked:
            done += 1
            continue
        # the engine's own move path sets the en-passant square after every
        # double pawn push, whether or not a capture is legal, so the book's
        # FENs must carry it too or the keys never match a position reached by
        # playing moves. python-chess's default omits it; en_passant='fen' keeps
        # it, which is the engine's convention.
        # the engine encodes castling as the king's target square (e1g1, e1c1),
        # not as king-takes-rook (e1h1, which is what the explorer returns), so
        # the book must be written in the engine's form or those entries never
        # parse and the position silently falls back to a search.
        def _eng(u):
            m = chess.Move.from_uci(u)
            if not board.is_castling(m):
                return u
            to = m.to_square
            if to in (chess.G1, chess.H1):
                tgt = 'g1'
            elif to in (chess.C1, chess.A1):
                tgt = 'c1'
            elif to in (chess.G8, chess.H8):
                tgt = 'g8'
            else:
                tgt = 'c8'
            return chess.square_name(m.from_square) + tgt
        lines.append('%s | %s' % (board.fen(en_passant='fen'),
                                  ' '.join('%s:%d' % (_eng(u), g) for u, g in picked)))
        if ply + 2 <= a.max_ply:
            for uci, _ in picked:
                b2 = board.copy()
                try:
                    b2.push_uci(uci)
                except ValueError:
                    continue
                f2 = b2.fen()
                if f2 not in seen:
                    seen.add(f2)
                    queue.append((b2, ply + 2))
        done += 1
        if a.progress and done % a.progress == 0:
            el = time.time() - t0
            rate = done / el
            print('positions %d  queued %d  lines %d  %.2f pos/s  elapsed %.1f min  eta %.1f min'
                  % (done, len(queue), len(lines), rate, el / 60, (len(queue)) / max(rate, 1e-9) / 60), flush=True)
    with open(a.out, 'w') as f:
        for l in lines:
            f.write(l + '\n')
    el = time.time() - t0
    print('done: %d lines, %d positions visited, %.1f min, %d bytes'
          % (len(lines), done, el / 60, os.path.getsize(a.out)), flush=True)


if __name__ == '__main__':
    main()
