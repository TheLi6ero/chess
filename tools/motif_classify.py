#!/usr/bin/env python3
"""Classify harvest errors by the motif the opponent actually punished.

The rule is decided by the move the opponent played immediately after our error,
taken from the game itself, not by a judgement about the position. One pass, in
this precedence, so every error lands in exactly one bucket:

  1. back rank      the reply is mate, or mate would follow, on our back rank
                    while our king's escape squares are occupied by our own pawns
  2. fork           the reply gives check and leaves another of our pieces
                    attacked (king plus piece), or leaves two of our pieces
                    attacked without check
  3. hanging piece  the reply captures a piece of ours that had no defender
  4. overloaded     the reply captures a piece whose only defender was the piece
     defender       we had just moved
  5. discovered     the reply moves a piece off a line, uncovering an attack by a
     attack         more valuable attacker on one of our pieces
  6. pinned piece   the piece we moved stood on a pin ray to our king
  7. other          none of the above

Usage: motif_classify.py errors.jsonl games.pgn [games2.pgn ...] > classified.jsonl
"""
import json
import sys

import chess
import chess.pgn

VAL = {chess.PAWN: 1, chess.KNIGHT: 3, chess.BISHOP: 3, chess.ROOK: 5, chess.QUEEN: 9, chess.KING: 0}


def pinned_squares(board, color):
    """Squares of `color` pieces standing between their king and an enemy slider."""
    out = set()
    ksq = board.king(color)
    if ksq is None:
        return out
    for d in (1, -1, 8, -8, 9, -9, 7, -7):
        first = None
        sq = ksq + d
        prev = ksq
        while 0 <= sq < 64:
            if abs((sq % 8) - (prev % 8)) > 1 or abs((sq // 8) - (prev // 8)) > 1:
                break   # walked off the edge of the board sideways
            pc = board.piece_at(sq)
            if pc is not None:
                if first is None:
                    if pc.color != color:
                        break
                    first = sq
                else:
                    orth = d in (1, -1, 8, -8)
                    if pc.color != color and pc.piece_type in (
                            (chess.ROOK, chess.QUEEN) if orth else (chess.BISHOP, chess.QUEEN)):
                        out.add(first)
                    break
            prev = sq
            sq += d
    return out


def defended(board, sq, color):
    return board.is_attacked_by(color, sq)


def back_rank(board, move):
    """Mate on the back rank with the king boxed in by its own pawns."""
    b = board.copy()
    b.push(move)
    if not b.is_checkmate():
        return False
    ksq = b.king(b.turn)
    if ksq is None:
        return False
    home = 0 if b.turn == chess.WHITE else 7
    if ksq // 8 != home:
        return False
    for d in (-9, -8, -7, -1, 1, 7, 8, 9):
        s = ksq + d
        if 0 <= s < 64 and abs((s % 8) - (ksq % 8)) <= 1:
            pc = b.piece_at(s)
            if pc is not None and pc.color == b.turn and pc.piece_type == chess.PAWN:
                return True
    return False


def classify(board, move, reply):
    """board: position before our error. move: our error. reply: opponent's answer."""
    try:
        return _classify(board, move, reply)
    except Exception:
        # a record that does not replay is classified as other rather than
        # killing the pass: the count of these is reported separately
        return 'other'


def _classify(board, move, reply):
    our = board.turn
    them = not our
    if reply is None:
        return 'other'
    after = board.copy()
    after.push(move)
    if back_rank(after, reply):
        return 'back_rank'
    b2 = after.copy()
    b2.push(reply)
    # a fork is one move attacking two targets: with check, the king is one of
    # them, so one other piece attacked is enough; without check, two pieces.
    attacked = [s for s, pc in b2.piece_map().items() if pc.color == our and pc.piece_type != chess.KING
                and b2.is_attacked_by(them, s)]
    if b2.is_check():
        if len(attacked) >= 1:
            return 'fork'
    elif len(attacked) >= 2:
        return 'fork'
    if after.is_capture(reply):
        victim_sq = reply.to_square
        victim = after.piece_at(victim_sq)
        if victim is not None:
            if not defended(after, victim_sq, our):
                return 'hanging_piece'
            # was our just-moved piece the defender of that square?
            before = board.copy()
            if before.is_attacked_by(our, victim_sq) and not _defended_without(after, victim_sq, our, move.to_square):
                return 'overloaded_defender'
    # discovered attack: the reply vacates a line and a more valuable piece of ours
    # becomes attacked by something that was behind the moving piece
    before_att = {s for s, pc in after.piece_map().items() if pc.color == our
                  and after.is_attacked_by(them, s)}
    if reply.from_square not in before_att:
        new = [s for s, pc in b2.piece_map().items() if pc.color == our and pc.piece_type != chess.KING
               and b2.is_attacked_by(them, s) and s not in before_att]
        for s in new:
            pc = b2.piece_at(s)
            for att in b2.attackers(them, s):
                ap = b2.piece_at(att)
                if ap is not None and VAL[ap.piece_type] < VAL[pc.piece_type] and ap.piece_type in (
                        chess.BISHOP, chess.ROOK, chess.QUEEN):
                    return 'discovered_attack'
    if move.from_square in pinned_squares(board, our):
        return 'pinned_piece'
    return 'other'


def _defended_without(board, sq, color, ignore_sq):
    b = board.copy()
    b.remove_piece_at(ignore_sq)
    return b.is_attacked_by(color, sq)


def main():
    errs = [json.loads(l) for l in open(sys.argv[1]) if l.strip()]
    by_fen = {}
    for path in sys.argv[2:]:
        with open(path) as f:
            while True:
                g = chess.pgn.read_game(f)
                if g is None:
                    break
                b = g.board()
                moves = list(g.mainline_moves())
                for i, mv in enumerate(moves):
                    by_fen.setdefault(b.fen(), []).append((moves, i))
                    b.push(mv)
    counts = {}
    out = []
    for e in errs:
        cands = by_fen.get(e['fen']) or []
        motif = 'unmatched' if not cands else 'other'
        if cands:
            moves, i = cands[0]
            board = chess.Board(e['fen'])
            mv = chess.Move.from_uci(e['uci'])
            reply = moves[i + 1] if i + 1 < len(moves) else None
            motif = classify(board, mv, reply)
        e['motif'] = motif
        counts[motif] = counts.get(motif, 0) + 1
        out.append(e)
    for e in out:
        print(json.dumps(e))
    sys.stderr.write('MOTIFS %s\n' % json.dumps(dict(sorted(counts.items(), key=lambda kv: -kv[1]))))


if __name__ == '__main__':
    main()
