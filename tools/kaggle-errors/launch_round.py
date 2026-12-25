#!/usr/bin/env python3
"""Build the five lane directories for one round and push them.

One kernel per lane per round: the round boundary is real, because a round's
output files exist on Kaggle before the next round's kernels are pushed.

The seven-round plan (his orders, 00:52, 01:14, 01:16):
  round 1        screen depth 10, slice 1 openings, current engine
  rounds 2, 3, 4 screen depth 12, slices 2, 3, 4,     current engine
  the fix
  round 5        screen depth 12, slice 2 (paired with round 2), FIXED engine
  rounds 6, 7    screen depth 13, slices 2 and 3,     FIXED engine

Rounds 5 and 6 replay round 2's openings and round 7 replays round 3's, so the
before-and-after on the fix is paired on identical openings, and the depth-12
against depth-13 comparison is paired too. Without that, every comparison would
differ in two things at once.

  python3 launch_round.py 2          # build dirs and push round 2
  python3 launch_round.py 5 --dry    # build dirs only
"""
import json, os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
LANES = 5
DATASETS = ['theli6ero/chess-match-baseline', 'theli6ero/chess-smp-build',
            'theli6ero/chess-distill-positions']

SCREEN_DEPTH_BY_ROUND = {1: 10, 2: 12, 3: 12, 4: 12, 5: 12, 6: 13, 7: 13}
SLICE_ROUND_BY_ROUND = {1: 1, 2: 2, 3: 3, 4: 4, 5: 2, 6: 2, 7: 3}
ENGINE_BY_ROUND = {1: 'current', 2: 'current', 3: 'current', 4: 'current',
                   5: 'fixed', 6: 'fixed', 7: 'fixed'}
NOTE_BY_ROUND = {
    1: 'round 1, screen depth 10, slice 1 openings, current engine',
    2: 'round 2, screen depth 12, slice 2 openings, current engine',
    3: 'round 3, screen depth 12, slice 3 openings, current engine',
    4: 'round 4, screen depth 12, slice 4 openings, current engine',
    5: 'round 5, screen depth 12, slice 2 openings (paired with round 2), FIXED engine; the only difference from round 2 is the engine',
    6: 'round 6, screen depth 13, slice 2 openings (paired with rounds 2 and 5), FIXED engine; differs from round 5 in screen depth only',
    7: 'round 7, screen depth 13, slice 3 openings (paired with round 3), FIXED engine; differs from round 3 in screen depth and engine',
}


def build(round_no):
    dirs = []
    for lane in range(1, LANES + 1):
        d = os.path.join(HERE, 'lane%d_r%d' % (lane, round_no))
        os.makedirs(d, exist_ok=True)
        src = open(os.path.join(HERE, 'run.py')).read()
        src = src.replace("os.environ.get('LANE', '1')", "os.environ.get('LANE', '%d')" % lane, 1)
        src = src.replace("os.environ.get('ROUND', '1')", "os.environ.get('ROUND', '%d')" % round_no, 1)
        src = src.replace("os.environ.get('SLICE_ROUND', str(ROUND))",
                          "os.environ.get('SLICE_ROUND', '%d')" % SLICE_ROUND_BY_ROUND[round_no], 1)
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
    print('built %d lane dirs for round %d (screen depth %d, slice round %d, %s engine)'
          % (len(dirs), rnd, SCREEN_DEPTH_BY_ROUND[rnd], SLICE_ROUND_BY_ROUND[rnd], ENGINE_BY_ROUND[rnd]))
    if '--dry' not in sys.argv:
        push(dirs)
        with open(os.path.join(HERE, '..', 'chess-engine', 'errors', 'state.txt'), 'w') as f:
            f.write('round=%d\nkernels=chess-errors-l1-r%d..l5-r%d\n' % (rnd, rnd, rnd))
