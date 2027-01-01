#!/usr/bin/env python3
"""SPRT harness: engine vs engine on one core.

Both engines are UCI, get the same Hash, one thread each, the hand-written
evaluation with the network off, and the same per-move budget (node limit or
clock). Openings come from one shared book and every opening is played twice,
once with each engine as white.

The statistical test is the standard sequential probability ratio test with a
normal approximation on the score of engine A:

    H0: score = e0 (elo0)      H1: score = e1 (elo1)
    LLR += (e1 - e0) * (S - n*(e0+e1)/2) / var

with var taken as s*(1-s) from the running score, which is the Bernoulli
approximation cutechess-cli and fishtest use for individual game results.
Bounds are ln((1-beta)/alpha) and ln(beta/(1-alpha)): 2.94 and -2.94 at
alpha = beta = 0.05.

Example:
  ./tools/sprt.py --a ./engine --b ./engine_new \
      --book tools/book/2moves_v1.epd --nodes 20000 \
      --elo0 0 --elo1 5 --max-games 4000 --out tools/results/sprt_1.jsonl
"""

import argparse
import hashlib
import re
import subprocess
import json
import math
import os
import random
import sys
import time

import chess
import chess.engine

DEFAULT_OPTIONS = {"Hash": 128, "Eval": "handcrafted", "SearchType": "alpha-beta"}


def load_book(path, limit, seed):
    fens = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            tok = line.split()
            if len(tok) >= 6:
                fens.append(" ".join(tok[:6]))
            elif len(tok) == 4:
                fens.append(" ".join(tok) + " 0 1")
    if not fens:
        sys.exit("empty book: " + path)
    random.Random(seed).shuffle(fens)
    return fens[:limit] if limit else fens



def load_engine_book(path):
    """Read the engine's own opening book format: <fen> | e2e4:120 d2d4:40"""
    book = {}
    with open(path) as f:
        for line in f:
            if "|" not in line:
                continue
            fen, mv = line.split("|", 1)
            d = {}
            for tok in mv.split():
                if ":" not in tok:
                    continue
                u, w = tok.split(":", 1)
                try:
                    w = int(w)
                except ValueError:
                    continue
                if w > 0:
                    d[u] = w
            if d:
                book[fen.strip()] = d
    return book


def book_prefix(book, start_fen, max_plies, seed, oi):
    """Play a weighted-random book line from start_fen, stopping at the first
    position the book does not have. Seeded by (seed, opening index) so the same
    opening gets the same line in both colour assignments of a pair.

    Positions are keyed with en_passant='fen', the engine's convention, not
    python-chess's default: the engine keys the en-passant square after every
    double pawn push whether or not a capture is legal, so the default FEN would
    never match."""
    rng = random.Random((seed, oi))
    b = chess.Board(start_fen)
    line = []
    while len(line) < max_plies:
        entry = book.get(b.fen(en_passant="fen"))
        if not entry:
            break
        legal = [m for m in entry if chess.Move.from_uci(m) in b.legal_moves]
        if not legal:
            break
        mv = rng.choices(legal, weights=[entry[m] for m in legal], k=1)[0]
        b.push_uci(mv)
        line.append(mv)
    return b.fen(en_passant="fen"), line

def open_engine(cmd, options):
    eng = chess.engine.SimpleEngine.popen_uci(cmd)
    if options:
        eng.configure(options)
    return eng


