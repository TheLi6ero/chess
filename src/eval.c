#include "chess.h"
#include <stdlib.h>
#include <math.h>
#include <stdio.h>

/* Hand-written evaluation, written as a linear model over named features so the
   weights can be tuned (Texel style) without touching the feature set. */

static const int VAL[7] = {0, 100, 320, 330, 500, 900, 0};

static int pst[7][64];      /* midgame tables, white's view */
static int pst_king_eg[64];
static int npm_start = 1;   /* non-pawn material at the start position, from VAL */

/* The pawn-structure cache is the default. -DPAWNHASH_OFF restores the inline
   path for a comparison; -DPAWNHASH_VERIFY checks the cached value against the
   inline one on every evaluation, and -DPAWNHASH_STATS reports the hit rate at
   exit. */
#if !defined(PAWNHASH_OFF) && !defined(PAWNHASH)
#define PAWNHASH
#endif

#ifdef PAWNHASH
static void pawn_hash_init(void);
#endif

static int sq_file(int sq) { return sq & 7; }
static int sq_rank(int sq) { return sq >> 3; }
static int cd(int sq) { return abs(2 * sq_file(sq) - 7) + abs(2 * sq_rank(sq) - 7); }

void eval_init(void) {
    for (int sq = 0; sq < 64; sq++) {
        int f = sq_file(sq), r = sq_rank(sq);
        int p = 0;
        if (r >= 1) p += (r - 1) * 6;
        if (f == 3 || f == 4) p += 10;
        else if (f == 2 || f == 5) p += 4;
        if (r == 6) p += 30;
        pst[PAWN][sq] = p;

        pst[KNIGHT][sq] = 24 - 4 * cd(sq);
        pst[BISHOP][sq] = 16 - 3 * cd(sq);
        pst[ROOK][sq] = (r == 6 ? 14 : 0) + (r == 3 ? 4 : 0) - (r == 0 ? 2 : 0);
        pst[QUEEN][sq] = 6 - cd(sq);
        pst[KING][sq] = -6 * r - 4 * abs(2 * f - 7);
        if (sq == 6 || sq == 2) pst[KING][sq] += 22;
        pst_king_eg[sq] = 22 - 4 * cd(sq);
    }
    /* The two castled squares must score the same: the raw edge term leaves c1 at
       +10 and g1 at +2, an 8cp gap with no justification. Set both to their mean. */
    {
        int castled = (pst[KING][2] + pst[KING][6]) / 2;
        pst[KING][2] = castled;
        pst[KING][6] = castled;
    }
    pst[KING][4] = 0;
    /* Phase normalisation: npm counts non-pawn material, so its value at the start
       position is 2*(2N + 2B + 2R + Q). Using a hand-picked divisor below that left
       the phase pinned at 256 until a whole piece was gone, so the endgame king
       table never engaged in normal play. */
    npm_start = 2 * (2 * VAL[KNIGHT] + 2 * VAL[BISHOP] + 2 * VAL[ROOK] + VAL[QUEEN]);
#ifdef PAWNHASH
    pawn_hash_init();
#endif
}

