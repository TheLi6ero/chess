/* Static exchange evaluation.
 *
 * see() answers one question: if this capture on `to` is played and both sides
 * keep recapturing with their least valuable attacker until neither wants to
 * any more, what does the side to move come out with, in centipawns?
 *
 * It is deliberately simple and obviously correct rather than fast: the board is
 * copied and the exchange is played out on the copy with the engine's own move
 * generator and legality check, so the three things that usually break a
 * hand-written SEE cannot break this one:
 *   - x-ray attackers are revealed because the copy really has the piece moved;
 *   - a pinned attacker is rejected because its capture is tested for leaving
 *     its own king in check, and a king never captures into a defended square
 *     for the same reason;
 *   - a pawn capturing to the last rank is worth the piece it promotes to.
 *
 * The first capture is treated as forced (we are evaluating that capture), and
 * every later capture may be declined, which is the usual convention: a rook
 * taking a pawn that a pawn defends returns about -400, not 0.
 */
#include "chess.h"
#include <stdio.h>

static const int SEEVAL[7] = {0, 100, 320, 330, 500, 900, 20000};

int see_slow(const Position *p, int to) {
    if (to < 0 || to > 63) return 0;
    if (!p->board[to]) return 0; /* not a capture */

    Position q = *p;
    int seq[34];
    int n = 0;

    seq[0] = SEEVAL[PT(q.board[to])]; /* the piece we are capturing */

    int first = 1;
    for (;;) {
        Move list[MAX_MOVES];
        int nm = gen_moves(&q, list);
        int best = -1, bestv = 1 << 30;
        for (int i = 0; i < nm; i++) {
            if (list[i].to != to) continue;
            int from = q.board[list[i].from];
            if (!from) continue;
            int v = SEEVAL[PT(from)];
            if (v >= bestv) continue;
            /* legality: the capture must not leave our own king in check */
            Position save = q;
            Undo u;
            make_move(&q, &list[i], &u);
            int legal = !in_check(&q, q.side ^ 1);
            q = save;
            if (!legal) continue;
            bestv = v;
            best = i;
        }
        if (best < 0) {
            if (first) return 0; /* no legal attacker at all: not a real capture */
            break;
        }
        first = 0;
        if (n >= 30) break;

        int mover = q.board[list[best].from];
        int promo = list[best].promo;
        Undo u;
        make_move(&q, &list[best], &u);
        n++;
        /* what now sits on `to`, i.e. what the other side would win by recapturing */
        seq[n] = promo ? SEEVAL[promo] : SEEVAL[PT(mover)];
        if (PT(mover) == KING) break; /* nothing may capture a king */
    }
    n--; /* the last piece placed on the square was never captured */

#ifdef SEE_DEBUG
    fprintf(stderr, "seq n=%d:", n);
    for (int k = 0; k <= n; k++) fprintf(stderr, " %d", seq[k]);
    fprintf(stderr, "\n");
#endif
    /* every capture after the first may be declined */
    int s = 0;
    for (int k = n; k >= 1; k--) {
        s = seq[k] - s;
        if (s < 0) s = 0;
    }
    return seq[0] - s;
}

/* ------------------------------------------------------------------------- */
/* Replay version. Same answer as see_slow(), reached without copying the board
 * but still by generating every move: it looks for the attackers of the square
 * through the move generator, makes and unmakes on the real position to test
 * legality, and stops the sequence as soon as neither side can improve on what
 * is already secured.
 *
 * This is the implementation the attack-table version below is measured against.
 */

static int file_of(int sq) { return sq & 7; }
static int rank_of(int sq) { return sq >> 3; }

/* does the piece on `from` attack `to`, ignoring pins and occupancy by the
 * target square itself? */
