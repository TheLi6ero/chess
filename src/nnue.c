#include "chess.h"
#include <string.h>
#include <stdio.h>
#include <time.h>

/* Value-only network trained by distillation: 768 -> 64 -> 64 -> 1.
   Inputs are 12 piece types x 64 squares (white POV, binary).
   int8 weights, int32 accumulation. Inference is a sum over the ~32 occupied
   squares for layer 1 (the NNUE trick), then two small dense layers. */

/* Cost measurement of a widened net. -DNNUE_SYNTH replaces the trained weights
   with pseudo-random ones at the shape given by NN_SYN_H1 and NN_SYN_H2, because
   the numbers being measured are timings and the values do not affect them.
   -DNN_TWO_PERSP feeds layer two from both accumulators, which is the standard
   arrangement, so its input is 2 * NN_H1 rather than NN_H1. */
#ifdef NNUE_SYNTH
#define NN_H1 NN_SYN_H1
#define NN_H2 NN_SYN_H2
#define NN_SH2 2
#define NN_SCALE 0.0006519642f
#ifndef NN_TWO_PERSP
#define NN_TWO_PERSP 0
#endif
#define NN_IN2 (NN_TWO_PERSP ? (2 * NN_H1) : NN_H1)
static signed char nn_w1_syn[768 * NN_H1];
static int16_t nn_w2_syn[NN_IN2 * NN_H2];
static int nn_b1_syn[NN_H1];
static int nn_b2_syn[NN_H2];
static signed char nn_w3_syn[NN_H2];
static int nn_b3_syn = 1;
#define nn_w1 nn_w1_syn
#define nn_w2_16 nn_w2_syn
#define nn_b1 nn_b1_syn
#define nn_b2 nn_b2_syn
#define nn_w3 nn_w3_syn
#define nn_b3 nn_b3_syn
static int nn_syn_ready = 0;
static void nn_synth_init(void) {
    uint32_t r = 0x1234567u;
    if (nn_syn_ready) return;
    nn_syn_ready = 1;
    for (int i = 0; i < 768 * NN_H1; i++) { r = r * 1664525u + 1013904223u; nn_w1_syn[i] = (signed char)((int)((r >> 16) & 63) - 32); }
    for (int i = 0; i < NN_IN2 * NN_H2; i++) { r = r * 1664525u + 1013904223u; nn_w2_syn[i] = (int16_t)((int)((r >> 16) & 1023) - 512); }
    for (int i = 0; i < NN_H1; i++) { r = r * 1664525u + 1013904223u; nn_b1_syn[i] = (int)((r >> 16) & 255) - 128; }
    for (int i = 0; i < NN_H2; i++) { r = r * 1664525u + 1013904223u; nn_b2_syn[i] = (int)((r >> 16) & 1023) - 512; }
    for (int i = 0; i < NN_H2; i++) { r = r * 1664525u + 1013904223u; nn_w3_syn[i] = (signed char)((int)((r >> 16) & 63) - 32); }
}
#elif defined(NNUE_V2)
#ifdef NNUE_STATS
unsigned long long g_nn_push_total = 0, g_nn_king_push = 0, g_nn_king_bucket_change = 0, g_nn_rebuild = 0;
static int nn_stats_reg = 0;
static void nnue_stats_at_exit(void) {
    fprintf(stderr, "NNUE_STATS push %llu king %llu king_bucket_change %llu rebuild %llu\n",
            g_nn_push_total, g_nn_king_push, g_nn_king_bucket_change, g_nn_rebuild);
}
#endif

#include "nnue_weights_v2.h"
#define NN_IN2 (NN_TWO_PERSP ? (2 * NN_H1) : NN_H1)
#else
#include "nnue_weights.h"
#define NN_IN2 NN_H1
#endif

int g_use_nnue = 0;
unsigned long long nn_eval_calls = 0;   /* how often the evaluation is entered */