static const int PASSED[8] = {0, 8, 14, 24, 40, 60, 85, 0};
static const int knOff[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
static const int biDir[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
static const int rkDir[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};

static int onb(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }

/* King zone as a bitmask: the 3x3 block around a king. Built once per eval and
   tested with one shift and one and per attacked square. */
static uint64_t zone_mask(int ksq) {
    uint64_t m = 0;
    int kf = sq_file(ksq), kr = sq_rank(ksq);
    for (int df = -1; df <= 1; df++)
        for (int dr = -1; dr <= 1; dr++) {
            int nf = kf + df, nr = kr + dr;
            if (onb(nf, nr)) m |= 1ULL << (nr * 8 + nf);
        }
    return m;
}

/* Counts mobility, and when the zone masks are non-zero also counts how many of
   the attacked squares fall in each king zone. The zone count rides along in the
   same loop: no second pass over the board and no separate attack table. Because
   the ray traversal stops at the first blocker, a zone square reached by a slider
   is always reached along an open line, so the open-line test is inherent. */
static int mobility(const Position *p, int sq, int t, int side,
                    uint64_t zWhite, uint64_t zBlack, int *hitWhite, int *hitBlack) {
    int f = sq_file(sq), r = sq_rank(sq), n = 0;
    if (t == KNIGHT) {
        for (int i = 0; i < 8; i++) {
            int nf = f + knOff[i][0], nr = r + knOff[i][1];
            if (!onb(nf, nr)) continue;
            int pc = p->board[nr * 8 + nf];
            if (!pc || PCCOL(pc) != side) {
                n++;
                if (zWhite | zBlack) {
                    uint64_t bit = 1ULL << (nr * 8 + nf);
                    if (zWhite & bit) (*hitWhite)++;
                    if (zBlack & bit) (*hitBlack)++;
                }
            }
        }
        return n;
    }
    if (t == BISHOP || t == ROOK || t == QUEEN) {
        int passes = (t == QUEEN) ? 2 : 1;
        for (int pass = 0; pass < passes; pass++) {
            const int (*dirs)[2] = (t == ROOK || (t == QUEEN && pass == 1)) ? rkDir : biDir;
            for (int i = 0; i < 4; i++) {
                int nf = f, nr = r;
                for (;;) {
                    nf += dirs[i][0]; nr += dirs[i][1];
                    if (!onb(nf, nr)) break;
                    int pc = p->board[nr * 8 + nf];
                    if (!pc) {
                        n++;
                        if (zWhite | zBlack) {
                            uint64_t bit = 1ULL << (nr * 8 + nf);
                            if (zWhite & bit) (*hitWhite)++;
                            if (zBlack & bit) (*hitBlack)++;
                        }
                        continue;
                    }
                    if (PCCOL(pc) != side) {
                        n++;
                        if (zWhite | zBlack) {
                            uint64_t bit = 1ULL << (nr * 8 + nf);
                            if (zWhite & bit) (*hitWhite)++;
                            if (zBlack & bit) (*hitBlack)++;
                        }
                    }
                    break;
                }
            }
        }
    }
    return n;
}

/* Development weight, cp per minor still on its home square, phase-tapered.
   Default 0: the term failed Gate 0 (correlation against Stockfish's static
   eval in the opening went 0.465 at 0 to 0.464 at 15, 0.456 at 30, 0.424 at 60
   and 0.344 at 120), so it is inert by default and kept only so the measurement
   can be repeated. See versions/README.md. */
#ifndef DEVELOP_W
#define DEVELOP_W 0
#endif

/* Mobility, centipawns per square of mobility, by piece. The defaults are the
   N/B x1.5 with R/Q x0.75 reweighting from the Gate 0 grid (opening r 0.468
   against Stockfish's static eval, versus 0.465 at the old 3, 3, 2, 1). This is
   an UNPROVEN, directionally supported change: Gate 0 cannot validate a
   reweighting, because the whole mobility term only accounts for 0.012 of the
   opening correlation, so no match has priced it. Settable at compile time. */
#ifndef MOB_N
#define MOB_N 4.5
#endif
#ifndef MOB_B
#define MOB_B 4.5
#endif
#ifndef MOB_R
#define MOB_R 1.5
#endif
#ifndef MOB_Q
#define MOB_Q 0.75
#endif

/* King safety: cp per unit of weighted attacker count against the enemy king
   zone, phase-tapered so it is full strength in the middlegame and zero in the
   endgame. 0 makes the term exactly inert. */
#ifndef KINGSAFE_W
#define KINGSAFE_W 0
#endif

/* Attack maps: cp per weighted attacker standing in the enemy king zone, with
   knight 1, bishop 2, rook 3, queen 5. Counted from the same mobility loop the
   other terms use. 0 makes the term exactly inert, which is the default. */
#ifndef ATTACKMAPS_W
#define ATTACKMAPS_W 0
#endif

/* Rook on an open or semi-open file: a file with no pawns of either colour is
   open, a file with no pawn of the rook's own colour is semi-open. Both bonuses
   are in cp, carried in the feature itself, so the weight is 1. The term is on
   in every phase and is compiled out unless TAPER_ROOKOPEN is set. */
#ifndef ROOK_OPEN_BONUS
#define ROOK_OPEN_BONUS 25.0
#endif
#ifndef ROOK_SEMI_BONUS
#define ROOK_SEMI_BONUS 12.0
#endif

/* feature indices */
enum {
    F_MAT_P = 0, F_MAT_N, F_MAT_B, F_MAT_R, F_MAT_Q,
    F_PST_P, F_PST_N, F_PST_B, F_PST_R, F_PST_Q, F_PST_KMG, F_PST_KEG,
    F_MOB_N, F_MOB_B, F_MOB_R, F_MOB_Q,
    F_DOUBLED, F_ISOLATED, F_PASSED, F_BISHOPPAIR, F_SHIELD, F_DEVELOP, F_KINGSAFE, F_TEMPO,
    F_ATTACKMAPS, F_ROOKOPEN,
    NFEAT
};

/* Default weights: the hand-written values these features stood for. */
double eval_w[NFEAT] = {
    100, 320, 330, 500, 900,          /* material */
    1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, /* piece-square tables (already in cp) */
    MOB_N, MOB_B, MOB_R, MOB_Q,       /* mobility per square */
    -12, -15, 1.0, 30, 1.0,           /* doubled, isolated, passed scale, bishop pair, shield scale */
    DEVELOP_W,                        /* development: cp per minor still on its home square */
    KINGSAFE_W,                       /* king safety: cp per unit of weighted attackers */
    10,                               /* tempo */
    ATTACKMAPS_W,                     /* attack maps: cp per weighted attacker in the enemy zone */
    0                                 /* rook on open file: cp carried in the feature itself */
};

int eval_nfeatures(void) { return NFEAT; }
const char *eval_feature_name(int i) {
    static const char *n[NFEAT] = {"mat_p","mat_n","mat_b","mat_r","mat_q",
        "pst_p","pst_n","pst_b","pst_r","pst_q","pst_kmg","pst_keg",
        "mob_n","mob_b","mob_r","mob_q","doubled","isolated","passed","bishoppair","shield","develop","kingsafe","tempo","attackmaps","rookopen"};
    return (i >= 0 && i < NFEAT) ? n[i] : "?";
}

/* Pawn-structure cache. Doubled, isolated and passed are pure functions of where
   the pawns are, and pawns move far less often than pieces do, so they are
   cached on a key built from the pawns alone. The three terms are integer sums,
   stored as integers and converted back exactly, so a hit returns the same bits
   the inline computation produces rather than a value that merely rounds the
   same way. -DPAWNHASH_OFF keeps the inline path for comparison, and
   -DPAWNHASH_VERIFY computes both on every evaluation and aborts on a mismatch. */
#ifdef PAWNHASH
typedef struct {
    uint64_t key;
    int32_t doubled, isolated, passed;
} PawnEntry;
#define PAWN_BITS  14
#define PAWN_SLOTS (1u << PAWN_BITS)
#define PAWN_MASK  (PAWN_SLOTS - 1u)
static __thread PawnEntry *pawn_tbl;
#ifdef PAWNHASH_STATS
unsigned long long g_pawn_hits = 0, g_pawn_misses = 0;
#endif
static uint64_t pawn_rand[2][64];
static int pawn_rand_ready = 0;

#ifdef PAWNHASH_STATS
static void pawn_stats_at_exit(void) {
    unsigned long long h = g_pawn_hits, m = g_pawn_misses;
    fprintf(stderr, "PAWNHASH hits %llu misses %llu hit rate %.1f%%\n", h, m,
            (h + m) ? 100.0 * h / (double)(h + m) : 0.0);
}
#endif

static void pawn_hash_init(void) {
    if (pawn_rand_ready) return;
#ifdef PAWNHASH_STATS
    atexit(pawn_stats_at_exit);
#endif
    uint64_t s = 0x9E3779B97F4A7C15ULL;
    for (int c = 0; c < 2; c++)
        for (int sq = 0; sq < 64; sq++) {
            s ^= s << 13; s ^= s >> 7; s ^= s << 17;
            pawn_rand[c][sq] = s;
        }
    pawn_rand_ready = 1;
}

/* The three pawn-structure terms, from pawn placement alone, as integers. */
static void pawn_terms(const Position *p, int pawnCnt[2][8],
                       int maxRank[2][8], int minRank[2][8],
                       int *doubled, int *isolated, int *passed_sum) {
    int dv = 0, iv = 0, pv = 0;
    for (int c = 0; c < 2; c++) {
        int sgn = (c == WHITE) ? 1 : -1;
        for (int fl = 0; fl < 8; fl++) {
            if (pawnCnt[c][fl] > 1) dv += sgn * (pawnCnt[c][fl] - 1);
            if (pawnCnt[c][fl] && !(fl > 0 && pawnCnt[c][fl - 1]) && !(fl < 7 && pawnCnt[c][fl + 1]))
                iv += sgn;
        }
        for (int sq = 0; sq < 64; sq++) {
            int pc = p->board[sq];
            if (PT(pc) != PAWN || PCCOL(pc) != c) continue;
            int fl = sq_file(sq), r = sq_rank(sq);
            int ok = 1;
            for (int df = -1; df <= 1; df++) {
                int nf = fl + df;
                if (nf < 0 || nf > 7) continue;
                if (c == WHITE) { if (maxRank[BLACK][nf] > r) ok = 0; }
                else            { if (minRank[WHITE][nf] < r) ok = 0; }
            }
            if (ok) pv += sgn * PASSED[(c == WHITE) ? r : 7 - r];
        }
    }
    *doubled = dv; *isolated = iv; *passed_sum = pv;
}
#endif

/* Fills f[] with white-minus-black feature differences. */
void eval_features(const Position *p, double *f) {
    for (int i = 0; i < NFEAT; i++) f[i] = 0.0;

    int pawnCnt[2][8] = {{0}};
    int maxRank[2][8], minRank[2][8];
    int bishops[2] = {0, 0}, kingSq[2] = {-1, -1};
    int npm = 0, phase;

    for (int i = 0; i < 2; i++)
        for (int fl = 0; fl < 8; fl++) { maxRank[i][fl] = -1; minRank[i][fl] = 8; }

    /* King zones are needed while the pieces are scanned; the king squares are
       already cached on the position, so there is no pre-scan to pay for. */
    uint64_t zWhite = ((KINGSAFE_W != 0) || (ATTACKMAPS_W != 0)) ? zone_mask(p->king[WHITE]) : 0;
    uint64_t zBlack = ((KINGSAFE_W != 0) || (ATTACKMAPS_W != 0)) ? zone_mask(p->king[BLACK]) : 0;
    int ksAtt[2] = {0, 0};   /* ksAtt[c]: weighted attackers against c's king */
    int ksDef[2] = {0, 0};   /* ksDef[c]: weighted own pieces covering c's own zone */
    int ksShield[2] = {0, 0};
    int amAtt[2] = {0, 0};   /* amAtt[c]: weighted attack units by c into the enemy king zone */
    int rookSq[2][10], rookN[2] = {0, 0};
#ifdef PAWNHASH
    uint64_t pkey = 0;
#endif

    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc) continue;
        int t = PT(pc), c = PCCOL(pc);
        double sgn = (c == WHITE) ? 1.0 : -1.0;
        int rel = (c == WHITE) ? sq : (sq ^ 56);

        if (t == PAWN) f[F_MAT_P] += sgn;
        else if (t == KNIGHT) f[F_MAT_N] += sgn;
        else if (t == BISHOP) f[F_MAT_B] += sgn;
        else if (t == ROOK) f[F_MAT_R] += sgn;
        else if (t == QUEEN) f[F_MAT_Q] += sgn;

        if (t == PAWN) f[F_PST_P] += sgn * pst[PAWN][rel];
        else if (t == KNIGHT) f[F_PST_N] += sgn * pst[KNIGHT][rel];
        else if (t == BISHOP) f[F_PST_B] += sgn * pst[BISHOP][rel];
        else if (t == ROOK) f[F_PST_R] += sgn * pst[ROOK][rel];
        else if (t == QUEEN) f[F_PST_Q] += sgn * pst[QUEEN][rel];
        else kingSq[c] = sq;

        if (t == PAWN) {
            int fl = sq_file(sq), r = sq_rank(sq);
            pawnCnt[c][fl]++;
#ifdef PAWNHASH
            pkey ^= pawn_rand[c][sq];
#endif
            if (KINGSAFE_W != 0) {
                int kf = sq_file(p->king[c]), kr = sq_rank(p->king[c]);
                int ahead = (c == WHITE) ? (r - kr) : (kr - r);
                if (fl >= kf - 1 && fl <= kf + 1 && ahead >= 1 && ahead <= 2) ksShield[c]++;
            }
            if (r > maxRank[c][fl]) maxRank[c][fl] = r;
            if (r < minRank[c][fl]) minRank[c][fl] = r;
        } else if (t == BISHOP) {
            bishops[c]++;
        } else if (t == ROOK) {
            if (rookN[c] < 10) rookSq[c][rookN[c]++] = sq;
        }
        if (t != PAWN && t != KING) npm += VAL[t];

        int hitW = 0, hitB = 0;
        int m = mobility(p, sq, t, c, zWhite, zBlack, &hitW, &hitB);
        if (t == KNIGHT) f[F_MOB_N] += sgn * m;
        else if (t == BISHOP) f[F_MOB_B] += sgn * m;
        else if (t == ROOK) f[F_MOB_R] += sgn * m;
        else if (t == QUEEN) f[F_MOB_Q] += sgn * m;
        if (ATTACKMAPS_W != 0 && (t == KNIGHT || t == BISHOP || t == ROOK || t == QUEEN)) {
            int w = (t == QUEEN) ? 5 : (t == ROOK) ? 3 : (t == BISHOP) ? 2 : 1;
            if (c == WHITE && hitB > 0) amAtt[WHITE] += w;
            if (c == BLACK && hitW > 0) amAtt[BLACK] += w;
        }
        if (hitW | hitB) {
            /* a queen pressing a king zone counts for more than a knight */
            int w = (t == QUEEN) ? 4 : (t == ROOK) ? 3 : 2;
            if (hitW) { if (c == WHITE) ksDef[WHITE] += w; else ksAtt[WHITE] += w; }
            if (hitB) { if (c == BLACK) ksDef[BLACK] += w; else ksAtt[BLACK] += w; }
        }
    }

    /* white-positive: how much more of the enemy king zone white covers than black */
    f[F_ATTACKMAPS] = (double)(amAtt[WHITE] - amAtt[BLACK]);

#ifdef TAPER_ROOKOPEN
    /* The pawn counts above are already here for doubled and isolated, so this
       costs one pass over at most ten rook squares and no board scan. */
    for (int c = 0; c < 2; c++) {
        double sgn = (c == WHITE) ? 1.0 : -1.0;
        for (int i = 0; i < rookN[c]; i++) {
            int fl = sq_file(rookSq[c][i]);
            if (pawnCnt[WHITE][fl] == 0 && pawnCnt[BLACK][fl] == 0)
                f[F_ROOKOPEN] += sgn * ROOK_OPEN_BONUS;
            else if (pawnCnt[c][fl] == 0)
                f[F_ROOKOPEN] += sgn * ROOK_SEMI_BONUS;
        }
    }
#endif

    if (bishops[WHITE] >= 2) f[F_BISHOPPAIR] += 1;
    if (bishops[BLACK] >= 2) f[F_BISHOPPAIR] -= 1;

#ifdef PAWNHASH
    {
        int dv, iv, pv;
        PawnEntry *e = 0;
        if (pkey) {
            if (!pawn_tbl) pawn_tbl = (PawnEntry *)calloc(PAWN_SLOTS, sizeof(PawnEntry));
            if (pawn_tbl) e = &pawn_tbl[pkey & PAWN_MASK];
        }
        if (e && e->key == pkey) {
#ifdef PAWNHASH_STATS
            g_pawn_hits++;
#endif
            dv = e->doubled; iv = e->isolated; pv = e->passed;
        } else {
#ifdef PAWNHASH_STATS
            g_pawn_misses++;
#endif
            pawn_terms(p, pawnCnt, maxRank, minRank, &dv, &iv, &pv);
            if (e) { e->key = pkey; e->doubled = dv; e->isolated = iv; e->passed = pv; }
        }
#ifdef PAWNHASH_VERIFY
        {
            int dv2, iv2, pv2;
            pawn_terms(p, pawnCnt, maxRank, minRank, &dv2, &iv2, &pv2);
            if (dv != dv2 || iv != iv2 || pv != pv2) {
                fprintf(stderr, "PAWNHASH MISMATCH doubled %d/%d isolated %d/%d passed %d/%d\n",
                        dv, dv2, iv, iv2, pv, pv2);
                abort();
            }
        }
#endif
        f[F_DOUBLED] = (double)dv;
        f[F_ISOLATED] = (double)iv;
        f[F_PASSED] = (double)pv;
    }
#else
    for (int c = 0; c < 2; c++) {
        double sgn = (c == WHITE) ? 1.0 : -1.0;
        for (int fl = 0; fl < 8; fl++) {
            if (pawnCnt[c][fl] > 1) f[F_DOUBLED] += sgn * (pawnCnt[c][fl] - 1);
            if (pawnCnt[c][fl] && !(fl > 0 && pawnCnt[c][fl - 1]) && !(fl < 7 && pawnCnt[c][fl + 1]))
                f[F_ISOLATED] += sgn;
        }
        for (int sq = 0; sq < 64; sq++) {
            int pc = p->board[sq];
            if (PT(pc) != PAWN || PCCOL(pc) != c) continue;
            int fl = sq_file(sq), r = sq_rank(sq);
            int passed = 1;
            for (int df = -1; df <= 1; df++) {
                int nf = fl + df;
                if (nf < 0 || nf > 7) continue;
                if (c == WHITE) { if (maxRank[BLACK][nf] > r) passed = 0; }
                else            { if (minRank[WHITE][nf] < r) passed = 0; }
            }
            if (passed) f[F_PASSED] += sgn * PASSED[(c == WHITE) ? r : 7 - r];
        }
    }
#endif

    for (int c = 0; c < 2; c++) {
        double sgn = (c == WHITE) ? 1.0 : -1.0;
        int ksq = kingSq[c];
        if (ksq < 0) continue;
        int kf = sq_file(ksq), kr = sq_rank(ksq);
        int fwd = (c == WHITE) ? 1 : -1;
        for (int df = -1; df <= 1; df++) {
            int nf = kf + df;
            if (nf < 0 || nf > 7) continue;
            int found = 0;
            for (int step = 1; step <= 2; step++) {
                int nr = kr + fwd * step;
                if (!onb(nf, nr)) continue;
                if (p->board[nr * 8 + nf] == PC(PAWN, c)) { found = 1; break; }
            }
            f[F_SHIELD] += sgn * (found ? 12 : -14);
        }
    }

    phase = npm * 256 / (npm_start > 0 ? npm_start : 1);
    if (phase > 256) phase = 256;
    for (int c = 0; c < 2; c++) {
        double sgn = (c == WHITE) ? 1.0 : -1.0;
        int ksq = kingSq[c];
        if (ksq < 0) continue;
        int rel = (c == WHITE) ? ksq : (ksq ^ 56);
        f[F_PST_KMG] += sgn * pst[KING][rel] * (phase / 256.0);
        f[F_PST_KEG] += sgn * pst_king_eg[rel] * ((256 - phase) / 256.0);
    }

    /* Development: minors still sitting on their home squares. Positive when the
       opponent is the less developed side. Home squares are b1/g1/c1/f1 for white
       and the mirrored squares for black, so one loop covers both colours. */
    {
        static const int home[8] = {1, 6, 2, 5, 57, 62, 58, 61}; /* b1 g1 c1 f1 b8 g8 c8 f8 */
        int undeveloped[2] = {0, 0};
        for (int i = 0; i < 8; i++) {
            int pc = p->board[home[i]];
            if (!pc) continue;
            int t = PT(pc);
            if (t != KNIGHT && t != BISHOP) continue;
            undeveloped[PCCOL(pc)]++;
        }
        /* Phase-tapered: full strength in the opening, zero in the endgame. A
           development bonus late in the game is a wrong signal, and it would
           pollute the term being measured. */
        f[F_DEVELOP] = (double)(undeveloped[BLACK] - undeveloped[WHITE]) * (phase / 256.0);
    }

    /* King safety. Attackers without defenders is a measure of overextension, so
       the term is attackers minus defenders, and an intact pawn shield divides the
       result: a king behind three pawns is not scored as if it were naked. The
       open-line test is inherent in the ray traversal. Tapered by phase, so it is
       full strength in the middlegame and gone in the endgame. */
    if (KINGSAFE_W != 0) {
        double net[2];
        for (int c = 0; c < 2; c++)
            net[c] = (double)(ksAtt[c] - ksDef[c]) / (1.0 + ksShield[c]);
        f[F_KINGSAFE] = (net[BLACK] - net[WHITE]) * (phase / 256.0);
    }

    f[F_TEMPO] = (p->side == WHITE) ? 1.0 : -1.0;
}


