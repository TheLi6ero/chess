#!/usr/bin/env python3
"""One lane, one round: 1,000 games against full-strength Stockfish, then a
two-stage screen over every position our engine moved in.

Stage 1: every one of our positions judged by Stockfish at depth 10; every move
whose evaluation drops more than 150 centipawns for our side is flagged.
Stage 2: the flagged positions are judged again at depth 14; only those that
still show the drop are kept as errors.

Everything a later analysis needs is written per error: game id, ply, move
number, phase, fen, move played, the move depth 10 preferred, both evaluations,
the drop at depth 10 and at depth 14. Nothing needs re-running to aggregate.
"""
import glob, hashlib, json, os, shutil, subprocess, sys, threading, time

IN = os.environ.get('KB_IN', '/kaggle/input')
WORK = os.environ.get('KB_WORK', '/kaggle/working')
TMP = '/tmp/er'
LANE = int(os.environ.get('LANE', '2'))
ROUND = int(os.environ.get('ROUND', '1'))
SLICE_ROUND = int(os.environ.get('SLICE_ROUND', '2'))
NGAMES = int(os.environ.get('NGAMES', '1000'))
MOVETIME = os.environ.get('MOVETIME', '0.1')
WORKERS = int(os.environ.get('WORKERS', '4'))
SCREEN_DEPTH = int(os.environ.get('SCREEN_DEPTH', '12'))
NOTE = os.environ.get('NOTE', 'fresh harvest 2 Jan lane 2: current engine (main c096a61, legality pre-test), screen depth 12, slice round 2 openings (index 3000), the same slice the 26 Dec round 2 lane 2 played')
CONFIRM_DEPTH = 14
THRESH = 150.0


def log(m):
    print('%s %s' % (time.strftime('%H:%M:%S'), m), flush=True)


def find_one(pattern, files=True):
    hits = glob.glob(os.path.join(IN, pattern), recursive=True)
    hits = [h for h in hits if (os.path.isfile(h) if files else os.path.isdir(h))]
    return sorted(hits)[0] if hits else None


def src_stamp(srcdir):
    """The same stamp tools/build_guard.py computes: sha256 over the relative
    path and content of every .c and .h under src/, so the binary can say which
    source it came from and the run can refuse a dataset that carries another.
    Takes the src directory itself, so it does not depend on how the dataset
    happens to be mounted."""
    names = sorted(f for f in os.listdir(srcdir) if f.endswith(('.c', '.h')))
    h = hashlib.sha256()
    for f in names:
        h.update(('src/' + f).encode())
        h.update(b'\0')
        h.update(hashlib.sha256(open(os.path.join(srcdir, f), 'rb').read()).digest())
    return h.hexdigest(), len(names)


def phase_of(board):
    """Opening, middlegame or endgame from material and move count."""
    if board.ply() < 24:
        return 'opening'
    majors = 0
    minors = 0
    for p in board.piece_map().values():
        if p.piece_type in (4, 5):
            majors += 1
        elif p.piece_type in (2, 3):
            minors += 1
    if majors <= 2 and minors <= 2:
        return 'endgame'
    return 'middlegame'


class Pool:
    """A fixed set of Stockfish processes, one per worker, reused across jobs."""

    def __init__(self, path, n):
        import chess.engine
        self.lock = threading.Lock()
        self.free = []
        self.all = []
        for _ in range(n):
            e = chess.engine.SimpleEngine.popen_uci(path)
            e.configure({'Hash': 128, 'Threads': 1, 'Skill Level': 20})
            self.free.append(e)
            self.all.append(e)

    def run(self, fn):
        with self.lock:
            e = self.free.pop()
        try:
            return fn(e)
        finally:
            with self.lock:
                self.free.append(e)

    def close(self):
        for e in self.all:
            try:
                e.quit()
            except Exception:
                pass


