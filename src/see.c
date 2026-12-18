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

int see(const Position *p, int to) {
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