/* Phase-tapered weight sets, fitted per phase against Stockfish's static eval
   with material held fixed and the non-material terms bounded to 0 to 8x their
   previous values with sign preserved. Off by default: TAPER_WEIGHTS selects the
   tapered set, otherwise the single eval_w table above is used unchanged.
   The taper is keyed on the fullmove number, which approximates the phase split
   used for the fit (opening up to move 12, endgame by material) without a second
   pass over the board. */
#ifdef TAPER_WEIGHTS
static const double w_open[NFEAT] = {100.0000, 320.0000, 330.0000, 500.0000, 900.0000, 1.7112, 1.4375, 0.8728, 0.0000, 0.0000, 8.0000, 0.0000, 0.0000, 2.8878, 1.2394, 0.0000, -28.5091, -17.4283, 3.7780, 33.0555, 0.0000, 0.0000, 0.0000, 15.5384, 0.0, 0.0};
static const double w_mid[NFEAT]  = {100.0000, 320.0000, 330.0000, 500.0000, 900.0000, 0.6778, 1.9651, 4.7899, 0.0000, 6.1422, 3.6848, 0.6398, 9.0757, 7.6386, 7.5146, 2.8111, -0.0000, -34.2961, 0.9674, 118.3035, 0.4876, 0.0000, 0.0000, 41.6011, 0.0, 0.0};
static const double w_end[NFEAT]  = {100.0000, 320.0000, 330.0000, 500.0000, 900.0000, 0.5309, 0.0000, 2.0478, 2.4767, 8.0000, 0.0000, 3.6882, 0.0000, 0.0000, 0.0000, 0.0000, -0.0000, -79.2037, 1.0736, 3.0000, 0.0000, 0.0000, 0.0000, 11.5739, 0.0, 0.0};
/* TAPER_END_ORIG keeps the third set at the original hand-written weights instead
   of the fitted endgame set. The fitted endgame set zeroed mobility for knights
   and bishops, the pawn and piece PSTs and isolated, and the confirming match
   showed the long games losing heavily where that set was in force. */