/* King buckets multiply the first-layer table by NN_BUCKETS. The bucket is the
   perspective's own king, mirrored for black so "own half" means the same for
   both colours, masked by NN_BUCKETS-1 so a value of 1 is the plain net. The
   bucket is part of the accumulator's identity: when a king moves, that
   perspective's accumulator belongs to a different bucket and is rebuilt rather
   than patched. */
#ifndef NN_BUCKETS
#define NN_BUCKETS 1
#endif
static __thread int nn_bkt[2][MAX_PLY + 1];
static __thread unsigned char nn_valid[2][MAX_PLY + 1];

static int nn_ksq(const Position *p, int persp) {
    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (pc && PT(pc) == KING && PCCOL(pc) == persp) return sq;
    }
    return -1;
}

static int nn_bucket(int persp, int ksq) {
    if (ksq < 0) return 0;
    int s = (persp == WHITE) ? ksq : (ksq ^ 56);
    return (((s & 7) >= 4 ? 1 : 0) + (((s >> 3) >= 4) ? 2 : 0)) & (NN_BUCKETS - 1);
}

#ifdef NNUE_CHECK
static int dbg_from[8], dbg_to[8], dbg_flags[8], dbg_promo[8], dbg_i = 0;
#endif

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

static __thread int16_t nn_acc[2][MAX_PLY + 1][NN_H1];
static __thread int nn_sp = 0;
static __thread int nn_ready = 0;

static int nn_feat_row(int persp, int pc, int sq, int bkt) {
    int own = (PCCOL(pc) == persp) ? 0 : 6;
    int s = (persp == WHITE) ? sq : (sq ^ 56);
    return (bkt * NN_IN + (own + (PT(pc) - 1)) * 64 + s) * NN_H1;
}

#ifdef NNUE_AVX2
#include <immintrin.h>
#endif

/* The two hot paths, each with a scalar and an AVX2 form selected at compile
   time by -DNNUE_AVX2. Integer arithmetic throughout, so the two forms are
   bit-identical by construction and the gate checks that they are. */

static void nn_add(int16_t *acc, int persp, int pc, int sq, int sign, int bkt) {
    const signed char *row = &nn_w1[nn_feat_row(persp, pc, sq, bkt)];
#ifdef NNUE_AVX2
    int j = 0;
    for (; j + 16 <= NN_H1; j += 16) {
        __m128i b = _mm_loadu_si128((const __m128i *)(row + j));
        __m256i w = _mm256_cvtepi8_epi16(b);
        __m256i a = _mm256_loadu_si256((const __m256i *)(acc + j));
        a = sign > 0 ? _mm256_add_epi16(a, w) : _mm256_sub_epi16(a, w);
        _mm256_storeu_si256((__m256i *)(acc + j), a);
    }
    for (; j < NN_H1; j++) acc[j] += sign > 0 ? row[j] : -row[j];
#else
    if (sign > 0) for (int j = 0; j < NN_H1; j++) acc[j] += row[j];
    else          for (int j = 0; j < NN_H1; j++) acc[j] -= row[j];
#endif
}

/* layer two, all NN_H2 outputs. The AVX2 form keeps the activations in
   registers across every output row, since they are reused NN_H2 times. */
