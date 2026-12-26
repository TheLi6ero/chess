#!/usr/bin/env python3
"""The pre-registered gate: the new net against the current one, on a match.

Protocol fixed in docs/net_experiment_prereg.md before training started:
2,000 games at 0.1 s a move, one thread each, 1,000 openings from slice 2 of the
catalogue book each played twice with colours swapped. SPRT, H0 zero Elo against
H1 fifteen, alpha and beta 0.05, bounds plus or minus 2.944, checked every 200
games. Secondary endpoint: catalogue recovery on 400 round-1 error positions at
depth 10, where the current net stands at 32.5 percent.
"""
import glob, json, math, os, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

IN = os.environ.get('KB_IN', '/kaggle/input')
WORK = os.environ.get('KB_WORK', '/kaggle/working')
TMP = '/tmp/mt'
NGAMES = int(os.environ.get('NGAMES', '2000'))
MOVETIME = os.environ.get('MOVETIME', '0.1')
WORKERS = 4
RECOVERY_N = int(os.environ.get('RECOVERY_N', '400'))
RECOVERY_DEPTH = int(os.environ.get('RECOVERY_DEPTH', '10'))
SLICE_FROM, SLICE_TO = 2500, 3500


def log(m):
    print('%s %s' % (time.strftime('%H:%M:%S'), m), flush=True)


def find_one(pattern, files=True):
    hits = glob.glob(os.path.join(IN, pattern), recursive=True)
    hits = [h for h in hits if (os.path.isfile(h) if files else os.path.isdir(h))]
    return sorted(hits)[0] if hits else None


def build(src_dir, net_path, out, header_gen):
    d = os.path.join(TMP, 'build_' + os.path.basename(out))
    shutil.copytree(src_dir, os.path.join(d, 'src'), dirs_exist_ok=True)
    r = subprocess.run([sys.executable, header_gen, net_path], cwd=d,
                       capture_output=True, text=True, env=dict(os.environ, NN_H2='16'))
    if r.returncode != 0:
        sys.exit('header generation failed: %s' % ((r.stderr or '') + (r.stdout or ''))[-700:])
    for line in (r.stdout or '').strip().splitlines()[-3:]:
        log('  %s' % line)
    files = [os.path.join(d, 'src', f) for f in ('book.c', 'board.c', 'movegen.c', 'hash.c', 'tt.c',
                                                 'eval.c', 'see.c', 'search.c', 'mcts.c', 'nnue.c', 'main.c')]
    cmd = ['gcc', '-O3', '-std=gnu11', '-pthread', '-DTAPER_WEIGHTS', '-DTAPER_PAWNSTRUCT',
           '-DTAPER_END_ORIG', '-DFUTILITY', '-mavx2', '-mfma', '-DNNUE_V2', '-DNNUE_AVX2',
           '-o', out] + files + ['-lm']
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit('build failed for %s: %s' % (out, (r.stderr or '')[-600:]))
    import hashlib
    log('%s md5 %s' % (os.path.basename(out), hashlib.md5(open(out, 'rb').read()).hexdigest()))
    return out


def sprt_llr(w, d, l):
    """The project's own SPRT, from tools/sprt.py: the normal approximation on
    the score of the candidate, H0 at zero Elo against H1 at fifteen.

        LLR += (e1 - e0) * (S - n*(e0+e1)/2) / var,  var = s*(1-s)
    """
    n = w + d + l
    if n == 0:
        return 0.0
    e0 = 0.5
    e1 = 1.0 / (1.0 + 10 ** (-15.0 / 400.0))
    s = (w + 0.5 * d) / n
    var = s * (1.0 - s)
    if var <= 0:
        return 0.0
    return (e1 - e0) * (s * n - n * (e0 + e1) / 2.0) / var