static const double w_end_orig[NFEAT] = {
    100, 320, 330, 500, 900,
    1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0,
    MOB_N, MOB_B, MOB_R, MOB_Q,
    -12, -15, 1.0, 30, 1.0,
    DEVELOP_W, KINGSAFE_W, 10, 0.0, 0.0};
#endif

int evaluate(const Position *p) {
    if (g_use_nnue) return evaluate_nnue(p);
    double f[NFEAT], s = 0.0;
    eval_features(p, f);
#ifdef TAPER_WEIGHTS
    /* Opening set at full strength to move 8, blended into the middlegame set by
       move 16. TAPER_TWO_SET stops the taper there: the endgame ramp is never
       applied, so the middlegame set holds for the rest of the game and w_end is
       unused. Without it the endgame set takes over between moves 40 and 60. */
    int fm = p->fullmove;
    double g1 = (fm - 8) / 8.0;
    if (g1 < 0) g1 = 0; if (g1 > 1) g1 = 1;
    double wo = 1.0 - g1, wmi = g1, we = 0.0;
#ifndef TAPER_TWO_SET
    double e = (fm - 40) / 20.0;
    if (e < 0) e = 0; if (e > 1) e = 1;
    wmi = g1 * (1.0 - e);
    we = g1 * e;
#endif
#ifdef TAPER_END_ORIG
    for (int i = 0; i < NFEAT; i++)
        s += f[i] * (wo * w_open[i] + wmi * w_mid[i] + we * w_end_orig[i]);
#ifdef TAPER_KMHALF
    /* v4a: halve pst_kmg in the two fitted sets only, so the original endgame set
       (and therefore every position above fullmove 60) is untouched. */
    s -= 0.5 * f[F_PST_KMG] * (wo * w_open[F_PST_KMG] + wmi * w_mid[F_PST_KMG]);
#endif
#ifdef TAPER_ROOKOPEN
    /* all phases: the feature already carries its cp, so there is no weight to ramp */
    s += f[F_ROOKOPEN];
#endif
#ifdef TAPER_ATTACKMAPS
    /* attack maps ride the middlegame ramp, so the term is exactly zero in the
       opening and exactly zero in the endgame, which is the spec. */
    s += ATTACKMAPS_W * f[F_ATTACKMAPS] * wmi;
#endif
#ifdef TAPER_PAWNSTRUCT
    /* v4: restore the two pawn-structure penalties to their hand-written values in
       every tapered set. The fit put doubled at -28.51 in the opening and 0.00 in
       the middlegame and isolated at -17.43 and -34.30, and neither value
       replicated across split halves, so both terms are replaced by the default
       -12 and -15 while every other term keeps its fitted value. Written as a
       correction so the blend loop above is untouched; the endgame set already
       carries -12 and -15, so the correction is exactly zero above fullmove 60. */
    {
        double wd = wo * w_open[F_DOUBLED] + wmi * w_mid[F_DOUBLED] + we * w_end_orig[F_DOUBLED];
        s += (-12.0 - wd) * f[F_DOUBLED];
#ifndef TAPER_ISOLATED_FIT
        /* v4a: TAPER_ISOLATED_FIT leaves isolated at its fitted values, -17.4283 in
           the opening and -34.2961 in the middlegame, so the only pawn-structure
           term restored in this build is doubled. The endgame set already carries
           the default -15, so isolated is untouched above fullmove 60 either way. */
        {
            double wi = wo * w_open[F_ISOLATED] + wmi * w_mid[F_ISOLATED] + we * w_end_orig[F_ISOLATED];
            s += (-15.0 - wi) * f[F_ISOLATED];
        }
#endif
    }
#endif
#else
    for (int i = 0; i < NFEAT; i++)
        s += f[i] * (wo * w_open[i] + wmi * w_mid[i] + we * w_end[i]);
#endif
#else
    for (int i = 0; i < NFEAT; i++) s += f[i] * eval_w[i];
#endif
    int score = (int)(s >= 0 ? s + 0.5 : s - 0.5);
    return (p->side == WHITE) ? score : -score;
}

/* diagnostic only: per-feature contribution to the static score, in the same
   side-to-move perspective as evaluate(). Never called by the search. */
void eval_terms(const Position *p, double *out) {
    double f[NFEAT];
    eval_features(p, f);
    double sgn = (p->side == WHITE) ? 1.0 : -1.0;
    for (int i = 0; i < NFEAT; i++) out[i] = sgn * f[i] * eval_w[i];
}

int eval_load_weights(const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) return 0;
    for (int i = 0; i < NFEAT; i++) {
        double v;
        if (fscanf(fp, "%lf", &v) != 1) { fclose(fp); return 0; }
        eval_w[i] = v;
    }
    fclose(fp);
    return 1;
}