static int attacks_sq(const Position *p, int from, int to) {
    int pc = p->board[from];
    if (!pc) return 0;
    int df = file_of(to) - file_of(from);
    int dr = rank_of(to) - rank_of(from);
    int adf = df < 0 ? -df : df, adr = dr < 0 ? -dr : dr;
    switch (PT(pc)) {
    case PAWN: {
        int fwd = (PCCOL(pc) == WHITE) ? 1 : -1;
        return (dr == fwd) && (adf == 1);
    }
    case KNIGHT:
        return (adf == 1 && adr == 2) || (adf == 2 && adr == 1);
    case BISHOP:
        if (adf != adr || adf == 0) return 0;
        break;
    case ROOK:
        if (!((adf == 0) != (adr == 0))) return 0;
        break;
    case QUEEN:
        if (!(adf == 0 || adr == 0 || adf == adr)) return 0;
        break;
    case KING:
        return (adf <= 1 && adr <= 1 && (adf || adr));
    default:
        return 0;
    }
    int sf = df > 0 ? 1 : (df < 0 ? -1 : 0);
    int sr = dr > 0 ? 1 : (dr < 0 ? -1 : 0);
    int f = file_of(from) + sf, r = rank_of(from) + sr;
    while (f != file_of(to) || r != rank_of(to)) {
        if (p->board[r * 8 + f]) return 0;
        f += sf; r += sr;
    }
    return 1;
}

/* least valuable legal attacker of `to` for `side`, or -1 */
static int least_attacker(Position *p, int to, int side, Move *out) {
    for (int t = PAWN; t <= KING; t++) {
        for (int sq = 0; sq < 64; sq++) {
            int pc = p->board[sq];
            if (!pc || PCCOL(pc) != side || PT(pc) != t) continue;
            if (sq == to) continue;
            if (!attacks_sq(p, sq, to)) continue;
            Move m;
            m.from = sq; m.to = to; m.promo = 0; m.flags = FLAG_CAP;
            if (t == PAWN && (rank_of(to) == (side == WHITE ? 7 : 0))) m.promo = QUEEN;
            Undo u;
            make_move(p, &m, &u);
            int legal = !in_check(p, side);
            unmake_move(p, &m, &u);
            if (!legal) continue;
            *out = m;
            return sq;
        }
    }
    return -1;
}

int see_replay(Position *p, int to) {
    if (to < 0 || to > 63) return 0;
    if (!p->board[to]) return 0; /* not a capture */

    int seq[34];
    int n = 0;
    Move made[34];
    Undo undos[34];
    int nmade = 0;

    seq[0] = SEEVAL[PT(p->board[to])];

    int first = 1;
    for (;;) {
        /* least valuable legal attacker, from the move generator, with the
           legality test done by making and unmaking on the real position
           rather than on a copy */
        Move list[MAX_MOVES];
        int nm = gen_moves(p, list);
        int side = p->side;
        int best = -1, bestv = 1 << 30;
        for (int i = 0; i < nm; i++) {
            if (list[i].to != to) continue;
            int from = p->board[list[i].from];
            if (!from) continue;
            int v = SEEVAL[PT(from)];
            if (v >= bestv) continue;
            Undo u;
            make_move(p, &list[i], &u);
            int legal = !in_check(p, side);
            unmake_move(p, &list[i], &u);
            if (!legal) continue;
            bestv = v;
            best = i;
        }
        if (best < 0) {
            if (first) return 0;
            break;
        }
        first = 0;
        if (n >= 30) break;
#ifdef SEE_TRACE
        fprintf(stderr, "  replay take from %d side %d\n", list[best].from, p->side);
#endif
        int mover = p->board[list[best].from];
        int promo = list[best].promo;
        make_move(p, &list[best], &undos[nmade]);
        made[nmade++] = list[best];
        n++;
        seq[n] = promo ? SEEVAL[promo] : SEEVAL[PT(mover)];
        if (PT(mover) == KING) break;
    }
    for (int k = nmade - 1; k >= 0; k--) unmake_move(p, &made[k], &undos[k]);
    n--;

    int s = 0;
    for (int k = n; k >= 1; k--) {
        s = seq[k] - s;
        if (s < 0) s = 0;
    }
    return seq[0] - s;
}

