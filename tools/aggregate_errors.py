#!/usr/bin/env python3
"""Aggregate the error catalogue without re-running anything.

Reads errors_lane*_round*.jsonl and prints, and writes as JSON, the counts that
name a fix: by phase, by move-number band, by judged drop, by what the played
move was and what the move depth 10 preferred instead. Every error line already
carries game, ply, move number, phase, fen, move played, preferred move, both
evaluations and the drop at depth 10 and depth 14, so this is arithmetic.

The signatures are the point. "Quiet move when a capture was available" points
at the pruning of capture-looking continuations; "missed check" points at the
check extension; a spread across every signature with no dominant one is the
honest negative and has to be said as such.

  python3 tools/aggregate_errors.py errors_lane*_round*.jsonl
"""
import glob, json, sys
from collections import Counter

try:
    import chess
except ImportError:
    chess = None

PHASES = ('opening', 'middlegame', 'endgame')


def band_move(n):
    if n <= 10:
        return '1-10'
    if n <= 20:
        return '11-20'
    if n <= 30:
        return '21-30'
    if n <= 40:
        return '31-40'
    return '41+'


def band_drop(d):
    if d < 200:
        return '150-199'
    if d < 300:
        return '200-299'
    if d < 500:
        return '300-499'
    if d < 900:
        return '500-899'
    return '900+'


def signature(rec):
    """What the error looks like in chess terms, without an engine."""
    if chess is None:
        return 'unknown'
    try:
        b = chess.Board(rec['fen'])
        played = chess.Move.from_uci(rec['uci'])
        best = chess.Move.from_uci(rec['best_uci']) if rec.get('best_uci') else None
    except Exception:
        return 'unparsable'
    if played not in b.legal_moves:
        return 'illegal'
    pp = b.piece_at(played.from_square)
    played_cap = b.is_capture(played)
    b.push(played)
    played_check = b.is_check()
    b.pop()
    if best is None:
        return 'no-pv'
    best_cap = b.is_capture(best)
    b.push(best)
    best_check = b.is_check()
    b.pop()
    if best_cap and not played_cap:
        return 'quiet-instead-of-capture'
    if best_check and not played_check:
        return 'missed-check'
    if played_check and not best_check:
        return 'check-instead-of-quiet'
    if played_cap and not best_cap:
        return 'capture-instead-of-quiet'
    if pp and pp.piece_type == chess.PAWN:
        return 'pawn-move'
    if pp and pp.piece_type in (chess.KNIGHT, chess.BISHOP):
        return 'minor-piece-move'
    if pp and pp.piece_type in (chess.ROOK, chess.QUEEN, chess.KING):
        return 'major-or-king-move'
    return 'other-quiet'


def main(paths):
    recs = []
    for p in paths:
        for line in open(p):
            line = line.strip()
            if line:
                r = json.loads(line)
                r['_src'] = p
                recs.append(r)
    if not recs:
        print('no error records')
        return
    out = {}
    out['errors'] = len(recs)
    out['by_round'] = dict(Counter(str(r.get('round', '?')) for r in recs))
    out['by_phase'] = dict(Counter(r.get('phase', '?') for r in recs))
    out['by_move_band'] = dict(Counter(band_move(r.get('move_number', 0)) for r in recs))
    out['by_drop_band'] = dict(Counter(band_drop(r.get('drop14', r.get('drop', 0))) for r in recs))
    out['by_signature'] = dict(Counter(signature(r) for r in recs))
    out['by_phase_and_signature'] = {}
    for ph in PHASES:
        c = Counter(signature(r) for r in recs if r.get('phase') == ph)
        if c:
            out['by_phase_and_signature'][ph] = dict(c)
    drops = sorted(r.get('drop14', r.get('drop', 0)) for r in recs)
    if drops:
        n = len(drops)
        out['drop_quantiles'] = {'median': drops[n // 2], 'p25': drops[n // 4],
                                 'p75': drops[3 * n // 4], 'max': drops[-1]}
    out['worst'] = [{'game': r.get('game'), 'move_number': r.get('move_number'),
                     'phase': r.get('phase'), 'san': r.get('san'), 'best_uci': r.get('best_uci'),
                     'drop14': r.get('drop14'), 'fen': r.get('fen')}
                    for r in sorted(recs, key=lambda r: -(r.get('drop14') or 0))[:15]]
    print(json.dumps(out, indent=1))
    with open('error_aggregate.json', 'w') as f:
        json.dump(out, f, indent=1)
    print('\nwrote error_aggregate.json')


if __name__ == '__main__':
    args = []
    for a in sys.argv[1:]:
        args.extend(glob.glob(a) or [a])
    main(args)
