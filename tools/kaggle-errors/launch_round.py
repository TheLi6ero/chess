#!/usr/bin/env python3
"""Build the five lane directories for one round and push them.

One kernel per lane per round: the round boundary is real, because a round's
output files exist on Kaggle before the next round's kernels are pushed.

  python3 launch_round.py 1          # build dirs and push round 1
  python3 launch_round.py 2 --dry    # build dirs only
"""
import json, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
LANES = 5
# Round 1 screens at depth 10, round 2 at 12 (his order, 01:14). The two rounds
# also play different opening slices, so the two error rates are pooled, never
# read as the effect of the depth.
SCREEN_DEPTH_BY_ROUND = {1: 10, 2: 12, 3: 12, 4: 12}
NOTE_BY_ROUND = {
    1: 'round 1, screen depth 10, opening slice 0-2499, current engine',
    2: 'round 2, screen depth 12, opening slice 2500-4999, current engine; differs from round 1 in screen depth AND opening slice, so the two error rates are pooled and not compared',
    3: 'round 3, screen depth 12, opening slice 0-2499, fixed engine',
    4: 'round 4, screen depth 12, opening slice 2500-4999, fixed engine',
}
DATASETS = ['theli6ero/chess-match-baseline', 'theli6ero/chess-smp-build',
            'theli6ero/chess-distill-positions']


def build(round_no):
    dirs = []
    for lane in range(1, LANES + 1):
        d = os.path.join(HERE, 'lane%d_r%d' % (lane, round_no))
        os.makedirs(d, exist_ok=True)
        src = open(os.path.join(HERE, 'run.py')).read()
        src = src.replace("os.environ.get('LANE', '1')", "os.environ.get('LANE', '%d')" % lane, 1)
        src = src.replace("os.environ.get('ROUND', '1')", "os.environ.get('ROUND', '%d')" % round_no, 1)
        src = src.replace("os.environ.get('SCREEN_DEPTH', '10')",
                          "os.environ.get('SCREEN_DEPTH', '%d')" % SCREEN_DEPTH_BY_ROUND[round_no], 1)
        src = src.replace("os.environ.get('NOTE', '')",
                          "os.environ.get('NOTE', '%s')" % NOTE_BY_ROUND[round_no], 1)
        open(os.path.join(d, 'run.py'), 'w').write(src)
        meta = {
            'id': 'theli6ero/chess-errors-l%d-r%d' % (lane, round_no),
            'title': 'chess errors l%d r%d' % (lane, round_no),
            'code_file': 'run.py',
            'language': 'python',
            'kernel_type': 'script',
            'is_private': True,
            'enable_gpu': False,
            'enable_internet': False,
            'dataset_sources': DATASETS,
            'competition_sources': [],
            'kernel_sources': [],
        }
        json.dump(meta, open(os.path.join(d, 'kernel-metadata.json'), 'w'), indent=1)
        dirs.append(d)
    return dirs


def push(dirs):
    env = dict(os.environ)
    env['PATH'] = env['PATH'] + ':/home/sandbox/.local/bin'
    cred = json.load(open(os.path.expanduser('~/.kaggle/kaggle.json')))
    env['KAGGLE_USERNAME'] = cred['username']
    env['KAGGLE_API_TOKEN'] = cred['key']
    for d in dirs:
        r = subprocess.run(['kaggle', 'kernels', 'push', '-p', d], capture_output=True, text=True, env=env)
        out = (r.stdout or '').strip().splitlines()
        err = (r.stderr or '').strip().splitlines()
        print('%s -> %s' % (os.path.basename(d), (out[-1] if out else '') + (' ERR ' + err[-1] if err else '')))


if __name__ == '__main__':
    rnd = int(sys.argv[1])
    dirs = build(rnd)
    print('built %d lane dirs for round %d' % (len(dirs), rnd))
    if '--dry' not in sys.argv:
        push(dirs)
