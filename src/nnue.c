#include "chess.h"
#include <string.h>
#include <time.h>

/* Value-only network trained by distillation: 768 -> 64 -> 64 -> 1.
   Inputs are 12 piece types x 64 squares (white POV, binary).
   int8 weights, int32 accumulation. Inference is a sum over the ~32 occupied
   squares for layer 1 (the NNUE trick), then two small dense layers. */

#include "nnue_weights.h"

int g_use_nnue = 0;

/* Incremental accumulator. One accumulator per side, held on a stack indexed by
   ply: make_move copies the parent's accumulator and applies the delta for the
   squares that changed, unmake_move only moves the stack pointer back, so the
   parent is never rebuilt. The perspective flip is the vertical mirror of the
   square plus the colour swap, so the same weights serve both sides.

   Feature index, unchanged from the full recompute below: piece-major and
   square-minor, row = ((own ? 0 : 6) + pieceType - 1) * 64 + square, times H1.

   The trained weights are white POV, so the score is read from the white
   perspective accumulator. The black one is maintained and gated but not yet
   read: it is there for the widened two-perspective net. */

static int16_t nn_acc[2][MAX_PLY + 1][NN_H1];
static int nn_sp = 0;
static int nn_ready = 0;

static int nn_feat_row(int persp, int pc, int sq) {
    int own = (PCCOL(pc) == persp) ? 0 : 6;
    int s = (persp == WHITE) ? sq : (sq ^ 56);
    return ((own + (PT(pc) - 1)) * 64 + s) * NN_H1;
}

static void nn_add(int16_t *acc, int persp, int pc, int sq, int sign) {
    const signed char *row = &nn_w1[nn_feat_row(persp, pc, sq)];
    if (sign > 0) for (int j = 0; j < NN_H1; j++) acc[j] += row[j];
    else          for (int j = 0; j < NN_H1; j++) acc[j] -= row[j];
}

static void nn_full(int persp, const Position *p, int16_t *acc) {
    for (int j = 0; j < NN_H1; j++) acc[j] = (int16_t)nn_b1[j];
    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc) continue;
        nn_add(acc, persp, pc, sq, +1);
    }
}

void nnue_sync(const Position *p) {
    nn_sp = 0;
    if (!g_use_nnue) { nn_ready = 0; return; }
    nn_full(WHITE, p, nn_acc[0][0]);
    nn_full(BLACK, p, nn_acc[1][0]);
    nn_ready = 1;
}

void nnue_push(const Move *m, const Undo *u) {
    if (!nn_ready) return;
    if (nn_sp >= MAX_PLY) { nn_ready = 0; return; }
    int pc = u->moved;
    int side = PCCOL(pc);
    int newpc = m->promo ? PC(m->promo, side) : pc;
    int capSq = m->to;
    if (m->flags & FLAG_EP) capSq = (side == WHITE) ? m->to - 8 : m->to + 8;
    int cap = u->captured;
    int rookFrom = -1, rookTo = -1, rook = 0;
    if (m->flags & FLAG_CASTLE) {
        switch (m->to) {
            case 6:  rookFrom = 7;  rookTo = 5;  break;
            case 2:  rookFrom = 0;  rookTo = 3;  break;
            case 62: rookFrom = 63; rookTo = 61; break;
            case 58: rookFrom = 56; rookTo = 59; break;
        }
        rook = PC(ROOK, side);
    }
    for (int persp = 0; persp < 2; persp++) {
        int16_t *dst = nn_acc[persp][nn_sp + 1];
        memcpy(dst, nn_acc[persp][nn_sp], sizeof(int16_t) * NN_H1);
        nn_add(dst, persp, pc, m->from, -1);
        if (cap) nn_add(dst, persp, cap, capSq, -1);
        nn_add(dst, persp, newpc, m->to, +1);
        if (rookFrom >= 0) {
            nn_add(dst, persp, rook, rookFrom, -1);
            nn_add(dst, persp, rook, rookTo, +1);
        }
    }
    nn_sp++;
}

void nnue_push_null(void) {
    if (!nn_ready) return;
    if (nn_sp >= MAX_PLY) { nn_ready = 0; return; }
    for (int persp = 0; persp < 2; persp++)
        memcpy(nn_acc[persp][nn_sp + 1], nn_acc[persp][nn_sp], sizeof(int16_t) * NN_H1);
    nn_sp++;
}

void nnue_pop(void) {
    if (nn_ready && nn_sp > 0) nn_sp--;
}

/* gate: incremental state against a fresh full recompute, both perspectives */
int nnue_gate(const Position *p) {
    if (!nn_ready) return 0;
    int16_t ref[NN_H1];
    for (int persp = 0; persp < 2; persp++) {
        nn_full(persp, p, ref);
        if (memcmp(ref, nn_acc[persp][nn_sp], sizeof(int16_t) * NN_H1) != 0) return 0;
    }
    return 1;
}

int evaluate_nnue(const Position *p) {
    int16_t local[NN_H1];
    const int16_t *acc;
    if (nn_ready) {
        acc = nn_acc[0][nn_sp];
    } else {
        nn_full(WHITE, p, local);
        acc = local;
    }

    int16_t h1[NN_H1];
    for (int j = 0; j < NN_H1; j++) h1[j] = acc[j] > 0 ? acc[j] : 0;

    int16_t h2[NN_H2];
    for (int j = 0; j < NN_H2; j++) {
        int32_t s = nn_b2[j];
        const int16_t *row = &nn_w2_16[j * NN_H1];
        for (int i = 0; i < NN_H1; i++) s += (int32_t)row[i] * (int32_t)h1[i];
        h2[j] = s > 0 ? (int16_t)(s >> NN_SH2) : 0;
    }

    int32_t o = nn_b3;
    for (int j = 0; j < NN_H2; j++) o += (int32_t)nn_w3[j] * (int32_t)h2[j];

    int cp = (int)((double)o * NN_SCALE);
    return (p->side == WHITE) ? cp : -cp;
}

double bench_nnue(const Position *p, int iterations, int which) {
    struct timespec t0, t1;
    long sink = 0;
    int saved = g_use_nnue;
    if (!which) { g_use_nnue = 1; nnue_sync(p); }   /* measure the incremental read path */
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iterations; i++) {
        sink += which ? evaluate(p) : evaluate_nnue(p);
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
    g_use_nnue = saved;
    if (sink == 123456789) printf(" ");
    return ns / iterations;
}