static void nn_layer2(const int16_t *h1, int16_t *h2) {
#if defined(NNUE_AVX2) && defined(NN_LAYER2_BLOCK8)
    /* Eight output columns per pass. Eight int32 accumulators plus one
       activation vector and eight weight vectors is seventeen ymm registers
       against sixteen available, so this is expected to spill; it is measured
       rather than assumed. */
    enum { K8 = NN_IN2 / 16 };
    for (int jb = 0; jb < NN_H2; jb += 8) {
        __m256i a[8];
        for (int q = 0; q < 8; q++) a[q] = _mm256_setzero_si256();
        for (int k = 0; k < K8; k++) {
            __m256i x = _mm256_loadu_si256((const __m256i *)(h1 + 16 * k));
            for (int q = 0; q < 8; q++) {
                const int16_t *wq = &nn_w2_16[(jb + q) * NN_IN2];
                a[q] = _mm256_add_epi32(a[q], _mm256_madd_epi16(
                    _mm256_loadu_si256((const __m256i *)(wq + 16 * k)), x));
            }
        }
        for (int q = 0; q < 8; q++) {
            __m128i lo = _mm256_castsi256_si128(a[q]);
            __m128i hi = _mm256_extracti128_si256(a[q], 1);
            __m128i t = _mm_add_epi32(lo, hi);
            t = _mm_hadd_epi32(t, t);
            t = _mm_hadd_epi32(t, t);
            int32_t sum = _mm_cvtsi128_si32(t) + nn_b2[jb + q];
            h2[jb + q] = sum > 0 ? (int16_t)(sum >> NN_SH2) : 0;
        }
    }
#elif defined(NNUE_AVX2) && !defined(NN_LAYER2_BLOCK4_OFF)
    /* Four output columns per pass. The activations are streamed once per
       chunk and reused by all four columns, so the inner loop issues five loads
       per 64 MACs instead of eight: one activation load and four weight loads,
       against two loads for every 16 MACs in the single-column form. The
       accumulation order per column is unchanged, so the result is bit
       identical to the unblocked version. */
    enum { K = NN_IN2 / 16 };
    for (int jb = 0; jb < NN_H2; jb += 4) {
        const int16_t *w0 = &nn_w2_16[(jb + 0) * NN_IN2];
        const int16_t *w1 = &nn_w2_16[(jb + 1) * NN_IN2];
        const int16_t *w2p = &nn_w2_16[(jb + 2) * NN_IN2];
        const int16_t *w3 = &nn_w2_16[(jb + 3) * NN_IN2];
        __m256i a0 = _mm256_setzero_si256(), a1 = _mm256_setzero_si256();
        __m256i a2 = _mm256_setzero_si256(), a3 = _mm256_setzero_si256();
        for (int k = 0; k < K; k++) {
            __m256i x = _mm256_loadu_si256((const __m256i *)(h1 + 16 * k));
            a0 = _mm256_add_epi32(a0, _mm256_madd_epi16(_mm256_loadu_si256((const __m256i *)(w0 + 16 * k)), x));
            a1 = _mm256_add_epi32(a1, _mm256_madd_epi16(_mm256_loadu_si256((const __m256i *)(w1 + 16 * k)), x));
            a2 = _mm256_add_epi32(a2, _mm256_madd_epi16(_mm256_loadu_si256((const __m256i *)(w2p + 16 * k)), x));
            a3 = _mm256_add_epi32(a3, _mm256_madd_epi16(_mm256_loadu_si256((const __m256i *)(w3 + 16 * k)), x));
        }
        __m256i acc[4] = { a0, a1, a2, a3 };
        for (int q = 0; q < 4; q++) {
            __m128i lo = _mm256_castsi256_si128(acc[q]);
            __m128i hi = _mm256_extracti128_si256(acc[q], 1);
            __m128i t = _mm_add_epi32(lo, hi);
            t = _mm_hadd_epi32(t, t);
            t = _mm_hadd_epi32(t, t);
            int32_t sum = _mm_cvtsi128_si32(t) + nn_b2[jb + q];
            h2[jb + q] = sum > 0 ? (int16_t)(sum >> NN_SH2) : 0;
        }
    }
#elif defined(NNUE_AVX2)
    enum { K = NN_IN2 / 16 };
    __m256i xv[K];
    for (int k = 0; k < K; k++) xv[k] = _mm256_loadu_si256((const __m256i *)(h1 + 16 * k));
    for (int j = 0; j < NN_H2; j++) {
        const int16_t *w = &nn_w2_16[j * NN_IN2];
        __m256i acc = _mm256_setzero_si256();
        for (int k = 0; k < K; k++) {
            __m256i wv = _mm256_loadu_si256((const __m256i *)(w + 16 * k));
            acc = _mm256_add_epi32(acc, _mm256_madd_epi16(wv, xv[k]));
        }
        __m128i lo = _mm256_castsi256_si128(acc);
        __m128i hi = _mm256_extracti128_si256(acc, 1);
        __m128i t = _mm_add_epi32(lo, hi);
        t = _mm_hadd_epi32(t, t);
        t = _mm_hadd_epi32(t, t);
        int32_t sum = _mm_cvtsi128_si32(t) + nn_b2[j];
        h2[j] = sum > 0 ? (int16_t)(sum >> NN_SH2) : 0;
    }
#else
    for (int j = 0; j < NN_H2; j++) {
        const int16_t *w = &nn_w2_16[j * NN_IN2];
        int32_t s = nn_b2[j];
        for (int i = 0; i < NN_IN2; i++) s += (int32_t)w[i] * (int32_t)h1[i];
        h2[j] = s > 0 ? (int16_t)(s >> NN_SH2) : 0;
    }
#endif
}

