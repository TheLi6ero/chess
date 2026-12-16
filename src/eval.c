#include "chess.h"
#include <stdlib.h>

/* Hand-written evaluation: material, piece-square tables, mobility,
   pawn structure, king safety. No learning, no network. */

static const int VAL[7] = {0, 100, 320, 330, 500, 900, 0};

static int pst[7][64];      /* midgame tables, white's view */
static int pst_king_eg[64];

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
        if (sq == 6 || sq == 2) pst[KING][sq] += 22;   /* castled squares */
        if (sq == 62 || sq == 58) pst[KING][sq] += 22;
        pst_king_eg[sq] = 22 - 4 * cd(sq);
    }
    pst[KING][4] = 0;
}

static const int knOff[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
static const int biDir[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
static const int rkDir[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};

static int onb(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }

/* mobility: number of squares this piece could move to (empty or enemy) */
static int mobility(const Position *p, int sq, int t, int side) {
    int f = sq_file(sq), r = sq_rank(sq), n = 0;
    if (t == KNIGHT) {
        for (int i = 0; i < 8; i++) {
            int nf = f + knOff[i][0], nr = r + knOff[i][1];
            if (!onb(nf, nr)) continue;
            int pc = p->board[nr * 8 + nf];
            if (!pc || PCCOL(pc) != side) n++;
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
                    if (!pc) { n++; continue; }
                    if (PCCOL(pc) != side) n++;
                    break;
                }
            }
        }
    }
    return n;
}

static const int MOBW[7] = {0, 0, 3, 3, 2, 1, 0};
static const int PASSED[8] = {0, 8, 14, 24, 40, 60, 85, 0};

int evaluate(const Position *p) {
    int score = 0;
    int pawnCnt[2][8] = {{0}};
    int maxRank[2][8];
    int minRank[2][8];
    int npm = 0, bishops[2] = {0, 0};
    int kingSq[2] = {-1, -1};
    int phase;

    for (int f = 0; f < 8; f++) {
        maxRank[WHITE][f] = -1; minRank[WHITE][f] = 8;
        maxRank[BLACK][f] = -1; minRank[BLACK][f] = 8;
    }

    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc) continue;
        int t = PT(pc), c = PCCOL(pc);
        int sgn = (c == WHITE) ? 1 : -1;
        int rel = (c == WHITE) ? sq : (sq ^ 56);

        score += sgn * VAL[t];
        if (t != KING) score += sgn * pst[t][rel];
        else kingSq[c] = sq;

        if (t == PAWN) {
            int f = sq_file(sq), r = sq_rank(sq);
            pawnCnt[c][f]++;
            if (r > maxRank[c][f]) maxRank[c][f] = r;
            if (r < minRank[c][f]) minRank[c][f] = r;
        } else if (t == BISHOP) {
            bishops[c]++;
        }
        if (t != PAWN && t != KING) npm += VAL[t];

        int m = mobility(p, sq, t, c);
        score += sgn * m * MOBW[t];
    }

    /* bishop pair */
    if (bishops[WHITE] >= 2) score += 30;
    if (bishops[BLACK] >= 2) score -= 30;

    /* pawn structure */
    for (int c = 0; c < 2; c++) {
        int sgn = (c == WHITE) ? 1 : -1;
        for (int f = 0; f < 8; f++) {
            if (pawnCnt[c][f] > 1) score -= sgn * 12 * (pawnCnt[c][f] - 1);
            if (pawnCnt[c][f] && !(f > 0 && pawnCnt[c][f - 1]) && !(f < 7 && pawnCnt[c][f + 1]))
                score -= sgn * 15;
        }
        
        for (int sq = 0; sq < 64; sq++) {
            int pc = p->board[sq];
            if (PT(pc) != PAWN || PCCOL(pc) != c) continue;
            int f = sq_file(sq), r = sq_rank(sq);
            int passed = 1;
            for (int df = -1; df <= 1; df++) {
                int nf = f + df;
                if (nf < 0 || nf > 7) continue;
                if (c == WHITE) { if (maxRank[BLACK][nf] > r) passed = 0; }
                else            { if (minRank[WHITE][nf] < r) passed = 0; }
            }
            if (passed) {
                int adv = (c == WHITE) ? r : 7 - r;
                score += sgn * PASSED[adv];
            }
        }
    }

    /* king safety: pawn shield and open files near the king */
    for (int c = 0; c < 2; c++) {
        int sgn = (c == WHITE) ? 1 : -1;
        int ksq = kingSq[c];
        if (ksq < 0) continue;
        int kf = sq_file(ksq), kr = sq_rank(ksq);
        int fwd = (c == WHITE) ? 1 : -1;
        int shield = 0;
        for (int df = -1; df <= 1; df++) {
            int nf = kf + df;
            if (nf < 0 || nf > 7) continue;
            int found = 0;
            for (int step = 1; step <= 2; step++) {
                int nr = kr + fwd * step;
                if (!onb(nf, nr)) continue;
                if (p->board[nr * 8 + nf] == PC(PAWN, c)) { found = 1; break; }
            }
            if (found) shield += 12;
            else shield -= 14;
        }
        score += sgn * shield;
    }

    /* king placement: midgame table blended with endgame table */
    phase = npm * 256 / 6000;
    if (phase > 256) phase = 256;
    for (int c = 0; c < 2; c++) {
        int sgn = (c == WHITE) ? 1 : -1;
        int ksq = kingSq[c];
        if (ksq < 0) continue;
        int rel = (c == WHITE) ? ksq : (ksq ^ 56);
        score += sgn * ((pst[KING][rel] * phase + pst_king_eg[rel] * (256 - phase)) / 256);
    }

    score += (p->side == WHITE) ? 10 : -10; /* tempo */
    return (p->side == WHITE) ? score : -score;
}