def play_game(white, black, fen, limit, maxply, base=0.0, inc=0.0, track_nodes=False, extra=None):
    """Play one game. With a node limit, both sides get that many nodes per move.
    With a time control, the harness keeps both clocks and the engines get
    wtime/btime/winc/binc, so each manages its own time. Returns
    (score for white-side engine A perspective is handled by the caller,
     plies, how, detail)."""
    board = chess.Board(fen)
    plies = 0
    wt = bt = base
    nodes_white = nodes_black = moves_white = moves_black = 0
    depth_white = depth_black = 0
    eval24_white = eval24_black = None
    e60_white = e60_black = None
    e40_white = e40_black = None
    while plies < maxply:
        if board.is_game_over(claim_draw=False):
            break
        eng = white if board.turn == chess.WHITE else black
        t0 = time.time()
        try:
            # analyse() rather than play(): it hands back the info dict, so the
            # engine's own reported think time can be charged to its clock
            # instead of the harness overhead.
            if limit is not None:
                info = eng.analyse(board, limit)
            else:
                info = eng.analyse(board, chess.engine.Limit(
                    white_clock=max(wt, 0.001), black_clock=max(bt, 0.001),
                    white_inc=inc, black_inc=inc))
        except chess.engine.EngineError as ex:
            return None, plies, "engine-error", repr(ex), nodes_white, nodes_black, moves_white, moves_black, depth_white, depth_black, eval24_white, eval24_black, e60_white, e60_black, e40_white, e40_black
        # Charge the engine's own reported think time when it gives one, so the
        # harness overhead (process start, pipe traffic) is not billed to the
        # engine. Falls back to wall time.
        if limit is None:
            # Clock accounting only when the game is played on a clock; with a
            # node limit there is no time to lose.
            own = info.get("time")
            dt = (own / 1000.0) if own else (time.time() - t0)
            if board.turn == chess.WHITE:
                wt += inc - dt
                if wt <= 0:
                    return 0.0, plies, "timeout-white", "%.3f" % wt, nodes_white, nodes_black, moves_white, moves_black, depth_white, depth_black, eval24_white, eval24_black, e60_white, e60_black, e40_white, e40_black
            else:
                bt += inc - dt
                if bt <= 0:
                    return 1.0, plies, "timeout-black", "%.3f" % bt, nodes_white, nodes_black, moves_white, moves_black, depth_white, depth_black, eval24_white, eval24_black, e60_white, e60_black, e40_white, e40_black
        if track_nodes and board.fullmove_number in (40, 41):
            sc = info.get("score")
            if sc is not None:
                v = sc.pov(board.turn).score(mate_score=10000)
                if board.turn == chess.WHITE and e40_white is None:
                    e40_white = v
                elif board.turn == chess.BLACK and e40_black is None:
                    e40_black = v
        if track_nodes and board.fullmove_number in (60, 61):
            sc = info.get("score")
            if sc is not None:
                v = sc.pov(board.turn).score(mate_score=10000)
                if board.turn == chess.WHITE and e60_white is None:
                    e60_white = v
                elif board.turn == chess.BLACK and e60_black is None:
                    e60_black = v
        if track_nodes and plies in (24, 25):
            sc = info.get("score")
            if sc is not None:
                v = sc.pov(board.turn).score(mate_score=10000)
                # each side's own evaluation of the position just after 24 plies;
                # the mover at ply 24 and the other side one ply later
                if board.turn == chess.WHITE and eval24_white is None:
                    eval24_white = v
                elif board.turn == chess.BLACK and eval24_black is None:
                    eval24_black = v
        if track_nodes:
            n = info.get("nodes") or 0
            dd = info.get("depth") or 0
            if board.turn == chess.WHITE:
                nodes_white += n
                depth_white += dd
                moves_white += 1
            else:
                nodes_black += n
                depth_black += dd
                moves_black += 1
        pv = info.get("pv") or []
        mv = pv[0] if pv else None
        if mv is None or mv not in board.legal_moves:
            return None, plies, "illegal-move", str(mv), nodes_white, nodes_black, moves_white, moves_black, depth_white, depth_black, eval24_white, eval24_black, e60_white, e60_black, e40_white, e40_black
        if extra is not None:
            fmn = board.fullmove_number
            if fmn % 10 == 0:
                key = "m%d" % fmn
                if key not in extra:
                    val = {chess.PAWN: 100, chess.KNIGHT: 320, chess.BISHOP: 330,
                           chess.ROOK: 500, chess.QUEEN: 900, chess.KING: 0}
                    mm = 0
                    for sq, pc in board.piece_map().items():
                        mm += val[pc.piece_type] * (1 if pc.color == chess.WHITE else -1)
                    extra[key] = mm
            extra.setdefault("moves", []).append(mv.uci())
        if extra is not None and "mat40" not in extra and board.fullmove_number >= 40:
            val = {chess.PAWN: 100, chess.KNIGHT: 320, chess.BISHOP: 330,
                   chess.ROOK: 500, chess.QUEEN: 900, chess.KING: 0}
            m = 0
            for sq, pc in board.piece_map().items():
                m += val[pc.piece_type] * (1 if pc.color == chess.WHITE else -1)
            extra["mat40"] = m
        if extra is not None and "mat60" not in extra and board.fullmove_number >= 60:
            val = {chess.PAWN: 100, chess.KNIGHT: 320, chess.BISHOP: 330,
                   chess.ROOK: 500, chess.QUEEN: 900, chess.KING: 0}
            m = 0
            for sq, pc in board.piece_map().items():
                m += val[pc.piece_type] * (1 if pc.color == chess.WHITE else -1)
            extra["mat60"] = m
            extra["fm60_ply"] = plies
        # Read-only instrumentation for the report: queenside castling by each
        # side, and the lowest non-pawn material (in pawns) either side reached,
        # which is the marker for whether the game ever became an endgame.
        if extra is not None:
            if board.is_castling(mv) and mv.to_square in (chess.C1, chess.C8):
                if board.turn == chess.WHITE:
                    extra["qs_white"] = extra.get("qs_white", 0) + 1
                else:
                    extra["qs_black"] = extra.get("qs_black", 0) + 1
            elif board.is_castling(mv) and mv.to_square in (chess.G1, chess.G8):
                if board.turn == chess.WHITE:
                    extra["ks_white"] = extra.get("ks_white", 0) + 1
                else:
                    extra["ks_black"] = extra.get("ks_black", 0) + 1
        board.push(mv)
        plies += 1
        if extra is not None:
            npm = 0
            for pc in board.piece_map().values():
                if pc.piece_type == chess.KNIGHT or pc.piece_type == chess.BISHOP:
                    npm += 3
                elif pc.piece_type == chess.ROOK:
                    npm += 5
                elif pc.piece_type == chess.QUEEN:
                    npm += 9
            if npm < extra.get("npm_min", 99):
                extra["npm_min"] = npm
                extra["npm_min_ply"] = plies
    if not board.is_game_over(claim_draw=False):
        return 0.5, plies, "capped", "", nodes_white, nodes_black, moves_white, moves_black, depth_white, depth_black, eval24_white, eval24_black, e60_white, e60_black, e40_white, e40_black
    r = board.outcome().result()
    if r == "1/2-1/2":
        return 0.5, plies, "draw", "", nodes_white, nodes_black, moves_white, moves_black, depth_white, depth_black, eval24_white, eval24_black, e60_white, e60_black, e40_white, e40_black
    return (1.0 if r == "1-0" else 0.0), plies, "mate", "", nodes_white, nodes_black, moves_white, moves_black, depth_white, depth_black, eval24_white, eval24_black, e60_white, e60_black, e40_white, e40_black