static void nn_full(int persp, const Position *p, int16_t *acc, int bkt) {
    for (int j = 0; j < NN_H1; j++) acc[j] = (int16_t)nn_b1[j];
    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc) continue;
        nn_add(acc, persp, pc, sq, +1, bkt);
    }
}

/* rebuild any perspective whose bucket is stale, which happens after a king
   move; the eval path calls this so a rebuild costs one accumulator, not a ply */
static void nn_ensure(const Position *p) {
    for (int persp = 0; persp < 2; persp++) {
        if (nn_valid[persp][nn_sp]) continue;
        int b = nn_bucket(persp, nn_ksq(p, persp));
#ifdef NNUE_STATS
        g_nn_rebuild++;
#endif
        nn_full(persp, p, nn_acc[persp][nn_sp], b);
        nn_bkt[persp][nn_sp] = b;
        nn_valid[persp][nn_sp] = 1;
    }
}

void nnue_sync(const Position *p) {
#ifdef NNUE_SYNTH
    nn_synth_init();
#endif
    nn_sp = 0;
    if (!g_use_nnue) { nn_ready = 0; return; }
    for (int persp = 0; persp < 2; persp++) {
        nn_bkt[persp][0] = nn_bucket(persp, nn_ksq(p, persp));
        nn_full(persp, p, nn_acc[persp][0], nn_bkt[persp][0]);
        nn_valid[persp][0] = 1;
    }
    nn_ready = 1;
}

void nnue_push(const Move *m, const Undo *u) {
    if (!nn_ready) return;
#ifdef NNUE_STATS
    if (!nn_stats_reg) { atexit(nnue_stats_at_exit); nn_stats_reg = 1; }
    g_nn_push_total++;
#endif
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
#ifdef NNUE_STATS
        if (PT(pc) == KING && side == persp) {
            g_nn_king_push++;
            if (nn_bucket(persp, m->to) != nn_bkt[persp][nn_sp]) g_nn_king_bucket_change++;
        }
#endif
        /* A stale parent makes the child stale. Beyond that, a king move only
           makes the accumulator stale when it changes the bucket the feature
           rows are indexed by: with NN_BUCKETS at 1 the bucket never changes,
           so a king move is remove-one, add-one like any other move and the
           rebuild is wasted work. This is the default path; -DNO_KING_REBUILD
           restores the rebuild. */
        if (!nn_valid[persp][nn_sp]) {
            nn_valid[persp][nn_sp + 1] = 0;
            nn_bkt[persp][nn_sp + 1] = 0;
            continue;
        }
#ifndef NO_KING_REBUILD
        if (PT(pc) == KING && side == persp &&
            nn_bucket(persp, m->to) != nn_bkt[persp][nn_sp]) {
            nn_valid[persp][nn_sp + 1] = 0;
            nn_bkt[persp][nn_sp + 1] = 0;
            continue;
        }
#else
        if (PT(pc) == KING && side == persp) {
            nn_valid[persp][nn_sp + 1] = 0;
            nn_bkt[persp][nn_sp + 1] = 0;
            continue;
        }
#endif
        int b = nn_bkt[persp][nn_sp];
        memcpy(dst, nn_acc[persp][nn_sp], sizeof(int16_t) * NN_H1);
        nn_add(dst, persp, pc, m->from, -1, b);
        if (cap) nn_add(dst, persp, cap, capSq, -1, b);
        nn_add(dst, persp, newpc, m->to, +1, b);
        if (rookFrom >= 0) {
            nn_add(dst, persp, rook, rookFrom, -1, b);
            nn_add(dst, persp, rook, rookTo, +1, b);
        }
        nn_bkt[persp][nn_sp + 1] = b;
        nn_valid[persp][nn_sp + 1] = 1;
    }
    nn_sp++;