/* ------------------------------------------------------------------------- */
/* Attack-table version. This is what the search calls.
 *
 * Instead of generating moves, it asks the position directly which pieces
 * attack `to`: pawn, knight and king sources are fixed offsets, sliders are
 * found by walking the eight rays out of the square until the first piece that
 * has not already been used in the exchange. Squares already used are treated
 * as empty, and so is `to` itself, which is what reveals x-ray attackers behind
 * the piece that was just captured.
 *
 * Approximation, chosen deliberately: there is no pin detection. An attacker
 * that is pinned to its own king is counted as a real attacker, and a king is
 * allowed to capture into an attacked square. Both errors make the evaluation
 * think an exchange continues when it legally would not. That is a heuristic
 * error, not a soundness one: a rare false positive makes the search examine a
 * capture it could have pruned, which costs nodes, not correctness. The cost of
 * the alternative is a legality test (make, test for check, unmake) on every
 * attacker at every ply of every exchange, which is most of what made the
 * replay version expensive.
 *
 * Conventions kept identical to see_replay() and see_slow():
 *   - the first capture is forced, every later one may be declined;
 *   - a pawn capturing to the last rank is worth the piece it promotes to;
 *   - a king capture ends the sequence, since nothing may capture a king;
 *   - a square with no piece on it returns 0, so en passant captures (whose
 *     victim stands on another square) evaluate to 0 as they always have.
 */

/* first piece on each of the eight rays out of `to`, ignoring used squares, or
 * -1. Direction index: 0 N, 1 NE, 2 E, 3 SE, 4 S, 5 SW, 6 W, 7 NW, so odd
 * directions are diagonals and even ones are ranks and files. */
static void see_rays(const Position *p, const unsigned char *gone, int to, int *blk) {
    static const int df[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int dr[8] = {1, 1, 0, -1, -1, -1, 0, 1};
    int f0 = file_of(to), r0 = rank_of(to);
    for (int d = 0; d < 8; d++) {
        blk[d] = -1;
        int f = f0 + df[d], r = r0 + dr[d];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            int sq = r * 8 + f;
            if ((!gone || !gone[sq]) && p->board[sq]) { blk[d] = sq; break; }
            f += df[d];
            r += dr[d];
        }
    }
}

/* least valuable attacker of `to` for `side`, or -1. Sets *out_promo when the
 * attacker is a pawn stepping onto the last rank. */
static int see_attacker(const Position *p, const unsigned char *gone, int to, int side, int *out_promo) {
    int f = file_of(to), r = rank_of(to);
    *out_promo = 0;

    /* pawns: a white pawn attacking `to` stands one rank below it */
    int pr = r + (side == WHITE ? -1 : 1);
    if (pr >= 0 && pr < 8) {
        for (int k = -1; k <= 1; k += 2) {
            int ff = f + k;
            if (ff < 0 || ff > 7) continue;
            int sq = pr * 8 + ff;
            int pc = p->board[sq];
            if (!pc || gone[sq] || PCCOL(pc) != side || PT(pc) != PAWN) continue;
            if (r == (side == WHITE ? 7 : 0)) *out_promo = QUEEN;
            return sq;
        }
    }

    /* knights */
    static const int ndf[8] = {1, 2, 2, 1, -1, -2, -2, -1};
    static const int ndr[8] = {2, 1, -1, -2, -2, -1, 1, 2};
    for (int k = 0; k < 8; k++) {
        int ff = f + ndf[k], rr = r + ndr[k];
        if (ff < 0 || ff > 7 || rr < 0 || rr > 7) continue;
        int sq = rr * 8 + ff;
        int pc = p->board[sq];
        if (pc && !gone[sq] && PCCOL(pc) == side && PT(pc) == KNIGHT) return sq;
    }

    /* sliders, cheapest type first so the least valuable attacker wins */
    int blk[8];
    see_rays(p, gone, to, blk);
    for (int t = BISHOP; t <= QUEEN; t++) {
        for (int d = 0; d < 8; d++) {
            int sq = blk[d];
            if (sq < 0) continue;
            int pc = p->board[sq];
            if (!pc || PCCOL(pc) != side) continue;
            int pt = PT(pc);
            if (t == BISHOP && (pt != BISHOP || !(d & 1))) continue;
            if (t == ROOK && (pt != ROOK || (d & 1))) continue;
            if (t == QUEEN && pt != QUEEN) continue;
            return sq;
        }
    }

    /* king */
    for (int df2 = -1; df2 <= 1; df2++) {
        for (int dr2 = -1; dr2 <= 1; dr2++) {
            if (!df2 && !dr2) continue;
            int ff = f + df2, rr = r + dr2;
            if (ff < 0 || ff > 7 || rr < 0 || rr > 7) continue;
            int sq = rr * 8 + ff;
            int pc = p->board[sq];
            if (pc && !gone[sq] && PCCOL(pc) == side && PT(pc) == KING) return sq;
        }
    }
    return -1;
}

