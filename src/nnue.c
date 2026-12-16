#include "chess.h"
#include <string.h>
#include <time.h>

/* Value-only network trained by distillation: 768 -> 64 -> 64 -> 1.
   Inputs are 12 piece types x 64 squares (white POV, binary).
   int8 weights, int32 accumulation. Inference is a sum over the ~32 occupied
   squares for layer 1 (the NNUE trick), then two small dense layers. */

#include "nnue_weights.h"

int g_use_nnue = 0;

int evaluate_nnue(const Position *p) {
    int16_t acc[NN_H1];
    for (int j = 0; j < NN_H1; j++) acc[j] = (int16_t)nn_b1[j];

    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc) continue;
        int idx = (PCCOL(pc) == WHITE ? 0 : 6) + (PT(pc) - 1);
        const signed char *row = &nn_w1[(idx * 64 + sq) * NN_H1];
        for (int j = 0; j < NN_H1; j++) acc[j] += row[j];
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
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iterations; i++) {
        sink += which ? evaluate(p) : evaluate_nnue(p);
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
    if (sink == 123456789) printf(" ");
    return ns / iterations;
}