#ifdef NNUE_CHECK
    dbg_from[dbg_i & 7] = m->from; dbg_to[dbg_i & 7] = m->to;
    dbg_flags[dbg_i & 7] = m->flags; dbg_promo[dbg_i & 7] = m->promo; dbg_i++;
#endif
}

void nnue_push_null(void) {
    if (!nn_ready) return;
    if (nn_sp >= MAX_PLY) { nn_ready = 0; return; }
    for (int persp = 0; persp < 2; persp++) {
        memcpy(nn_acc[persp][nn_sp + 1], nn_acc[persp][nn_sp], sizeof(int16_t) * NN_H1);
        nn_valid[persp][nn_sp + 1] = nn_valid[persp][nn_sp];
        nn_bkt[persp][nn_sp + 1] = nn_bkt[persp][nn_sp];
    }
    nn_sp++;
}

/* A caller that walks a copy of the position (build_pv does) pushes deltas that
   nothing pops, which leaves the stack pointing at the wrong position for every
   eval after it. These let it save and restore the depth explicitly. */
int nnue_mark(void) { return nn_ready ? nn_sp : -1; }
void nnue_release(int m) { if (nn_ready && m >= 0 && m <= nn_sp) nn_sp = m; }

void nnue_pop(void) {
    if (nn_ready && nn_sp > 0) nn_sp--;
}

/* gate: incremental state against a fresh full recompute, both perspectives */
int nnue_gate(const Position *p) {
    if (!nn_ready) return 0;
    int16_t ref[NN_H1];
    nn_ensure(p);
    for (int persp = 0; persp < 2; persp++) {
        nn_full(persp, p, ref, nn_bkt[persp][nn_sp]);
        if (memcmp(ref, nn_acc[persp][nn_sp], sizeof(int16_t) * NN_H1) != 0) return 0;
    }
    return 1;
}

#ifdef NNUE_CHECK
int nn_check_fail = 0, nn_check_total = 0, nn_check_ready0 = 0;
#endif