def main():
    log('nproc %d games %d movetime %s' % (os.cpu_count(), NGAMES, MOVETIME))
    pkg = find_one('**/chess_pkg.tar.gz')
    pylib = os.path.join(TMP, 'pylib')
    os.makedirs(pylib, exist_ok=True)
    subprocess.run(['tar', 'xzf', pkg, '-C', pylib], check=True)
    sys.path.insert(0, pylib)
    import chess
    import chess.engine

    src = find_one('**/src_new/chess.h')
    src_dir = os.path.dirname(src)
    header_gen = find_one('**/gen_nnue_v2_trained.py')
    net_cur = find_one('**/net_d5.txt')
    net_new = find_one('**/net_corpus.txt')
    if not net_new:
        sys.exit('net_corpus.txt not found in inputs')
    # the header generator calibrates its quantisation on a sample of positions
    os.makedirs('/tmp/nnue', exist_ok=True)
    sample_fens = []
    for f in sorted(glob.glob(os.path.join(IN, '**/positions_lane1_round3.jsonl'), recursive=True)):
        for line in open(f):
            line = line.strip()
            if line:
                sample_fens.append(json.loads(line)['fen'])
            if len(sample_fens) >= 4000:
                break
        break
    if not sample_fens:
        sys.exit('no sample positions for the header generator')
    # the generator takes "fen<TAB>value" and skips any line without a tab, so a
    # plain FEN list silently produces an empty sample and divides by zero
    with open('/tmp/nnue/test.txt', 'w') as f:
        for fen in sample_fens:
            f.write('%s\t0\n' % fen)
    log('header sample %d positions' % len(sample_fens))

    eng_cur = build(src_dir, net_cur, os.path.join(TMP, 'engine_cur'), header_gen)
    eng_new = build(src_dir, net_new, os.path.join(TMP, 'engine_new'), header_gen)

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
    mine = openings[SLICE_FROM:SLICE_TO]
    log('openings %d from slice 2 (%d to %d)' % (len(mine), SLICE_FROM, SLICE_TO))

    def one(job):
        gid, fen, new_white = job
        board = chess.Board(fen)
        ea = chess.engine.SimpleEngine.popen_uci(eng_new if new_white else eng_cur)
        eb = chess.engine.SimpleEngine.popen_uci(eng_cur if new_white else eng_new)
        try:
            ea.configure({'Hash': 128, 'Eval': 'nnue', 'OwnBook': False,
                          'SearchType': 'alpha-beta', 'Threads': 1})
            eb.configure({'Hash': 128, 'Eval': 'nnue', 'OwnBook': False,
                          'SearchType': 'alpha-beta', 'Threads': 1})
            white_eng, black_eng = (ea, eb) if new_white else (eb, ea)
            while board.ply() < 250 and not board.is_game_over(claim_draw=True):
                mover = white_eng if board.turn == chess.WHITE else black_eng
                mv = mover.play(board, chess.engine.Limit(time=float(MOVETIME)))
                if mv.move is None or mv.move not in board.legal_moves:
                    return None
                board.push(mv.move)
            if board.is_checkmate():
                winner_white = board.turn == chess.BLACK
                new_won = (winner_white == new_white)
                return (1, 0, 0) if new_won else (0, 0, 1)
            return (0, 1, 0)
        finally:
            for e in (ea, eb):
                try:
                    e.quit()
                except Exception:
                    pass

    jobs = []
    for i, f in enumerate(mine):
        jobs.append((2 * i, f, True))
        jobs.append((2 * i + 1, f, False))
    w = d = l = 0
    results = []
    t0 = time.time()
    stopped = None
    with ThreadPoolExecutor(max_workers=WORKERS) as pool:
        for r in pool.map(one, jobs):
            if r is None:
                continue
            w += r[0]; d += r[1]; l += r[2]
            results.append(r)
            n = w + d + l
            if n and n % 200 == 0:
                llr = sprt_llr(w, d, l)
                log('after %d: +%d =%d -%d, score %.3f, LLR %.3f' % (n, w, d, l, (w + 0.5 * d) / n, llr))
                if llr >= 2.944:
                    stopped = 'H1 accepted at %d games' % n
                    break
                if llr <= -2.944:
                    stopped = 'H0 accepted at %d games' % n
                    break
    el = time.time() - t0
    n = w + d + l
    score = (w + 0.5 * d) / n if n else 0.0
    elo = -400.0 * math.log10(1.0 / score - 1.0) if 0 < score < 1 else (999.0 if score >= 1 else -999.0)
    se = math.sqrt(score * (1 - score) / n) if n else 0.0
    lo = -400.0 * math.log10(1.0 / (score + 1.96 * se) - 1.0) if 0 < score + 1.96 * se < 1 else -999.0
    hi = -400.0 * math.log10(1.0 / max(1e-6, score - 1.96 * se) - 1.0) if 0 < score - 1.96 * se < 1 else 999.0
    log('MATCH new vs current: %d games, +%d =%d -%d, score %.4f, modeled Elo %+.1f (1 sigma %.1f, 95 pct %.1f to %.1f), LLR %.3f %s'
        % (n, w, d, l, score, elo, 400.0 * se / math.log(10) * 0.25 * 4, lo, hi, sprt_llr(w, d, l), stopped or ''))

    # secondary endpoint: catalogue recovery
    recs = []
    for f in sorted(glob.glob(os.path.join(IN, '**/errors_lane*_round1.jsonl'), recursive=True)):
        for line in open(f):
            line = line.strip()
            if line:
                r = json.loads(line)
                if r.get('best_uci') and r.get('fen'):
                    recs.append(r)
    step = max(1, len(recs) // RECOVERY_N)
    sample = recs[::step][:RECOVERY_N]
    recovery = {}
    for tag, path in (('current', eng_cur), ('new', eng_new)):
        e = chess.engine.SimpleEngine.popen_uci(path)
        e.configure({'Hash': 128, 'Eval': 'nnue', 'OwnBook': False,
                     'SearchType': 'alpha-beta', 'Threads': 1})
        hit = 0
        for r in sample:
            b = chess.Board(r['fen'])
            inf = e.analyse(b, chess.engine.Limit(depth=RECOVERY_DEPTH))
            mv = inf['pv'][0].uci() if inf.get('pv') else ''
            hit += (mv == r['best_uci'])
        e.quit()
        recovery[tag] = dict(recovered=hit, n=len(sample), percent=round(100.0 * hit / len(sample), 2))
        log('recovery %s: %d/%d = %.2f percent' % (tag, hit, len(sample), 100.0 * hit / len(sample)))

    out = dict(games=n, wins=w, draws=d, losses=l, score=round(score, 4),
               elo=round(elo, 1), elo_1sigma=round(173.7178 * se / max(1e-9, score * (1 - score)), 1),
               elo_95=[round(lo, 1), round(hi, 1)], llr=round(sprt_llr(w, d, l), 3),
               stopped=stopped, minutes=round(el / 60, 1), movetime=float(MOVETIME),
               recovery=recovery)
    json.dump(out, open(os.path.join(WORK, 'match_result.json'), 'w'), indent=1)
    log('RESULT %s' % json.dumps(out))
    log('DONE')


if __name__ == '__main__':
    main()
