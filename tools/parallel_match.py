#!/usr/bin/env python3
"""Play a pre-registered SPRT match four games at a time.

tools/sprt.py plays one game at a time. The decision rule is not changed here:
this runner writes sprt.py's own record format and then hands the records to
sprt.py's own Sprt class, so the LLR, the bounds and the stopping rule are the
ones the pre-registration names.

Games are scheduled opening by opening, each opening played from both colours.
Four games are in flight; when the LLR crosses a bound the run stops after the
games already in flight finish, so the final game count can exceed the crossing
point by at most three, and the count is always reported as played.
"""
import argparse, importlib.util, json, os, sys, time
from multiprocessing import Process, Queue

import chess
import chess.engine


def load_sprt(path):
    spec = importlib.util.spec_from_file_location('sprtmod', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def play(job):
    oi, a_colour, fen, cmd_a, cmd_b, movetime, hash_mb, maxply, thr_a, thr_b = job
    white, black = (cmd_a, cmd_b) if a_colour == 'white' else (cmd_b, cmd_a)
    board = chess.Board(fen)
    ea = chess.engine.SimpleEngine.popen_uci(white)
    eb = chess.engine.SimpleEngine.popen_uci(black)
    try:
        for e in (ea, eb):
            e.configure({'Hash': hash_mb, 'Eval': 'nnue', 'OwnBook': False,
                         'BookFile': '', 'SearchType': 'alpha-beta'})
        # thread counts are set separately because they differ between the two
        # engines in a thread-scaling match; an engine without a Threads option
        # simply ignores the setoption
        if thr_a > 1:
            (ea if a_colour == 'white' else eb).configure({'Threads': thr_a})
        if thr_b > 1:
            (eb if a_colour == 'white' else ea).configure({'Threads': thr_b})
        # 'capped' must mean the ply limit was hit, not "not checkmate": the
        # first version initialised how to 'capped' and so labelled every draw
        # by rule as a capped game, 134 of 252 in the first full-file match
        how, detail = 'draw', ''
        while board.ply() < maxply:
            if board.is_game_over(claim_draw=True):
                break
            eng = ea if board.turn == chess.WHITE else eb
            mv = eng.play(board, chess.engine.Limit(time=movetime))
            if mv.move is None or mv.move not in board.legal_moves:
                return {'opening': oi, 'a_colour': a_colour, 'fen': fen,
                        'score': 0.5, 'plies': board.ply(), 'how': 'illegal',
                        'detail': repr(mv.move), 'llr': None}
            board.push(mv.move)
        if board.is_checkmate():
            how = 'checkmate'
            white_won = board.turn == chess.BLACK
            a_won = white_won if a_colour == 'white' else (not white_won)
            score = 1.0 if a_won else 0.0
        elif board.ply() >= maxply:
            how = 'capped'
            score = 0.5
        else:
            score = 0.5
            detail = 'draw'
        return {'opening': oi, 'a_colour': a_colour, 'fen': fen, 'score': score,
                'plies': board.ply(), 'how': how, 'detail': detail, 'llr': None}
    finally:
        for e in (ea, eb):
            try:
                e.quit()
            except Exception:
                pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--a', required=True)
    ap.add_argument('--b', required=True)
    ap.add_argument('--sprt', default='tools/sprt.py')
    ap.add_argument('--book', default='tools/book/2moves_v1.epd')
    ap.add_argument('--book-limit', type=int, default=4000)
    ap.add_argument('--movetime', type=float, default=0.1)
    ap.add_argument('--hash', type=int, default=128)
    ap.add_argument('--max-games', type=int, default=1200)
    ap.add_argument('--maxply', type=int, default=400)
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('--elo0', type=float, default=0.0)
    ap.add_argument('--elo1', type=float, default=15.0)
    ap.add_argument('--alpha', type=float, default=0.05)
    ap.add_argument('--beta', type=float, default=0.05)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--out', required=True)
    ap.add_argument('--interval', type=float, default=30.0)
    ap.add_argument('--threads-a', type=int, default=1)
    ap.add_argument('--threads-b', type=int, default=1)
    ap.add_argument('--stop-margin', type=float, default=0.0,
                    help='stop only when the LLR is this far clear of the SPRT bound, '
                         'so a decision is not taken on a value sitting on the boundary')
    args = ap.parse_args()

    sprt = load_sprt(args.sprt)
    book = sprt.load_book(args.book, args.book_limit, args.seed)
    print('openings %d, %d jobs, %.3f s a move, hash %d MB'
          % (len(book), args.jobs, args.movetime, args.hash), flush=True)

    test = sprt.Sprt(args.elo0, args.elo1, args.alpha, args.beta)
    done = {}
    if os.path.exists(args.out):
        with open(args.out) as f:
            for line in f:
                try:
                    d = json.loads(line)
                    done[(d['opening'], d['a_colour'])] = d
                except Exception:
                    pass
        print('resuming: %d games already recorded' % len(done), flush=True)

    def feed():
        for key in sorted(done):
            test.update(done[key]['score'])

    feed()
    if done:
        n, w, d_, l, pct, elo, err, llr = test.report()
        print('replayed %d games: W %d D %d L %d score %.1f%% elo %+.1f LLR %+.2f'
              % (n, w, d_, l, pct, elo, llr), flush=True)

    tasks = []
    for oi in range(len(book)):
        for colour in ('white', 'black'):
            if (oi, colour) in done:
                continue
            tasks.append((oi, colour, book[oi], args.a, args.b, args.movetime,
                          args.hash, args.maxply, args.threads_a, args.threads_b))

    out = open(args.out, 'a')
    q_in, q_out = Queue(), Queue()
    procs = []
    for _ in range(args.jobs):
        p = Process(target=lambda qi, qo: [qo.put(play(j)) for j in iter(qi.get, None)],
                    args=(q_in, q_out))
        p.start()
        procs.append(p)

    t0 = time.time()
    next_tick = t0 + args.interval
    sent = finished = 0
    stop = False
    stopped_on = None
    n, w, d_, l, pct, elo, err, llr = test.report()
    while True:
        while not stop and sent < len(tasks) and sent - finished < args.jobs \
                and finished + len(done) < args.max_games:
            q_in.put(tasks[sent]); sent += 1
        if finished >= sent:
            break
        rec = q_out.get()
        finished += 1
        done[(rec['opening'], rec['a_colour'])] = rec
        out.write(json.dumps(rec) + '\n')
        out.flush()
        if rec['how'] in ('illegal',):
            print('FATAL illegal or null move: %s' % rec, flush=True)
            stop = True
        test = sprt.Sprt(args.elo0, args.elo1, args.alpha, args.beta)
        feed()
        n, w, d_, l, pct, elo, err, llr = test.report()
        crossed = (test.llr >= test.upper + args.stop_margin
                   or test.llr <= test.lower - args.stop_margin) if args.stop_margin else \
                  test.decision() != 'continue'
        if crossed:
            stop = True
            if stopped_on is None:
                stopped_on = (n, llr, 'accept-H1' if test.llr > 0 else 'accept-H0')
        if time.time() >= next_tick:
            next_tick = time.time() + args.interval
            el = time.time() - t0
            print('games %d  W %d D %d L %d  score %.1f%%  elo %+.1f +/- %.1f  LLR %+.2f  %.0f g/h'
                  % (n, w, d_, l, pct, elo, err, llr, 3600.0 * finished / max(el, 1e-9)), flush=True)
        if stop and finished >= sent:
            break

    for _ in procs:
        q_in.put(None)
    for p in procs:
        p.join()
    out.close()
    test = sprt.Sprt(args.elo0, args.elo1, args.alpha, args.beta)
    feed()
    n, w, d_, l, pct, elo, err, llr = test.report()
    dec_key = stopped_on[2] if stopped_on else test.decision()
    decision = {'accept-H1': 'accept H1', 'accept-H0': 'accept H0',
                'continue': 'undecided at the cap'}[dec_key]
    print('FINAL games %d  W %d D %d L %d  score %.2f%%  modeled elo %+.1f (1 sigma %.1f)  LLR %+.2f  %s'
          % (n, w, d_, l, pct, elo, err, llr, decision), flush=True)
    if stopped_on and stopped_on[0] != n:
        print('STOP was taken at %d games with LLR %+.4f; games already in flight '
              'then finished and were appended, so the %d-game record recomputes to '
              'LLR %+.4f' % (stopped_on[0], stopped_on[1], n, llr), flush=True)
    print('elapsed %.1f min, %.0f games/h'
          % ((time.time() - t0) / 60, 3600.0 * finished / max(time.time() - t0, 1e-9)), flush=True)


if __name__ == '__main__':
    main()