int evaluate_nnue(const Position *p) {
    nn_eval_calls++;
#ifdef NNUE_CHECK
    nn_check_total++;
    if (!nn_ready) {
        nn_check_ready0++;
        if (nn_check_ready0 <= 3) fprintf(stderr, "NNUE_CHECK not ready at eval %d side %d\n", nn_check_total, p->side);
    } else {
        int16_t ref[NN_H1];
        nn_ensure(p);
        for (int persp = 0; persp < 2; persp++) {
            nn_full(persp, p, ref, nn_bkt[persp][nn_sp]);
            if (memcmp(ref, nn_acc[persp][nn_sp], sizeof(int16_t) * NN_H1) != 0) {
                nn_check_fail++;
                if (nn_check_fail <= 3) {
                    fprintf(stderr, "NNUE_CHECK mismatch eval %d key %016llx side %d persp %d sp %d\n",
                            nn_check_total, (unsigned long long)p->key, p->side, persp, nn_sp);
                    for (int sq = 63; sq >= 0; sq--)
                        fprintf(stderr, "%02x%s", p->board[sq], (sq & 7) == 0 ? "\n" : " ");
                    fprintf(stderr, "  last pushes:");
                    for (int k = 7; k >= 0; k--) {
                        int j = (dbg_i - 1 - k) & 7;
                        fprintf(stderr, " [%d->%d f%d p%d]", dbg_from[j], dbg_to[j], dbg_flags[j], dbg_promo[j]);
                    }
                    fprintf(stderr, "\n");
                }
                break;
            }
        }
    }
#endif
    int16_t local[NN_H1];
    const int16_t *acc;
    if (nn_ready) {
        nn_ensure(p);
        acc = nn_acc[0][nn_sp];
    } else {
        nn_full(WHITE, p, local, nn_bucket(WHITE, nn_ksq(p, WHITE)));
        acc = local;
    }

    int16_t h1[NN_IN2];
    int16_t fb_own[NN_H1], fb_opp[NN_H1];
#if NN_TWO_PERSP
    /* standard arrangement: the side to move's own perspective first, then the
       opponent's, and the score is then already from the side to move */
    {
        const int16_t *own, *opp;
        if (nn_ready) { own = nn_acc[p->side][nn_sp]; opp = nn_acc[p->side ^ 1][nn_sp]; }
        else {
            /* the fallback has to rebuild both perspectives: using the white one
               for both halves is simply a wrong evaluation when black is to move */
            nn_full(p->side, p, fb_own, nn_bucket(p->side, nn_ksq(p, p->side)));
            nn_full(p->side ^ 1, p, fb_opp, nn_bucket(p->side ^ 1, nn_ksq(p, p->side ^ 1)));
            own = fb_own; opp = fb_opp;
        }
        for (int j = 0; j < NN_H1; j++) h1[j] = own[j] > 0 ? own[j] : 0;
        for (int j = 0; j < NN_H1; j++) h1[NN_H1 + j] = opp[j] > 0 ? opp[j] : 0;
    }
#else
    for (int j = 0; j < NN_H1; j++) h1[j] = acc[j] > 0 ? acc[j] : 0;
#endif

    int16_t h2[NN_H2];
    nn_layer2(h1, h2);

    int32_t o = nn_b3;
    for (int j = 0; j < NN_H2; j++) o += (int32_t)nn_w3[j] * (int32_t)h2[j];

#ifdef NNUE_DEBUG
    fprintf(stderr, "DBG h1[0..3] %d %d %d %d  h2[0..3] %d %d %d %d  o %d\n",
            h1[0], h1[1], h1[2], h1[3], h2[0], h2[1], h2[2], h2[3], (int)o);
#endif
    int cp = (int)((double)o * NN_SCALE);
#if NN_TWO_PERSP
    return cp;   /* already side-to-move relative */
#else
    return (p->side == WHITE) ? cp : -cp;
#endif
}

double bench_layer2(int iterations) {
    static int16_t h1[NN_H1], h2[NN_H2];
    for (int i = 0; i < NN_H1; i++) h1[i] = (int16_t)(i * 7 - 100);
    struct timespec t0, t1;
    long sink = 0;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iterations; i++) {
        nn_layer2(h1, h2);
        sink += h2[i & (NN_H2 - 1)];
        if (sink == 123456789) printf(" ");
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
    if (sink == 123456789) printf(" ");
    return ns / iterations;
}

double bench_clamp(int iterations) {
    /* the accumulator read and the ReLU that turns it into the layer-2 input:
       the part of an evaluation that is not arithmetic but memory */
    static int16_t h1[NN_IN2];
    int16_t *acc = nn_acc[0][nn_sp];
    struct timespec t0, t1;
    long sink = 0;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iterations; i++) {
        for (int j = 0; j < NN_H1; j++) h1[j] = acc[j] > 0 ? acc[j] : 0;
        for (int j = 0; j < NN_H1; j++) h1[NN_H1 + j] = acc[j] > 0 ? acc[j] : 0;
        sink += h1[i & (2 * NN_H1 - 1)];
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
    if (sink == 123456789) printf(" ");
    return ns / iterations;
}

double bench_output(int iterations) {
    /* the output layer alone: NN_H2 multiplies and a bias */
    static int16_t h2[NN_H2];
    for (int i = 0; i < NN_H2; i++) h2[i] = (int16_t)(i * 13 - 40);
    struct timespec t0, t1;
    long sink = 0;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iterations; i++) {
        int32_t o = nn_b3;
        for (int j = 0; j < NN_H2; j++) o += (int32_t)nn_w3[j] * (int32_t)h2[j];
        sink += o;
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
    if (sink == 123456789) printf(" ");
    return ns / iterations;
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