int see_approx(Position *p, int to) {
    if (to < 0 || to > 63) return 0;
    if (!p->board[to]) return 0; /* not a capture */

    unsigned char gone[64];
    for (int i = 0; i < 64; i++) gone[i] = 0;
    gone[to] = 1; /* the victim has left the square */

    int seq[34];
    int n = 0;
    seq[0] = SEEVAL[PT(p->board[to])];

    int side = p->side;
    int first = 1;
    for (;;) {
        int promo = 0;
        int from = see_attacker(p, gone, to, side, &promo);
        if (from < 0) {
            if (first) return 0; /* no attacker at all: not a real capture */
            break;
        }
        first = 0;
        if (n >= 30) break;

        int attacker = p->board[from];
        n++;
        seq[n] = promo ? SEEVAL[promo] : SEEVAL[PT(attacker)];
#ifdef SEE_TRACE
        fprintf(stderr, "  take from %d side %d val %d\n", from, side, seq[n]);
#endif
        gone[from] = 1;
        side ^= 1;
        if (PT(attacker) == KING) break; /* nothing may capture a king */
    }
    n--; /* the last piece placed on the square was never captured */

    int s = 0;
    for (int k = n; k >= 1; k--) {
        s = seq[k] - s;
        if (s < 0) s = 0;
    }
    return seq[0] - s;
}

/* ------------------------------------------------------------------------- */
/* Exact version on attack tables. This is what the search calls.
 *
 * Same ray-and-offset search for attackers as see_approx(), but every candidate
 * capture is tested for legality before it is used: the capture is made on the
 * real position, the mover's own king is tested for check, and the move is taken
 * back. That one test covers both of the approximations the fast version had:
 *
 *   - a defender pinned against its own king cannot legally recapture, so it is
 *     rejected and the next cheapest attacker is tried instead;
 *   - a side that is in check cannot answer with an arbitrary recapture, so a
 *     move that leaves its king in check is rejected the same way.
 *
 * What is still saved against see_replay() is the move generator: this version
 * never generates the move list, it looks only at the pieces that actually
 * attack the square, and it pays one make/unmake plus one check test per
 * candidate rather than a full move generation plus a legality test per
 * candidate move that lands on the square.
 *
 * Slider detail: only the first piece on a ray can attack the square, so if that
 * piece turns out to be pinned there is no attacker further along that ray - the
 * pinned piece is still standing there and blocks it.
 */

static int see_legal(Position *p, int from, int to, int side, int promo) {
    Move m;
    m.from = from;
    m.to = to;
    m.promo = promo;
    m.flags = FLAG_CAP;
    Undo u;
    make_move(p, &m, &u);
    int legal = !in_check(p, side);
    unmake_move(p, &m, &u);
    return legal;
}

/* least valuable *legal* attacker of `to` for `side`, or -1; *out_move is filled
 * in when one is found */