def main():
    log('lane %d round %d, nproc %d, movetime %s' % (LANE, ROUND, os.cpu_count(), MOVETIME))
    pkg = find_one('**/chess_pkg.tar.gz')
    pylib = os.path.join(TMP, 'pylib')
    os.makedirs(pylib, exist_ok=True)
    if pkg:
        subprocess.run(['tar', 'xzf', pkg, '-C', pylib], check=True)
    else:
        init = find_one('**/chess_pkg/chess/__init__.py')
        pylib = os.path.dirname(os.path.dirname(init))
    sys.path.insert(0, pylib)
    import chess
    import chess.engine
    import chess.pgn
    from concurrent.futures import ThreadPoolExecutor

    # Several datasets carry a src_new of their own, and the first one found is
    # not necessarily the source this run is supposed to measure: the stamp check
    # below caught exactly that. SRC_HINT names the dataset to take the source
    # from, and the stamp is the backstop if the hint ever goes stale.
    hint = os.environ.get('SRC_HINT', 'chess-harvest-src-0102')
    src = find_one('**/%s/**/chess.h' % hint) if hint else None
    src = (src or find_one('**/src_new/chess.h') or find_one('**/new/src/chess.h')
           or find_one('**/src/chess.h'))
    d = os.path.dirname(src)
    eng = os.path.join(TMP, 'engine_nnue')
    os.makedirs(TMP, exist_ok=True)
    files = [os.path.join(d, f) for f in ('book.c', 'board.c', 'movegen.c', 'hash.c', 'tt.c',
                                          'eval.c', 'see.c', 'search.c', 'mcts.c', 'nnue.c', 'main.c')]
    st, nsrc = src_stamp(d)
    log('SOURCE dir %s, %d files, stamp %s' % (d, nsrc, st))
    cmd = ['gcc', '-O3', '-std=gnu11', '-pthread', '-DTAPER_WEIGHTS', '-DTAPER_PAWNSTRUCT',
           '-DTAPER_END_ORIG', '-DFUTILITY', '-DBUILD_STAMP="%s"' % st,
           '-mavx2', '-mfma', '-DNNUE_V2', '-DNNUE_AVX2',
           '-o', eng] + files + ['-lm']
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit('build failed: %s' % (r.stderr or '')[-600:])

    eng_md5 = hashlib.md5(open(eng, 'rb').read()).hexdigest()
    # which source this binary was built from, from the binary itself
    srcstamp = ''
    try:
        q = subprocess.run([eng], input='uci\nquit\n', capture_output=True, text=True, timeout=60)
        for line in q.stdout.splitlines():
            if line.startswith('info string srcstamp'):
                srcstamp = line.split()[-1]
    except Exception:
        pass
    expect = os.environ.get('EXPECT_STAMP', '7668aa58e22d3fc227728f49708a56fcecf0dd26ad23c940dba5dfb7c73cb072')
    log('SRCSTAMP %s%s' % (srcstamp, '' if not expect else (' expected %s %s' % (expect, 'OK' if srcstamp == expect else 'MISMATCH'))))
    if expect and srcstamp != expect:
        sys.exit('source stamp mismatch: the dataset does not carry the source this run is supposed to measure')
    net = find_one('**/net_d5.txt')
    net_md5 = hashlib.md5(open(net, 'rb').read()).hexdigest() if net else ''
    log('engine md5 %s, net md5 %s' % (eng_md5, net_md5))

    sf = find_one('**/stockfish')
    sf_local = os.path.join(TMP, 'stockfish')
    shutil.copy(sf, sf_local)
    os.chmod(sf_local, 0o755)

    book = find_one('**/2moves_v1.epd')
    openings = []
    with open(book) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith('#'):
                continue
            tok = line.split()
            if len(tok) >= 6:
                openings.append(' '.join(tok[:6]))
    if not openings:
        sys.exit('empty book')

    # Each opening is played twice, once as white and once as black. A lane gets
    # its own slice of the book and a later round moves further along it, so no
    # two lanes and no two rounds replay the same game.
    per_game_openings = NGAMES // 2
    start = (LANE - 1) * per_game_openings + (SLICE_ROUND - 1) * 5 * per_game_openings
    mine = [openings[(start + i) % len(openings)] for i in range(per_game_openings)]
    log('openings %d, lane %d round %d slice round %d plays %d games from index %d'
        % (len(openings), LANE, ROUND, SLICE_ROUND, 2 * len(mine), start))

    games_dir = os.path.join(WORK, 'games')
    os.makedirs(games_dir, exist_ok=True)

    def one_game(job):
        gid, fen, our_white = job
        board = chess.Board(fen)
        ea = chess.engine.SimpleEngine.popen_uci(eng)
        eb = chess.engine.SimpleEngine.popen_uci(sf_local)
        try:
            ea.configure({'Hash': 64, 'Eval': 'nnue', 'OwnBook': False,
                          'SearchType': 'alpha-beta', 'Threads': 1})
            eb.configure({'Hash': 128, 'Threads': 1, 'Skill Level': 20})
            # ea is always our engine and eb always Stockfish, so the side each
            # one plays has to be decided here, not by the colour of the board.
            white_eng, black_eng = (ea, eb) if our_white else (eb, ea)
            ours = ea
            moves = []
            all_moves = []
            while board.ply() < 250 and not board.is_game_over(claim_draw=True):
                mover = white_eng if board.turn == chess.WHITE else black_eng
                mv = mover.play(board, chess.engine.Limit(time=float(MOVETIME)))
                if mv.move is None or mv.move not in board.legal_moves:
                    return None
                all_moves.append(mv.move.uci())
                is_ours = (mover is ours)
                if is_ours:
                    # idx is the move's position in the game's move list; ply is the
                    # board's absolute ply, which is not the same thing when the
                    # opening FEN starts at move 4, and using it as an index was
                    # an IndexError the first run hit.
                    moves.append({'idx': len(all_moves) - 1,
                                  'fen_before': board.fen(), 'uci': mv.move.uci(),
                                  'san': board.san(mv.move), 'ply': board.ply(),
                                  'move_number': board.fullmove_number,
                                  'phase': phase_of(board)})
                board.push(mv.move)
            if board.is_checkmate():
                winner_white = board.turn == chess.BLACK
                result = '1-0' if winner_white else '0-1'
                ours_won = (winner_white == our_white)
            else:
                result = '1/2-1/2'
                ours_won = None
            # Material at every ply and the first quiet point after each of our
            # moves. A quiet point is a position where the move just played was
            # not a capture or a promotion and the side to move is not in check,
            # so the balance there is not about to change by force. The delta is
            # what the error cost in pawns, measured from the error position to
            # that quiet point; a game that ends before one exists is marked.
            VAL = {1: 1, 2: 3, 3: 3, 4: 5, 5: 9}
            def balance(bd):
                w = sum(VAL.get(pc.piece_type, 0) for pc in bd.piece_map().values() if pc.color)
                bl = sum(VAL.get(pc.piece_type, 0) for pc in bd.piece_map().values() if not pc.color)
                return (w - bl) if our_white else (bl - w)
            rb = chess.Board(fen)
            mats, caps, chks = [], [], []
            for u in all_moves:
                mats.append(balance(rb))
                mv = chess.Move.from_uci(u)
                caps.append(bool(rb.is_capture(mv)) or mv.promotion is not None)
                rb.push(mv)
                chks.append(rb.is_check())
            mats.append(balance(rb))
            for m in moves:
                pl = m['idx']
                m['mat_at_error'] = mats[pl]
                q = pl + 1
                while q < len(all_moves) and (caps[q - 1] or chks[q - 1]):
                    q += 1
                m['quiet_ply'] = q if q < len(all_moves) else None
                m['mat_next_quiet'] = mats[q] if q < len(all_moves) else mats[-1]
                m['mat_delta'] = m['mat_at_error'] - m['mat_next_quiet']
                m['quiet_found'] = q < len(all_moves)
                m['game_result'] = result
                m['ours_won'] = ours_won
                m['game_plies'] = board.ply()
            return {'id': gid, 'opening': fen, 'our_white': our_white, 'moves': moves,
                    'all_moves': all_moves,
                    'result': result, 'ours_won': ours_won, 'plies': board.ply()}
        finally:
            for e in (ea, eb):
                try:
                    e.quit()
                except Exception:
                    pass

    t0 = time.time()
    jobs = []
    for i, f in enumerate(mine):
        jobs.append((2 * i, f, True))
        jobs.append((2 * i + 1, f, False))
    games = []
    with ThreadPoolExecutor(max_workers=WORKERS) as pool:
        for g in pool.map(one_game, jobs):
            if g:
                games.append(g)
            if len(games) and len(games) % 100 == 0:
                log('games %d/%d in %.1f min' % (len(games), len(jobs), (time.time() - t0) / 60))
    played = time.time() - t0
    log('played %d games in %.1f min (%.0f games/h)' % (len(games), played / 60,
                                                        3600.0 * len(games) / max(played, 1)))

    pgn_path = os.path.join(WORK, 'games_lane%d_round%d.pgn' % (LANE, ROUND))
    with open(pgn_path, 'w') as f:
        for g in games:
            b = chess.Board(g['opening'])
            node = chess.pgn.Game()
            node.headers['Event'] = 'lane %d round %d game %d' % (LANE, ROUND, g['id'])
            node.headers['Result'] = g['result']
            node.headers['FEN'] = g['opening']
            node.headers['SetUp'] = '1'
            cur = node
            for u in g['all_moves']:
                cur = cur.add_variation(chess.Move.from_uci(u))
                b.push_uci(u)
            f.write(str(node) + '\n\n')
    log('pgn written, %d games' % len(games))

    # stage 1: every position our engine moved in, at depth 10
    positions = []
    for g in games:
        for m in g['moves']:
            positions.append((g['id'], g['our_white'], m))
    log('positions to screen: %d' % len(positions))
    pool = Pool(sf_local, WORKERS)
    t1 = time.time()

    def judge(job):
        gid, our_white, m = job
        fen = m['fen_before']
        uci = m['uci']
        sgn = 1.0 if our_white else -1.0

        def work(e):
            b = chess.Board(fen)
            info = e.analyse(b, chess.engine.Limit(depth=SCREEN_DEPTH))
            before = info['score'].white().score(mate_score=3000) or 0
            best = info['pv'][0].uci() if info.get('pv') else ''
            b.push_uci(uci)
            after = e.analyse(b, chess.engine.Limit(depth=SCREEN_DEPTH))['score'].white().score(mate_score=3000) or 0
            return before, after, best

        before, after, best = pool.run(work)
        return dict(game=gid, round=ROUND, lane=LANE, our_white=our_white, ply=m['ply'],
                    move_number=m['move_number'], screen_depth=SCREEN_DEPTH,
                    phase=m['phase'], fen=fen, uci=uci, san=m['san'], best_uci=best,
                    before=sgn * before, after=sgn * after,
                    drop=sgn * (before - after), best_drop=(sgn * (before - after) if best == uci else None),
                    mat_at_error=m.get('mat_at_error'), mat_next_quiet=m.get('mat_next_quiet'),
                    mat_delta=m.get('mat_delta'), quiet_found=m.get('quiet_found'),
                    quiet_ply=m.get('quiet_ply'), game_result=m.get('game_result'),
                    ours_won=m.get('ours_won'), game_plies=m.get('game_plies'))

    with ThreadPoolExecutor(max_workers=WORKERS) as tp:
        screened = list(tp.map(judge, positions))
    el = time.time() - t1
    log('screen: %d positions in %.1f min = %.2f positions/s' % (len(screened), el / 60,
                                                                 len(screened) / max(el, 1)))

    flagged = [s for s in screened if s['drop'] > THRESH]
    log('flagged %d positions (%.1f percent)' % (len(flagged), 100.0 * len(flagged) / max(len(screened), 1)))

    t2 = time.time()

    def confirm(s):
        sgn = 1.0 if s['our_white'] else -1.0
        fen = s['fen']

        def work(e):
            b = chess.Board(fen)
            before = e.analyse(b, chess.engine.Limit(depth=CONFIRM_DEPTH))['score'].white().score(mate_score=3000) or 0
            b.push_uci(s['uci'])
            after = e.analyse(b, chess.engine.Limit(depth=CONFIRM_DEPTH))['score'].white().score(mate_score=3000) or 0
            return before, after

        before, after = pool.run(work)
        s['drop14'] = sgn * (before - after)
        s['before14'] = sgn * before
        s['after14'] = sgn * after
        return s

    with ThreadPoolExecutor(max_workers=WORKERS) as tp:
        confirmed = list(tp.map(confirm, flagged))
    pool.close()
    el2 = time.time() - t2
    errors = [s for s in confirmed if s['drop14'] > THRESH]
    log('confirmed %d errors at depth %d in %.1f min' % (len(errors), CONFIRM_DEPTH, el2 / 60))

    # every screened position with the judge's score, not only the errors: this
    # is the training corpus a better network would need, produced for free by
    # the screen that is already running
    pos_out = os.path.join(WORK, 'positions_lane%d_round%d.jsonl' % (LANE, ROUND))
    with open(pos_out, 'w') as f:
        for s in screened:
            f.write(json.dumps({'fen': s['fen'], 'uci': s['uci'], 'cp': s['before'],
                                'cp_after': s['after'], 'phase': s['phase'],
                                'move_number': s['move_number'],
                                'our_white': s['our_white'],
                                'screen_depth': SCREEN_DEPTH}) + '\n')
    log('positions written: %d' % len(screened))

    out = os.path.join(WORK, 'errors_lane%d_round%d.jsonl' % (LANE, ROUND))
    with open(out, 'w') as f:
        for s in errors:
            f.write(json.dumps(s) + '\n')
    summary = dict(lane=LANE, round=ROUND, slice_round=SLICE_ROUND, engine_md5=eng_md5, net_md5=net_md5,
                   games=len(games), positions=len(screened),
                   flagged=len(flagged), confirmed=len(errors),
                   screen_rate_pos_per_s=len(screened) / max(el, 1),
                   play_minutes=played / 60.0, screen_minutes=el / 60.0,
                   confirm_minutes=el2 / 60.0,
                   movetime=float(MOVETIME), screen_depth=SCREEN_DEPTH, confirm_depth=CONFIRM_DEPTH,
                   note=NOTE,
                   threshold=THRESH, workers=WORKERS,
                   ours_won=sum(1 for g in games if g['ours_won'] is True),
                   draws=sum(1 for g in games if g['ours_won'] is None),
                   losses=sum(1 for g in games if g['ours_won'] is False),
                   score_as_white=sum((1.0 if g['ours_won'] else 0.5 if g['ours_won'] is None else 0.0)
                                      for g in games if g['our_white']) / max(1, sum(1 for g in games if g['our_white'])),
                   score_as_black=sum((1.0 if g['ours_won'] else 0.5 if g['ours_won'] is None else 0.0)
                                      for g in games if not g['our_white']) / max(1, sum(1 for g in games if not g['our_white'])))
    # the split he asked for: errors that cost material and still did not lose
    # the game, against errors that cost material and the game with it
    def bucket(s):
        if s.get('mat_delta') is None or s['mat_delta'] <= 0:
            return 'no_material_cost'
        return 'material_cost_survived' if s.get('ours_won') is not False else 'material_cost_lost_game'
    b = {}
    for s in errors:
        k = bucket(s)
        b[k] = b.get(k, 0) + 1
    summary['material_split'] = b
    summary['errors_with_quiet_point'] = sum(1 for s in errors if s.get('quiet_found'))
    json.dump(summary, open(os.path.join(WORK, 'summary_lane%d_round%d.json' % (LANE, ROUND)), 'w'), indent=1)
    log('SUMMARY %s' % json.dumps(summary))
    log('ROUND %d LANE %d DONE' % (ROUND, LANE))


if __name__ == '__main__':
    main()
