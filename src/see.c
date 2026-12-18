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
/* Fast version. Same answer as see_slow(), reached without copying the board
 * and without generating every move: it looks for the attackers of the square
 * directly, makes and unmakes on the real position, and stops the sequence as
 * soon as neither side can improve on what is already secured.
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

int see(Position *p, int to) {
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
