#!/usr/bin/env python3
"""Train one net on the catalogue corpus, everything else held equal.

Pre-registered in docs/net_experiment_prereg.md. The corpus carries Stockfish
labels at the judge depth of its round, so every position is relabelled at depth
5 - the depth the current net was trained on - before training. Without that the
teacher would change along with the corpus and the experiment would answer
nothing.

Architecture, seed, learning rate schedule and optimisation steps are the same as
the current net's. Only the positions change.
"""
import glob, json, os, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

IN = os.environ.get('KB_IN', '/kaggle/input')
WORK = os.environ.get('KB_WORK', '/kaggle/working')
TMP = '/tmp/nn'
TEACHER_DEPTH = int(os.environ.get('TEACHER_DEPTH', '5'))
EPOCHS = int(os.environ.get('EPOCHS', '9'))
VAL_ROWS = 20000
WORKERS = 4
CLIP = 3000.0


def log(m):
    print('%s %s' % (time.strftime('%H:%M:%S'), m), flush=True)


def find_one(pattern, files=True):
    hits = glob.glob(os.path.join(IN, pattern), recursive=True)
    hits = [h for h in hits if (os.path.isfile(h) if files else os.path.isdir(h))]
    return sorted(hits)[0] if hits else None


def main():
    log('nproc %d, teacher depth %d, epochs %d' % (os.cpu_count(), TEACHER_DEPTH, EPOCHS))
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

    sf = find_one('**/stockfish')
    sf_local = os.path.join(TMP, 'stockfish')
    os.makedirs(TMP, exist_ok=True)
    shutil.copy(sf, sf_local)
    os.chmod(sf_local, 0o755)
    log('stockfish %s' % os.path.basename(sf))

    fens = []
    for f in sorted(glob.glob(os.path.join(IN, '**/positions_lane*_round*.jsonl'), recursive=True)):
        for line in open(f):
            line = line.strip()
            if line:
                fens.append(json.loads(line)['fen'])
    log('corpus positions: %d' % len(fens))
    if not fens:
        sys.exit('empty corpus')

    lock = __import__('threading').Lock()
    engines = []

    def label(fen):
        b = chess.Board(fen)
        with lock:
            e = engines.pop()
        try:
            inf = e.analyse(b, chess.engine.Limit(depth=TEACHER_DEPTH))
            sc = inf['score'].white().score(mate_score=3000)
            cp = 0.0 if sc is None else float(sc)
            cp = max(-CLIP, min(CLIP, cp))
        finally:
            with lock:
                engines.append(e)
        return fen, cp

    engines = [chess.engine.SimpleEngine.popen_uci(sf_local) for _ in range(WORKERS)]
    for e in engines:
        e.configure({'Hash': 128, 'Threads': 1, 'Skill Level': 20})
    t0 = time.time()
    out = []
    try:
        with ThreadPoolExecutor(max_workers=WORKERS) as tp:
            for i, (fen, cp) in enumerate(tp.map(label, fens, chunksize=256)):
                out.append((fen, cp))
                if (i + 1) % 100000 == 0:
                    log('labelled %d/%d in %.1f min' % (i + 1, len(fens), (time.time() - t0) / 60))
    finally:
        for e in engines:
            try:
                e.quit()
            except Exception:
                pass
    log('labelled %d in %.1f min at depth %d' % (len(out), (time.time() - t0) / 60, TEACHER_DEPTH))

    # held out by position, the same way the current net's validation was cut
    val_keys = set(f for f, _ in out[:VAL_ROWS])
    tr = os.path.join(TMP, 'corpus_train.txt')
    va = os.path.join(TMP, 'corpus_val.txt')
    n_tr = n_va = 0
    with open(tr, 'w') as ftr, open(va, 'w') as fva:
        for fen, cp in out:
            line = '0\t%s\t%.1f\n' % (fen, cp)
            if fen in val_keys:
                fva.write(line)
                n_va += 1
            else:
                ftr.write(line)
                n_tr += 1
    log('train %d, validation %d' % (n_tr, n_va))

    # the trainer and the engine source come from the tools dataset, and the
    # trainer is built before the long relabel so a build failure costs seconds
    # rather than the forty minutes it took to label the corpus
    trainer_c = find_one('**/train_nnue.c')
    src_board = find_one('**/src/board.c')
    if not trainer_c or not src_board:
        sys.exit('trainer source or engine source missing: %s %s' % (trainer_c, src_board))
    src_dir = os.path.dirname(src_board)
    os.makedirs(os.path.join(TMP, 'tools'), exist_ok=True)
    shutil.copy(trainer_c, os.path.join(TMP, 'tools', 'train_nnue.c'))
    shutil.copytree(src_dir, os.path.join(TMP, 'src'), dirs_exist_ok=True)
    trainer = os.path.join(TMP, 'trainer')
    cmd = ['gcc', '-O3', '-std=gnu11', '-DTAPER_WEIGHTS', '-DTAPER_PAWNSTRUCT',
           '-DTAPER_END_ORIG', '-DFUTILITY', '-DNNUE_V2', '-o', trainer,
           os.path.join(TMP, 'tools', 'train_nnue.c'),
           os.path.join(TMP, 'src', 'board.c'),
           os.path.join(TMP, 'src', 'movegen.c'),
           os.path.join(TMP, 'src', 'hash.c'), '-lm']
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit('trainer build failed: %s' % (r.stderr or '')[-800:])
    log('trainer built')

    net = os.path.join(WORK, 'net_corpus.txt')
    ck = os.path.join(WORK, 'corpus.ckpt')
    lf = open(os.path.join(WORK, 'train_corpus.log'), 'w')
    c = [trainer, '--train', tr, '--val', va, '--epochs', str(EPOCHS), '--lr', '0.003',
         '--ckpt', ck, '--shard', '5000', '--budget', '0', '--resume', '--save', net]
    log('training: %s' % ' '.join(c))
    p = subprocess.Popen(c, stdout=lf, stderr=subprocess.STDOUT)
    last = ''
    while p.poll() is None:
        time.sleep(30)
        try:
            tail = open(os.path.join(WORK, 'train_corpus.log')).readlines()[-1].strip()
        except Exception:
            tail = ''
        if tail and tail != last:
            last = tail
            log(tail)
    lf.close()
    log('trainer exit %s, net %s' % (p.returncode, 'present' if os.path.exists(net) else 'absent'))
    if os.path.exists(net):
        import hashlib
        log('net md5 %s, %d bytes' % (hashlib.md5(open(net, 'rb').read()).hexdigest(),
                                      os.path.getsize(net)))
    log('DONE')


if __name__ == '__main__':
    main()