static int see_attacker_legal(Position *p, int to, int side, Move *out_move) {
    int f = file_of(to), r = rank_of(to);

    /* pawns */
    int pr = r + (side == WHITE ? -1 : 1);
    if (pr >= 0 && pr < 8) {
        for (int k = -1; k <= 1; k += 2) {
            int ff = f + k;
            if (ff < 0 || ff > 7) continue;
            int sq = pr * 8 + ff;
            int pc = p->board[sq];
            if (!pc || PCCOL(pc) != side || PT(pc) != PAWN) continue;
            int promo = (r == (side == WHITE ? 7 : 0)) ? QUEEN : 0;
            if (!see_legal(p, sq, to, side, promo)) continue;
            out_move->from = sq; out_move->to = to; out_move->promo = promo;
            out_move->flags = FLAG_CAP;
            return sq;
        }
    }

    /* knights */
    static const int ndf[8] = {1, 2, 2, 1, -1, -2, -2, -1};
    static const int ndr[8] = {2, 1, -1, -2, -2, -1, 1, 2};
    for (int k = 0; k < 8; k++) {
        int ff = f + ndf[k], rr = r + ndr[k];
        if (ff < 0 || ff > 7 || rr < 0 || rr > 7) continue;
        int sq = rr * 8 + ff;
        int pc = p->board[sq];
        if (!pc || PCCOL(pc) != side || PT(pc) != KNIGHT) continue;
        if (!see_legal(p, sq, to, side, 0)) continue;
        out_move->from = sq; out_move->to = to; out_move->promo = 0;
        out_move->flags = FLAG_CAP;
        return sq;
    }

    /* sliders, cheapest type first */
    int blk[8];
    see_rays(p, NULL, to, blk); /* no used squares: the board itself is current */
    for (int t = BISHOP; t <= QUEEN; t++) {
        for (int d = 0; d < 8; d++) {
            int sq = blk[d];
            if (sq < 0) continue;
            int pc = p->board[sq];
            if (!pc || PCCOL(pc) != side) continue;
            int pt = PT(pc);
            if (t == BISHOP && (pt != BISHOP || !(d & 1))) continue;
            if (t == ROOK && (pt != ROOK || (d & 1))) continue;
            if (t == QUEEN && pt != QUEEN) continue;
            if (!see_legal(p, sq, to, side, 0)) continue;
            out_move->from = sq; out_move->to = to; out_move->promo = 0;
            out_move->flags = FLAG_CAP;
            return sq;
        }
    }

    /* king */
    for (int df2 = -1; df2 <= 1; df2++) {
        for (int dr2 = -1; dr2 <= 1; dr2++) {
            if (!df2 && !dr2) continue;
            int ff = f + df2, rr = r + dr2;
            if (ff < 0 || ff > 7 || rr < 0 || rr > 7) continue;
            int sq = rr * 8 + ff;
            int pc = p->board[sq];
            if (!pc || PCCOL(pc) != side || PT(pc) != KING) continue;
            if (!see_legal(p, sq, to, side, 0)) continue;
            out_move->from = sq; out_move->to = to; out_move->promo = 0;
            out_move->flags = FLAG_CAP;
            return sq;
        }
    }
    return -1;
}

extern unsigned long long g_c_see;
int see(Position *p, int to) {
    g_c_see++;
    if (to < 0 || to > 63) return 0;
    if (!p->board[to]) return 0; /* not a capture */

    int seq[34];
    int n = 0;
    Move made[34];
    Undo undos[34];
    int nmade = 0;

    seq[0] = SEEVAL[PT(p->board[to])];

    int side = p->side;
    int first = 1;
    for (;;) {
        Move m;
        int from = see_attacker_legal(p, to, side, &m);
        if (from < 0) {
            if (first) return 0; /* no legal attacker at all: not a real capture */
            break;
        }
        first = 0;
        if (n >= 30) break;

        int mover = p->board[from];
        make_move(p, &m, &undos[nmade]);
        made[nmade++] = m;
        n++;
        seq[n] = SEEVAL[PT(p->board[to])]; /* what now stands on the square */
        side ^= 1;
        if (PT(mover) == KING) break; /* nothing may capture a king */
    }
    for (int k = nmade - 1; k >= 0; k--) unmake_move(p, &made[k], &undos[k]);
    n--; /* the last piece placed on the square was never captured */

    int s = 0;
    for (int k = n; k >= 1; k--) {
        s = seq[k] - s;
        if (s < 0) s = 0;
    }
    return seq[0] - s;
}