def elo_of(score):
    if score <= 0.0:
        return -999.0
    if score >= 1.0:
        return 999.0
    return -400.0 * math.log10(1.0 / score - 1.0)


class Sprt:
    def __init__(self, elo0, elo1, alpha, beta):
        self.e0 = 1.0 / (1.0 + 10.0 ** (-elo0 / 400.0))
        self.e1 = 1.0 / (1.0 + 10.0 ** (-elo1 / 400.0))
        self.upper = math.log((1.0 - beta) / alpha)
        self.lower = math.log(beta / (1.0 - alpha))
        self.n = 0
        self.s = 0.0
        self.s2 = 0.0
        self.w = self.d = self.l = 0
        self.llr = 0.0

    def update(self, score):
        self.n += 1
        self.s += score
        self.s2 += score * score
        if score == 1.0:
            self.w += 1
        elif score == 0.0:
            self.l += 1
        else:
            self.d += 1
        # Bernoulli variance of the per-game score, Laplace-smoothed so it can
        # never be zero. The plain empirical variance is zero for an all-wins or
        # all-losses sample, and freezing the LLR there (as cutechess-cli does)
        # makes a decisive match unable to stop: a 20-0 run reported LLR +0.00
        # and would have played all 800 games. The smoothing costs a little
        # conservatism on mixed samples and buys a test that can terminate.
        p_hat = (self.s + 0.5) / (self.n + 1.0)
        var = p_hat * (1.0 - p_hat)
        self.llr = (self.e1 - self.e0) * (self.s - self.n * (self.e0 + self.e1) / 2.0) / var
        return self.llr

    def decision(self):
        if self.llr >= self.upper:
            return "accept-H1"
        if self.llr <= self.lower:
            return "accept-H0"
        return "continue"

    def report(self):
        mean = self.s / self.n if self.n else 0.5
        elo = elo_of(mean)
        err = (400.0 / math.log(10)) / math.sqrt(self.n * mean * (1 - mean)) if self.n and 0 < mean < 1 else float("nan")
        return (self.n, self.w, self.d, self.l, 100.0 * mean, elo, err, self.llr)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--a", required=True, help="engine A command (baseline)")
    ap.add_argument("--b", required=True, help="engine B command (candidate)")
    ap.add_argument("--book", default=os.path.join(os.path.dirname(__file__), "book/2moves_v1.epd"))
    ap.add_argument("--book-limit", type=int, default=0, help="use only the first N shuffled openings")
    ap.add_argument("--nodes", type=int, default=0, help="node limit per move")
    ap.add_argument("--tc", default="", help="time control base+inc in seconds, e.g. 0.5+0.005; used when --nodes is 0")
    ap.add_argument("--movetime", type=float, default=0.0, help="fixed seconds per move, e.g. 0.1")
    ap.add_argument("--require-build", action="append", default=[],
                    help="FLAG=VALUE both binaries must report from buildinfo, e.g. FUTILITY=1")
    ap.add_argument("--require-build-a", action="append", default=[],
                    help="FLAG=VALUE only binary A must report, for a match whose two sides "
                         "differ in a compile-time flag by design, e.g. a futility A/B test")
    ap.add_argument("--require-build-b", action="append", default=[],
                    help="FLAG=VALUE only binary B must report")
    ap.add_argument("--require-md5-a", default="",
                    help="md5 binary A must have. For a pinned reference built before "
                         "buildinfo existed: its provenance is then its content hash, checked "
                         "by a script rather than asserted in prose")
    ap.add_argument("--require-md5-b", default="",
                    help="md5 binary B must have")
    ap.add_argument("--kat-nodes", type=int, default=2000,
                    help="node limit for the known-answer test. The default 2000 is enough for a "
                         "plain net to win all 20 games against a random mover; an engine whose "
                         "eval is costlier per node can draw one at that depth, which fails the "
                         "gate for a reason that is about depth and not about orientation, so the "
                         "value used is recorded in the manifest")
    ap.add_argument("--skip-kat", action="store_true",
                    help="do not run the known-answer test first; only for debugging the KAT itself")
    ap.add_argument("--test-side", choices=["a", "b"], default="b",
                    help="whose advantage the SPRT tests: H1 is this side being --elo1 better. "
                         "The score is always recorded as A's, but the LLR is computed from the "
                         "named side so that crossing the upper bound means this side is better")
    ap.add_argument("--no-sprt", action="store_true", help="play the games and report score/elo only, no early stop")
    ap.add_argument("--replay", action="store_true", help="feed the games already in --out through the LLR before playing more")
    ap.add_argument("--hash", type=int, default=128)
    ap.add_argument("--book-openings", default="",
                    help="engine opening book used to generate the START position of each measured "
                         "game: play book moves for both sides from the start until the book runs "
                         "out, then start the measured game there with fresh clocks. The book plies "
                         "are recorded but not measured. Empty means the old behaviour: openings "
                         "come from --book as fixed FENs")
    ap.add_argument("--book-opening-count", type=int, default=200)
    ap.add_argument("--book-opening-max", type=int, default=24)
    ap.add_argument("--book-file-a", default="",
                    help="engine's own opening book (UCI BookFile) for side A; empty means no book, "
                         "which is the default so a match cannot use a book by accident")
    ap.add_argument("--book-file-b", default="",
                    help="engine's own opening book (UCI BookFile) for side B")
    ap.add_argument("--maxply", type=int, default=300)
    ap.add_argument("--elo0", type=float, default=0.0)
    ap.add_argument("--elo1", type=float, default=5.0)
    ap.add_argument("--alpha", type=float, default=0.05)
    ap.add_argument("--beta", type=float, default=0.05)
    ap.add_argument("--max-games", type=int, default=4000)
    ap.add_argument("--min-games", type=int, default=0,
                    help="do not report an SPRT decision before this many games. An H1 set near "
                         "the true effect makes the LLR cross on a handful of games, which is a "
                         "stopping-rule artefact rather than a measurement")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--out", default="")
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args()

    if not args.nodes and not args.tc and not args.movetime:
        sys.exit("need --nodes, --tc or --movetime")
    base = inc = 0.0
    if not args.nodes and not args.movetime:
        try:
            b, i = args.tc.split("+")
            base, inc = float(b), float(i)
        except ValueError:
            sys.exit("--tc must look like 0.5+0.005")
    limit = chess.engine.Limit(nodes=args.nodes) if args.nodes else None
    if args.movetime:
        limit = chess.engine.Limit(time=args.movetime)
    opts = dict(DEFAULT_OPTIONS)
    opts["Hash"] = args.hash
    opts_a = dict(opts)
    opts_b = dict(opts)
    if args.book_file_a:
        opts_a["BookFile"] = args.book_file_a
    if args.book_file_b:
        opts_b["BookFile"] = args.book_file_b

    book = load_book(args.book, args.book_limit, args.seed)
    if args.book_openings:
        ebooks = load_engine_book(args.book_openings)
        openings = []
        for oi in range(args.book_opening_count):
            fen0, line = book_prefix(ebooks, chess.STARTING_FEN, args.book_opening_max, args.seed, oi)
            openings.append((fen0, line))
        book = [f for f, _ in openings]
        lens = sorted(len(l) for _, l in openings)
        print("book openings: %d generated from %s, prefix plies min %d median %d max %d"
              % (len(openings), os.path.basename(args.book_openings), lens[0],
                 lens[len(lens) // 2], lens[-1]), flush=True)
    else:
        openings = [(f, []) for f in book]
    test = Sprt(args.elo0, args.elo1, args.alpha, args.beta)
    done = set()
    replayed = 0
    if args.out and os.path.exists(args.out):
        with open(args.out) as f:
            for line in f:
                try:
                    d = json.loads(line)
                    done.add((d["opening"], d["a_colour"]))
                    if args.replay:
                        test.update(d["score"] if args.test_side == "a" else 1.0 - d["score"])
                        replayed += 1
                except Exception:
                    pass
    if done:
        print("resuming: %d games already in %s, skipping them" % (len(done), args.out), flush=True)
    if replayed:
        n, w, d_, l, pct, elo, err, llr = test.report()
        print("replayed %d games: W %d D %d L %d score %.1f%% elo %+.1f LLR %+.2f"
              % (n, w, d_, l, pct, elo, llr), flush=True)
    # what each binary can actually do, recorded in the manifest: a pruning flag
    # that is silently absent is the same class of fault as a bypassed gate
    build_lines = []

    def uci_defaults(cmd):
        """The engine's own option defaults, so a manifest records what the binary
        would do with nothing set. A measurement pinned to one value against a
        binary that ships another is the same class of fault as a missing flag:
        what was measured is not what ships."""
        try:
            p = subprocess.run(cmd.split(), input="uci\nquit\n",
                               capture_output=True, text=True, timeout=120)
        except Exception as e:
            return "unreadable (%s)" % e
        out = []
        for line in p.stdout.splitlines():
            m = re.search(r'option name (\S+) type \S+ default ?(\S*)', line)
            if m:
                out.append("%s=%s" % (m.group(1), m.group(2) or "(empty)"))
        return ",".join(out) if out else "none reported"

    for tag, cmd in (("a", args.a), ("b", args.b)):
        try:
            side_req = list(args.require_build or []) + list(
                (args.require_build_a if tag == "a" else args.require_build_b) or [])
            r = subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "check_build.py"),
                                "--binary", cmd] + sum([["--require", q] for q in side_req], []),
                               capture_output=True, text=True)
            build_lines.append("BUILD_%s %s" % (tag.upper(), r.stdout.strip().replace("\n", " | ")))
            build_lines.append("DEFAULTS_%s %s" % (tag.upper(), uci_defaults(cmd)))
            # source and build identity: the binary must report the stamp of the
            # source in this tree, and every header must resolve inside src/, so a
            # stale header or a swapped build cannot pass unnoticed
            exe = cmd.split()[0]
            g = subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                                             "build_guard.py"),
                                "--check", "--binary", exe], capture_output=True, text=True)
            build_lines.append("IDENT_%s %s" % (tag.upper(), g.stdout.strip().replace("\n", " | ")))
            if g.returncode != 0:
                print("REFUSING TO START: build identity check failed for side %s\n%s"
                      % (tag, g.stdout))
                return 2
            try:
                build_lines.append("BINARY_%s sha256 %s"
                                   % (tag.upper(), hashlib.sha256(open(exe, "rb").read()).hexdigest()))
            except Exception as e:
                build_lines.append("BINARY_%s unreadable (%s)" % (tag.upper(), e))
            if r.returncode != 0:
                print("REFUSING TO START: build check failed for side %s\n%s" % (tag, r.stdout))
                return 2
            want_md5 = args.require_md5_a if tag == "a" else args.require_md5_b
            if want_md5:
                import hashlib
                exe = cmd.split()[0]
                try:
                    got = hashlib.md5(open(exe, "rb").read()).hexdigest()
                except Exception as e:
                    print("REFUSING TO START: cannot hash side %s binary %s (%s)" % (tag, exe, e))
                    return 2
                build_lines.append("MD5_%s %s" % (tag.upper(), got))
                if got != want_md5:
                    print("REFUSING TO START: side %s binary md5 %s, required %s"
                          % (tag, got, want_md5))
                    return 2
        except Exception as e:
            build_lines.append("BUILD_%s unreadable (%s)" % (tag.upper(), e))
    for line in build_lines:
        print(line, flush=True)
    manifest = ("MANIFEST side_llr=%s score_recorded=A h1_defined_on=%s elo0=%+.1f elo1=%+.1f "
                "alpha=%.2f beta=%.2f a=%r b=%r book=%s book_limit=%d nodes=%d movetime=%.3f "
                "tc=%r hash=%d max_games=%d"
                % (args.test_side, args.test_side, args.elo0, args.elo1, args.alpha, args.beta,
                   args.a, args.b, os.path.basename(args.book), args.book_limit, args.nodes,
                   args.movetime, args.tc, args.hash, args.max_games)
                + (" kat=BYPASSED" if args.skip_kat else " kat=enforced")
                + " require_a=%r require_b=%r" % (list(args.require_build_a or []), list(args.require_build_b or []))
                + " min_games=%d" % args.min_games
                + (" kat_nodes=%d" % args.kat_nodes if not args.skip_kat else "")
                + (" book_openings=%s count=%d max=%d" % (os.path.basename(args.book_openings),
                                                          args.book_opening_count, args.book_opening_max)
                   if args.book_openings else ""))
    print(manifest, flush=True)
    if args.out:
        with open(args.out + ".log", "a") as lf:
            for line in build_lines:
                lf.write(line + "\n")
            lf.write(manifest + "\n")
        # and a tracked file per match, so a change to what the match asked shows
        # up as a git diff instead of being rotated away with the log
        with open(args.out + ".manifest", "w") as mf:
            for line in build_lines:
                mf.write(line + "\n")
            mf.write(manifest + "\n")
    if not args.skip_kat:
        kat = subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "kat_sprt.py"),
                              "--engine", args.b, "--test-side", args.test_side,
                              "--nodes", str(args.kat_nodes)],
                             capture_output=True, text=True)
        print(kat.stdout.strip(), flush=True)
        if kat.returncode != 0:
            print("REFUSING TO START: the SPRT known-answer test failed. The LLR orientation or the "
                  "variance floor is wrong, so this match could not be read.\n" + kat.stdout + kat.stderr)
            return 2
    out = open(args.out, "a") if args.out else None

    t0 = time.time()
    capped = 0
    try:
        for oi, (fen, bline) in enumerate(openings):
            for a_colour in ("white", "black"):
                if (oi, a_colour) in done:
                    continue
                # Fresh processes for every game: a clean transposition table and
                # no state carried over, which is what ucinewgame is for.
                ea = open_engine(args.a.split(), opts_a)
                eb = open_engine(args.b.split(), opts_b)
                white, black = (ea, eb) if a_colour == "white" else (eb, ea)
                try:
                    extra = {}
                    score, plies, how, detail, nw, nb, mw, mb, dw, db, e24w, e24b, e60w, e60b, e40w, e40b = play_game(white, black, fen, limit, args.maxply, base, inc, track_nodes=True, extra=extra)
                finally:
                    ea.quit()
                    eb.quit()
                if score is None:
                    print("ERROR opening %d %s: %s %s" % (oi, a_colour, how, detail), flush=True)
                    continue
                # play_game returns white's score. Convert to engine A's score, or the
                # match measures the colour asymmetry between the two paired games
                # instead of A against B.
                if a_colour == "black":
                    score = 1.0 - score
                if how in ("timeout-white", "timeout-black"):
                    print("TIMEOUT opening %d %s: %s remaining %s" % (oi, a_colour, how, detail), flush=True)
                if how == "capped":
                    capped += 1
                llr = test.update(score if args.test_side == "a" else 1.0 - score)
                if args.out:
                    try:
                        import chess.pgn as _pgn
                        g = _pgn.Game()
                        g.headers["Event"] = "sprt match"
                        g.headers["Opening"] = str(oi)
                        g.headers["A_colour"] = a_colour
                        g.setup(chess.Board(fen))
                        g.headers["Result"] = "1-0" if (score == 1.0 and a_colour == "white") or (score == 0.0 and a_colour == "black") else ("0-1" if score in (0.0, 1.0) else "1/2-1/2")
                        node = g
                        b2 = chess.Board(fen)
                        for tok in extra.get("moves", []):
                            try:
                                m2 = chess.Move.from_uci(tok)
                            except Exception:
                                m2 = b2.parse_san(tok)   # rows written by the san-era patch
                            node = node.add_variation(m2)
                            b2.push(m2)
                        with open(args.out + ".pgn", "a") as pf:
                            print(g, file=pf, end="\n\n")
                    except Exception as _e:
                        print("pgn write failed: %r" % (_e,), flush=True)
                if out:
                    # nodes per move for each engine, in engine A's own colours
                    na, ma, da = (nw, mw, dw) if a_colour == "white" else (nb, mb, db)
                    nbb, mbb, dbb = (nb, mb, db) if a_colour == "white" else (nw, mw, dw)
                    out.write(json.dumps({"opening": oi, "a_colour": a_colour, "fen": fen,
                                          "score": score, "plies": plies, "how": how,
                                          "detail": detail, "llr": llr,
                                          "nodes_a": na, "moves_a": ma,
                                          "nodes_b": nbb, "moves_b": mbb,
                                          "depth_a": da, "depth_b": dbb,
                                          "eval24_a": (e24w if a_colour == "white" else e24b),
                                          "eval24_b": (e24b if a_colour == "white" else e24w),
                                          "qs_a": (extra.get("qs_white", 0) if a_colour == "white" else extra.get("qs_black", 0)),
                                          "qs_b": (extra.get("qs_black", 0) if a_colour == "white" else extra.get("qs_white", 0)),
                                          "ks_a": (extra.get("ks_white", 0) if a_colour == "white" else extra.get("ks_black", 0)),
                                          "ks_b": (extra.get("ks_black", 0) if a_colour == "white" else extra.get("ks_white", 0)),
                                          "npm_min": extra.get("npm_min"),
                                          "npm_min_ply": extra.get("npm_min_ply"),
                                          "mat60": extra.get("mat60"),
                                          "mat40": extra.get("mat40"),
                                          "eval40_a": (e40w if a_colour == "white" else e40b),
                                          "mat_series": {k: v for k, v in extra.items() if k.startswith("m") and k[1:].isdigit()},
                                          "moves": extra.get("moves", []),
                                          "eval40_b": (e40b if a_colour == "white" else e40w),
                                          "eval60_a": (e60w if a_colour == "white" else e60b),
                                          "eval60_b": (e60b if a_colour == "white" else e60w)}) + "\n")
                    out.flush()
                if not args.quiet:
                    n, w, d, l, pct, elo, err, llr = test.report()
                    print("games %5d  W %4d D %4d L %4d  score %5.1f%%  elo %+6.1f +/- %4.1f  LLR %+7.2f  capped %d  %.0f g/h"
                          % (n, w, d, l, pct, elo, err, llr, capped, n / max(time.time() - t0, 1e-9) * 3600), flush=True)
                if (not args.no_sprt and test.n >= args.min_games
                        and test.decision() != "continue") or test.n >= args.max_games:
                    raise StopIteration
    except StopIteration:
        pass
    finally:
        if out:
            out.close()
    n, w, d, l, pct, elo, err, llr = test.report()
    secs = time.time() - t0
    if args.no_sprt:
        verdict = "none(no-sprt)"
    elif n < args.min_games:
        verdict = "continue(min-games %d)" % args.min_games
    else:
        verdict = test.decision()
    print("FINAL games %d W %d D %d L %d score %.1f%% elo %+.1f +/- %.1f LLR %+.2f decision %s capped %d"
          % (n, w, d, l, pct, elo, err, llr, verdict, capped))
    print("bounds: upper %+.3f lower %+.3f  (alpha %.2f beta %.2f, H0 elo %+.1f, H1 elo %+.1f)"
          % (test.upper, test.lower, args.alpha, args.beta, args.elo0, args.elo1))
    # the rate must describe this invocation. A resumed match that prints
    # total games divided by this chunk's seconds overstates the rate by the
    # number of chunks, which reads as 27000 games/hour for a match running at 400.
    played = n - replayed
    print("elapsed %.0f s, %d played this run (%d total), %.0f games/hour, %.2f s/game"
          % (secs, played, n, (played / secs * 3600) if secs > 1 else 0, (secs / played) if played else 0))


if __name__ == "__main__":
    sys.exit(main())
