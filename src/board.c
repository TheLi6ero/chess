#include "chess.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

static const int knightOff[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
static const int kingOff[8][2]   = {{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}};
static const int bishopDir[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
static const int rookDir[4][2]   = {{1,0},{-1,0},{0,1},{0,-1}};

static int on_board(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }

/* The eight king directions, and whether walking one raises the square index.
   Shared by the pin scan and the ray table it indexes. */
static const int pre_dir[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
/* Square index is rank * 8 + file with a1 = 0, so a step of +1 file and -1 rank
   moves the index down by 7: E, N, NE and NW raise it, W, S, SE and SW lower it. */
static const int pre_inc[8]    = {1, 0, 1, 0, 1, 0, 1, 0};

/* ---- Bitboard occupancy and slider attack tables (-DOCC_BB) -------------
   occ and bb[][] are maintained alongside board[] in make_move and
   unmake_move. Slider attacks come from precomputed tables indexed by the
   occupancy under a per-square mask: PEXT when the CPU reports BMI2, and the
   same tables indexed by a portable bit-compress when it does not, so the
   result never depends on the CPU. */
#ifdef OCC_BB
#include <immintrin.h>

static uint64_t BB_BMASK[64], BB_RMASK[64];
/* The squares strictly beyond a square in each of the eight king directions,
   which is what the pin scan walks: the first blocker on the ray, and then the
   next blocker beyond it. */
static uint64_t BB_RAY[64][8];
static const uint64_t *BB_BATT[64];
static const uint64_t *BB_RATT[64];
static uint64_t *bb_bpool, *bb_rpool;   /* sized exactly at init */
static int bb_ready = 0;
static int bb_bmi2 = 0;

static int bb_cpu_bmi2(void) {
#ifdef OCC_NO_BMI2
    return 0;   /* force the portable path, so it can be tested on a CPU that has BMI2 */
#endif
#if defined(__x86_64__) || defined(__i386__)
    __builtin_cpu_init();
    return __builtin_cpu_supports("bmi2") ? 1 : 0;
#else
    return 0;
#endif
}

/* Pack the bits of v selected by m down to the low end (portable PEXT). */
static uint64_t bb_compress(uint64_t v, uint64_t m) {
    uint64_t r = 0;
    int b = 0;
    while (m) {
        uint64_t x = m & (~m + 1);
        m ^= x;
        if (v & x) r |= 1ULL << b;
        b++;
    }
    return r;
}

/* Spread the low bits of idx over the bits of m (portable PDEP). */
static uint64_t bb_deposit(uint64_t idx, uint64_t m) {
    uint64_t r = 0;
    int b = 0;
    while (m) {
        uint64_t x = m & (~m + 1);
        m ^= x;
        if (idx & (1ULL << b)) r |= x;
        b++;
    }
    return r;
}

static uint64_t bb_ray_mask(int sq, const int dirs[4][2]) {
    uint64_t a = 0;
    int f = sq & 7, r = sq >> 3;
    for (int i = 0; i < 4; i++) {
        int nf = f, nr = r;
        for (;;) {
            nf += dirs[i][0];
            nr += dirs[i][1];
            if (!on_board(nf, nr)) break;
            if (!on_board(nf + dirs[i][0], nr + dirs[i][1])) break; /* edge bit unneeded */
            a |= 1ULL << (nr * 8 + nf);
        }
    }
    return a;
}

static uint64_t bb_ray_attacks(int sq, uint64_t occ, const int dirs[4][2]) {
    uint64_t a = 0;
    int f = sq & 7, r = sq >> 3;
    for (int i = 0; i < 4; i++) {
        int nf = f, nr = r;
        for (;;) {
            nf += dirs[i][0];
            nr += dirs[i][1];
            if (!on_board(nf, nr)) break;
            uint64_t b = 1ULL << (nr * 8 + nf);
            a |= b;
            if (occ & b) break;
        }
    }
    return a;
}

static void bb_init(void) {
    if (bb_ready) return;
    bb_bmi2 = bb_cpu_bmi2();
    /* The tables are sized from the masks rather than from the usual 5248 and
       10240: those assume the classic masks that drop every edge square, and
       this mask drops only the last square of each ray, which is the condition
       the attack set actually depends on. */
    size_t bn_total = 0, rn_total = 0;
    for (int sq = 0; sq < 64; sq++) {
        bn_total += (size_t)1 << __builtin_popcountll(bb_ray_mask(sq, bishopDir));
        rn_total += (size_t)1 << __builtin_popcountll(bb_ray_mask(sq, rookDir));
    }
    bb_bpool = (uint64_t *)calloc(bn_total, sizeof(uint64_t));
    bb_rpool = (uint64_t *)calloc(rn_total, sizeof(uint64_t));
    if (!bb_bpool || !bb_rpool) { fprintf(stderr, "bb_init: out of memory\n"); abort(); }
    uint64_t *bp = bb_bpool, *rp = bb_rpool;
    for (int sq = 0; sq < 64; sq++) {
        uint64_t bm = bb_ray_mask(sq, bishopDir), rm = bb_ray_mask(sq, rookDir);
        BB_BMASK[sq] = bm;
        BB_RMASK[sq] = rm;
        int bn = __builtin_popcountll(bm), rn = __builtin_popcountll(rm);
        BB_BATT[sq] = bp;
        BB_RATT[sq] = rp;
        for (uint64_t idx = 0; idx < (1ULL << bn); idx++)
            bp[idx] = bb_ray_attacks(sq, bb_deposit(idx, bm), bishopDir);
        bp += (1ULL << bn);
        for (uint64_t idx = 0; idx < (1ULL << rn); idx++)
            rp[idx] = bb_ray_attacks(sq, bb_deposit(idx, rm), rookDir);
        rp += (1ULL << rn);
    }
    for (int sq = 0; sq < 64; sq++)
        for (int d = 0; d < 8; d++) {
            uint64_t a = 0;
            int f = sq & 7, r = sq >> 3;
            for (;;) {
                f += pre_dir[d][0]; r += pre_dir[d][1];
                if (!on_board(f, r)) break;
                a |= 1ULL << (r * 8 + f);
            }
            BB_RAY[sq][d] = a;
        }
    bb_ready = 1;
}

__attribute__((target("bmi2")))
static int bb_slider_bmi2(const Position *p, int sq, int by) {
    uint64_t occ = p->occ;
    uint64_t bq = p->bb[by][BISHOP] | p->bb[by][QUEEN];
    if (bq && (bq & BB_BATT[sq][_pext_u64(occ, BB_BMASK[sq])])) return 1;
    uint64_t rq = p->bb[by][ROOK] | p->bb[by][QUEEN];
    if (rq && (rq & BB_RATT[sq][_pext_u64(occ, BB_RMASK[sq])])) return 1;
    return 0;
}

static int bb_slider_scan(const Position *p, int sq, int by) {
    uint64_t occ = p->occ;
    uint64_t bq = p->bb[by][BISHOP] | p->bb[by][QUEEN];
    if (bq && (bq & BB_BATT[sq][bb_compress(occ, BB_BMASK[sq])])) return 1;
    uint64_t rq = p->bb[by][ROOK] | p->bb[by][QUEEN];
    if (rq && (rq & BB_RATT[sq][bb_compress(occ, BB_RMASK[sq])])) return 1;
    return 0;
}

static inline uint64_t bb_bit(int sq) { return 1ULL << sq; }
__attribute__((target("bmi2")))
static uint64_t bb_att_b_bmi2(int sq, uint64_t occ) { return BB_BATT[sq][_pext_u64(occ, BB_BMASK[sq])]; }
__attribute__((target("bmi2")))
static uint64_t bb_att_r_bmi2(int sq, uint64_t occ) { return BB_RATT[sq][_pext_u64(occ, BB_RMASK[sq])]; }
static uint64_t bb_att_b_scan(int sq, uint64_t occ) { return BB_BATT[sq][bb_compress(occ, BB_BMASK[sq])]; }
static uint64_t bb_att_r_scan(int sq, uint64_t occ) { return BB_RATT[sq][bb_compress(occ, BB_RMASK[sq])]; }
static uint64_t bb_att(int sq, uint64_t occ, int bishop) {
    if (bishop) return bb_bmi2 ? bb_att_b_bmi2(sq, occ) : bb_att_b_scan(sq, occ);
    return bb_bmi2 ? bb_att_r_bmi2(sq, occ) : bb_att_r_scan(sq, occ);
}

#ifdef MB_BITBOARDS
uint64_t bb_attacks(int sq, uint64_t occ, int bishop) {
    if (!bb_ready) bb_init();
    return bb_att(sq, occ, bishop);
}
uint64_t bb_ray_from(int sq, int d) { return BB_RAY[sq][d]; }
#endif

/* Rebuild occ and bb[][] from the mailbox. The mailbox is the source of truth. */
static void occ_sync(Position *p) {
    p->occ = 0;
    for (int c = 0; c < 2; c++)
        for (int t = 0; t < 7; t++) p->bb[c][t] = 0;
    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc) continue;
        p->occ |= bb_bit(sq);
        p->bb[PCCOL(pc)][PT(pc)] |= bb_bit(sq);
    }
}

#ifdef OCC_VERIFY
static void occ_check(const Position *p, const char *where) {
    Position q = *p;
    occ_sync(&q);
    int bad = (q.occ != p->occ);
    for (int c = 0; c < 2 && !bad; c++)
        for (int t = 0; t < 7 && !bad; t++)
            if (q.bb[c][t] != p->bb[c][t]) bad = 1;
    if (bad) {
        fprintf(stderr, "OCC MISMATCH after %s: occ %016llx expected %016llx\n", where,
                (unsigned long long)p->occ, (unsigned long long)q.occ);
        for (int c = 0; c < 2; c++)
            for (int t = 0; t < 7; t++)
                if (q.bb[c][t] != p->bb[c][t])
                    fprintf(stderr, "  bb[%d][%d] %016llx expected %016llx\n", c, t,
                            (unsigned long long)p->bb[c][t], (unsigned long long)q.bb[c][t]);
        abort();
    }
}
#endif
#endif /* OCC_BB */


static int castle_mask[64];
static void init_castle_mask(void) {
    for (int i = 0; i < 64; i++) castle_mask[i] = 15;
    castle_mask[4]  = 12; /* e1 */
    castle_mask[7]  = 14; /* h1 */
    castle_mask[0]  = 13; /* a1 */
    castle_mask[60] = 3;  /* e8 */
    castle_mask[63] = 11; /* h8 */
    castle_mask[56] = 7;  /* a8 */
}

void pos_init(Position *p) {
    pos_set_fen(p, START_FEN);
}

static int piece_from_char(char c) {
    int color = isupper((unsigned char)c) ? WHITE : BLACK;
    switch (tolower((unsigned char)c)) {
        case 'p': return PC(PAWN, color);
        case 'n': return PC(KNIGHT, color);
        case 'b': return PC(BISHOP, color);
        case 'r': return PC(ROOK, color);
        case 'q': return PC(QUEEN, color);
        case 'k': return PC(KING, color);
        default: return EMPTY;
    }
}

int pos_set_fen(Position *p, const char *fen) {
    char buf[256];
    static int mask_ready = 0;
    if (!mask_ready) { init_castle_mask(); mask_ready = 1; }
    hash_init();
    if (!fen) return 0;
    strncpy(buf, fen, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    memset(p->board, 0, sizeof(p->board));
    p->side = WHITE; p->castling = 0; p->ep = -1; p->halfmove = 0; p->fullmove = 1;
    p->king[0] = p->king[1] = -1;

    char *save = NULL;
    char *placement = strtok_r(buf, " ", &save);
    char *side = strtok_r(NULL, " ", &save);
    char *castle = strtok_r(NULL, " ", &save);
    char *ep = strtok_r(NULL, " ", &save);
    char *hm = strtok_r(NULL, " ", &save);
    char *fm = strtok_r(NULL, " ", &save);
    if (!placement) return 0;

    int rank = 7, file = 0;
    for (const char *c = placement; *c; c++) {
        if (*c == '/') { rank--; file = 0; continue; }
        if (*c >= '1' && *c <= '8') { file += *c - '0'; continue; }
        int pc = piece_from_char(*c);
        if (!pc) return 0;
        if (!on_board(file, rank)) return 0;
        int sq = rank * 8 + file;
        p->board[sq] = pc;
        if (PT(pc) == KING) p->king[PCCOL(pc)] = sq;
        file++;
    }
    if (side) p->side = (side[0] == 'b') ? BLACK : WHITE;
    if (castle && castle[0] != '-') {
        for (const char *c = castle; *c; c++) {
            switch (*c) {
                case 'K': p->castling |= 1; break;
                case 'Q': p->castling |= 2; break;
                case 'k': p->castling |= 4; break;
                case 'q': p->castling |= 8; break;
            }
        }
    }
    if (ep && ep[0] != '-' && ep[1] >= '1' && ep[1] <= '8') {
        int f = ep[0] - 'a', r = ep[1] - '1';
        if (on_board(f, r)) p->ep = r * 8 + f;
    }
    if (hm) p->halfmove = atoi(hm);
    if (fm) p->fullmove = atoi(fm);
    p->key = pos_key(p);
#ifdef OCC_BB
    occ_sync(p);
#endif
    return p->king[WHITE] >= 0 && p->king[BLACK] >= 0;
}

void pos_print(const Position *p) {
    static const char *sym = ".PNBRQK..pnbrqk";
    printf("\n    a b c d e f g h\n");
    for (int r = 7; r >= 0; r--) {
        printf("  %d ", r + 1);
        for (int f = 0; f < 8; f++) {
            int pc = p->board[r * 8 + f];
            printf("%c ", pc ? sym[pc] : '.');
        }
        printf("\n");
    }
    printf("    a b c d e f g h\n");
    printf("side %s castling %d ep %d halfmove %d fullmove %d\n",
           p->side == WHITE ? "white" : "black", p->castling, p->ep, p->halfmove, p->fullmove);
}

int square_attacked(const Position *p, int sq, int by) {
    int f = sq & 7, r = sq >> 3;

    if (by == WHITE) {
        if (f > 0 && on_board(f - 1, r - 1) && p->board[sq - 9] == PC(PAWN, WHITE)) return 1;
        if (f < 7 && on_board(f + 1, r - 1) && p->board[sq - 7] == PC(PAWN, WHITE)) return 1;
    } else {
        if (f > 0 && on_board(f - 1, r + 1) && p->board[sq + 7] == PC(PAWN, BLACK)) return 1;
        if (f < 7 && on_board(f + 1, r + 1) && p->board[sq + 9] == PC(PAWN, BLACK)) return 1;
    }

    for (int i = 0; i < 8; i++) {
        int nf = f + knightOff[i][0], nr = r + knightOff[i][1];
        if (on_board(nf, nr) && p->board[nr * 8 + nf] == PC(KNIGHT, by)) return 1;
    }
    for (int i = 0; i < 8; i++) {
        int nf = f + kingOff[i][0], nr = r + kingOff[i][1];
        if (on_board(nf, nr) && p->board[nr * 8 + nf] == PC(KING, by)) return 1;
    }
#ifdef OCC_BB
    (void)f; (void)r;
    if (!bb_ready) bb_init();
    return bb_bmi2 ? bb_slider_bmi2(p, sq, by) : bb_slider_scan(p, sq, by);
#else
    for (int i = 0; i < 4; i++) {
        int nf = f, nr = r;
        for (;;) {
            nf += bishopDir[i][0]; nr += bishopDir[i][1];
            if (!on_board(nf, nr)) break;
            int pc = p->board[nr * 8 + nf];
            if (!pc) continue;
            if (PCCOL(pc) == by && (PT(pc) == BISHOP || PT(pc) == QUEEN)) return 1;
            break;
        }
    }
    for (int i = 0; i < 4; i++) {
        int nf = f, nr = r;
        for (;;) {
            nf += rookDir[i][0]; nr += rookDir[i][1];
            if (!on_board(nf, nr)) break;
            int pc = p->board[nr * 8 + nf];
            if (!pc) continue;
            if (PCCOL(pc) == by && (PT(pc) == ROOK || PT(pc) == QUEEN)) return 1;
            break;
        }
    }
    return 0;
#endif
}

int in_check(const Position *p, int color) {
    extern unsigned long long g_c_check;
    g_c_check++;
    if (p->king[color] < 0) return 0;
    return square_attacked(p, p->king[color], color ^ 1);
}

#ifdef EVASION_GEN
unsigned long long g_c_evasion_in = 0, g_c_evasion_out = 0, g_c_evasion_drop = 0;

/* Every enemy piece attacking sq. Same checks as square_attacked, but it collects
   the attackers instead of stopping at the first, because the evasion filter needs
   to know whether there is one checker or two. */
uint64_t attackers_to(const Position *p, int sq, int by) {
    uint64_t a = 0;
    int f = sq & 7, r = sq >> 3;
    if (by == WHITE) {
        if (f > 0 && r > 0 && p->board[sq - 9] == PC(PAWN, WHITE)) a |= 1ULL << (sq - 9);
        if (f < 7 && r > 0 && p->board[sq - 7] == PC(PAWN, WHITE)) a |= 1ULL << (sq - 7);
    } else {
        if (f > 0 && r < 7 && p->board[sq + 7] == PC(PAWN, BLACK)) a |= 1ULL << (sq + 7);
        if (f < 7 && r < 7 && p->board[sq + 9] == PC(PAWN, BLACK)) a |= 1ULL << (sq + 9);
    }
    for (int i = 0; i < 8; i++) {
        int nf = f + knightOff[i][0], nr = r + knightOff[i][1];
        if (on_board(nf, nr) && p->board[nr * 8 + nf] == PC(KNIGHT, by)) a |= 1ULL << (nr * 8 + nf);
    }
    for (int i = 0; i < 8; i++) {
        int nf = f + kingOff[i][0], nr = r + kingOff[i][1];
        if (on_board(nf, nr) && p->board[nr * 8 + nf] == PC(KING, by)) a |= 1ULL << (nr * 8 + nf);
    }
#ifdef OCC_BB
    if (!bb_ready) bb_init();
    uint64_t bq = p->bb[by][BISHOP] | p->bb[by][QUEEN];
    if (bq) a |= bq & bb_att(sq, p->occ, 1);
    uint64_t rq = p->bb[by][ROOK] | p->bb[by][QUEEN];
    if (rq) a |= rq & bb_att(sq, p->occ, 0);
#else
    for (int i = 0; i < 4; i++) {
        int nf = f, nr = r;
        for (;;) {
            nf += bishopDir[i][0]; nr += bishopDir[i][1];
            if (!on_board(nf, nr)) break;
            int pc = p->board[nr * 8 + nf];
            if (!pc) continue;
            if (PCCOL(pc) == by && (PT(pc) == BISHOP || PT(pc) == QUEEN)) a |= 1ULL << (nr * 8 + nf);
            break;
        }
    }
    for (int i = 0; i < 4; i++) {
        int nf = f, nr = r;
        for (;;) {
            nf += rookDir[i][0]; nr += rookDir[i][1];
            if (!on_board(nf, nr)) break;
            int pc = p->board[nr * 8 + nf];
            if (!pc) continue;
            if (PCCOL(pc) == by && (PT(pc) == ROOK || PT(pc) == QUEEN)) a |= 1ULL << (nr * 8 + nf);
            break;
        }
    }
#endif
    return a;
}

/* The squares a piece could interpose on: strictly between two aligned squares.
   Zero when the two are not on a rank, file or diagonal. */
uint64_t between_mask(int a, int b) {
    int af = a & 7, ar = a >> 3, bf = b & 7, br = b >> 3;
    int df = (bf > af) - (bf < af), dr = (br > ar) - (br < ar);
    if (df && dr && (bf - af) * (bf - af) != (br - ar) * (br - ar)) return 0;
    if (!df && !dr) return 0;
    uint64_t m = 0;
    int f = af + df, r = ar + dr;
    while (f != bf || r != br) {
        if (!on_board(f, r)) return 0;
        m |= 1ULL << (r * 8 + f);
        f += df; r += dr;
    }
    return m;
}
#endif /* EVASION_GEN */

#ifdef LEGAL_PRETEST
/* ---- Legality pre-test ---------------------------------------------------
   The make-then-test loop pays a make, an in_check and an unmake for every
   pseudo-legal move, and a move that leaves the king in check is thrown away
   after that cost. Three levels decide a move without making it:

   level 1, pins. A king's eight rays are walked to the first blocker. When that
   blocker is ours and the next blocker behind it is an enemy rook or queen on a
   rank or file, or an enemy bishop or queen on a diagonal, the first piece is
   pinned and may only move along the line through the king and the pinner.

   level 2, check. In check, any of the three escapes may be the answer (move the
   king, block, capture), and a pin does not by itself forbid a capture of the
   pinner, so the move is left to make-and-test.

   level 3, king moves. A king may not step onto a square attacked by the enemy
   once its own square is empty, which is square_attacked on the occupancy
   without the king. Castling and en passant are left to make-and-test: castling
   because the generator has already vetted the path, en passant because it
   empties two squares at once and the pin rays do not describe that.

   A move the pre-test calls legal in a position that is not in check cannot
   expose the king: it is not a king move, it is not en passant, and if its
   piece is not pinned nothing it does can uncover an attack on the king. That
   is what lets the post-make in_check test be skipped, not only the make. */
unsigned long long g_c_pre_legal = 0, g_c_pre_illegal = 0, g_c_pre_undec = 0;
unsigned long long g_c_inchk_node = 0;   /* nodes whose side to move is in check */


void pretest_init(const Position *p, Pretest *pt) {
    pt->pinned = 0;
    int ksq = p->king[p->side];
    if (ksq < 0) return;
    int side = p->side, opp = side ^ 1;
#ifdef OCC_BB
    /* Bitboards: the first blocker on each ray comes from a bit scan of the ray
       against the occupancy, and the second from the ray of that blocker, so the
       whole scan is eight ANDs and up to sixteen scans with no mailbox walk. */
    if (!bb_ready) bb_init();
    uint64_t occ = p->occ;
    for (int d = 0; d < 8; d++) {
        uint64_t blk = BB_RAY[ksq][d] & occ;
        if (!blk) continue;
        int b1 = pre_inc[d] ? __builtin_ctzll(blk) : 63 - __builtin_clzll(blk);
        int pc1 = p->board[b1];
        if (!pc1 || PCCOL(pc1) != side) continue;   /* enemy first: no pin here */
        uint64_t blk2 = BB_RAY[b1][d] & occ;
        if (!blk2) continue;
        int b2 = pre_inc[d] ? __builtin_ctzll(blk2) : 63 - __builtin_clzll(blk2);
        int pc2 = p->board[b2];
        if (PCCOL(pc2) != opp) continue;
        int t = PT(pc2);
        int orth = (pre_dir[d][0] == 0 || pre_dir[d][1] == 0);
        if ((orth && (t == ROOK || t == QUEEN)) || (!orth && (t == BISHOP || t == QUEEN))) {
            pt->pinned |= 1ULL << b1;
            pt->ray[b1] = (BB_RAY[ksq][d] & ~BB_RAY[b2][d]) | (1ULL << ksq);
        }
    }
#else
    int kf = ksq & 7, kr = ksq >> 3;
    for (int d = 0; d < 8; d++) {
        int df = pre_dir[d][0], dr = pre_dir[d][1];
        int orth = (df == 0 || dr == 0);
        int f = kf, r = kr, first = -1;
        uint64_t line = 0;
        for (;;) {
            f += df; r += dr;
            if (!on_board(f, r)) break;
            int s = r * 8 + f;
            line |= 1ULL << s;
            int pc = p->board[s];
            if (!pc) continue;
            if (first < 0) {
                if (PCCOL(pc) == side) { first = s; continue; }
                break;   /* an enemy piece blocks first: no pin on this ray */
            }
            if (PCCOL(pc) == opp) {
                int t = PT(pc);
                if ((orth && (t == ROOK || t == QUEEN)) || (!orth && (t == BISHOP || t == QUEEN))) {
                    pt->pinned |= 1ULL << first;
                    pt->ray[first] = line | (1ULL << ksq);
                }
            }
            break;
        }
    }
#endif
}

/* May the king stand on `to` once it has left `from`? */
static int pretest_king_ok(const Position *p, int from, int to) {
#ifdef OCC_BB
    if (!bb_ready) bb_init();
    Position tmp = *p;
    tmp.occ &= ~(1ULL << from);
    return square_attacked(&tmp, to, p->side ^ 1) ? PRETEST_ILLEGAL : PRETEST_LEGAL;
#else
    (void)p; (void)from; (void)to;
    return PRETEST_UNDECIDED;   /* the mailbox walk cannot see the vacated square */
#endif
}

int pretest_move(const Position *p, const Move *m, int in_check_now, const Pretest *pt) {
    if (in_check_now) return PRETEST_UNDECIDED;                    /* level 2 */
    if (m->flags & (FLAG_EP | FLAG_CASTLE)) return PRETEST_UNDECIDED;
    int pc = p->board[m->from];
    if (!pc) return PRETEST_UNDECIDED;
#ifdef LEGAL_PRETEST_NO_KING
    if (PT(pc) == KING) return PRETEST_UNDECIDED;   /* level 3 off: measure without it */
#else
    if (PT(pc) == KING) return pretest_king_ok(p, m->from, m->to); /* level 3 */
#endif
    if (pt->pinned & (1ULL << m->from))                            /* level 1 */
        return (pt->ray[m->from] & (1ULL << m->to)) ? PRETEST_LEGAL : PRETEST_ILLEGAL;
    return PRETEST_LEGAL;
}
#endif /* LEGAL_PRETEST */

void make_move(Position *p, const Move *m, Undo *u) {
    extern unsigned long long g_c_make;
    g_c_make++;
    int side = p->side;
    u->castling = p->castling;
    u->ep = p->ep;
    u->halfmove = p->halfmove;
    u->king[0] = p->king[0];
    u->king[1] = p->king[1];
    u->key = p->key;

    uint64_t k = p->key;
    k ^= zob_castle[p->castling];
    if (p->ep >= 0) k ^= zob_ep[p->ep & 7];

    int pc = p->board[m->from];
    int t = PT(pc);
    u->moved = pc;
    int capSq = m->to;
    if (m->flags & FLAG_EP) capSq = (side == WHITE) ? m->to - 8 : m->to + 8;
    int cap = p->board[capSq];
    u->captured = cap;
    if (cap) {
        p->board[capSq] = EMPTY;
        k ^= zob_piece[cap][capSq];
#ifdef OCC_BB
        p->occ ^= bb_bit(capSq);
        p->bb[PCCOL(cap)][PT(cap)] ^= bb_bit(capSq);
#endif
    }

    int newpc = m->promo ? PC(m->promo, side) : pc;
    p->board[m->to] = newpc;
    p->board[m->from] = EMPTY;
#ifdef OCC_BB
    p->occ ^= bb_bit(m->from) ^ bb_bit(m->to);
    p->bb[side][t] ^= bb_bit(m->from);
    p->bb[side][PT(newpc)] ^= bb_bit(m->to);
#endif
    k ^= zob_piece[pc][m->from];
    k ^= zob_piece[newpc][m->to];

    if (m->flags & FLAG_CASTLE) {
        int rookFrom = 0, rookTo = 0;
        switch (m->to) {
            case 6:  rookFrom = 7;  rookTo = 5;  break;
            case 2:  rookFrom = 0;  rookTo = 3;  break;
            case 62: rookFrom = 63; rookTo = 61; break;
            case 58: rookFrom = 56; rookTo = 59; break;
        }
        int rook = p->board[rookFrom];
        p->board[rookTo] = rook;
        p->board[rookFrom] = EMPTY;
#ifdef OCC_BB
        p->occ ^= bb_bit(rookFrom) ^ bb_bit(rookTo);
        p->bb[side][ROOK] ^= bb_bit(rookFrom) ^ bb_bit(rookTo);
#endif
        k ^= zob_piece[rook][rookFrom];
        k ^= zob_piece[rook][rookTo];
    }
    if (t == KING) p->king[side] = m->to;

    p->castling &= castle_mask[m->from] & castle_mask[m->to];
    p->ep = -1;
    if (m->flags & FLAG_DOUBLE) p->ep = (m->from + m->to) / 2;
    if (t == PAWN || cap) p->halfmove = 0; else p->halfmove++;
    if (side == BLACK) p->fullmove++;
    p->side ^= 1;

    k ^= zob_castle[p->castling];
    if (p->ep >= 0) k ^= zob_ep[p->ep & 7];
    k ^= zob_side;
    p->key = k;
#ifdef OCC_VERIFY
    occ_check(p, "make_move");
#endif
    nnue_push(m, u);
}

void unmake_move(Position *p, const Move *m, const Undo *u) {
    nnue_pop();
    p->side ^= 1;
    int side = p->side;
    if (side == BLACK) p->fullmove--;
    p->castling = u->castling;
    p->ep = u->ep;
    p->halfmove = u->halfmove;
    p->king[0] = u->king[0];
    p->king[1] = u->king[1];
    p->key = u->key;

    int pc = p->board[m->to];
    if (m->promo) pc = PC(PAWN, side);
#ifdef OCC_BB
    {
        int was = p->board[m->to];
        p->occ ^= bb_bit(m->from) ^ bb_bit(m->to);
        p->bb[side][PT(was)] ^= bb_bit(m->to);
        p->bb[side][PT(pc)] ^= bb_bit(m->from);
    }
#endif
    p->board[m->from] = pc;
    p->board[m->to] = EMPTY;

    if (m->flags & FLAG_CASTLE) {
        int rookFrom = -1, rookTo = -1;
        switch (m->to) {
            case 6:  rookFrom = 7;  rookTo = 5;  break;
            case 2:  rookFrom = 0;  rookTo = 3;  break;
            case 62: rookFrom = 63; rookTo = 61; break;
            case 58: rookFrom = 56; rookTo = 59; break;
        }
        if (rookFrom >= 0) {
            p->board[rookFrom] = p->board[rookTo];
            p->board[rookTo] = EMPTY;
#ifdef OCC_BB
            p->occ ^= bb_bit(rookFrom) ^ bb_bit(rookTo);
            p->bb[side][ROOK] ^= bb_bit(rookFrom) ^ bb_bit(rookTo);
#endif
        }
    }
    if (u->captured) {
        int capSq = m->to;
        if (m->flags & FLAG_EP) capSq = (side == WHITE) ? m->to - 8 : m->to + 8;
        p->board[capSq] = u->captured;
#ifdef OCC_BB
        p->occ ^= bb_bit(capSq);
        p->bb[PCCOL(u->captured)][PT(u->captured)] ^= bb_bit(capSq);
#endif
    }
#ifdef OCC_VERIFY
    occ_check(p, "unmake_move");
#endif
}

void make_null(Position *p, Undo *u) {
    u->captured = 0;
    u->castling = p->castling;
    u->ep = p->ep;
    u->halfmove = p->halfmove;
    u->king[0] = p->king[0];
    u->king[1] = p->king[1];
    u->key = p->key;
    uint64_t k = p->key;
    if (p->ep >= 0) k ^= zob_ep[p->ep & 7];
    p->ep = -1;
    p->halfmove++;
    p->side ^= 1;
    k ^= zob_side;
    p->key = k;
    nnue_push_null();
}

void unmake_null(Position *p, Undo *u) {
    nnue_pop();
    p->side ^= 1;
    p->ep = u->ep;
    p->halfmove = u->halfmove;
    p->key = u->key;
}

void move_to_str(const Move *m, char *buf) {
    buf[0] = 'a' + (m->from & 7);
    buf[1] = '1' + (m->from >> 3);
    buf[2] = 'a' + (m->to & 7);
    buf[3] = '1' + (m->to >> 3);
    buf[4] = 0;
    if (m->promo) {
        const char *p = " pnbrqk";
        buf[4] = p[m->promo];
        buf[5] = 0;
    }
}

int parse_move(const Position *p, const char *s, Move *out) {
    Move list[MAX_MOVES];
    int n = gen_legal(p, list);
    char buf[8];
    for (int i = 0; i < n; i++) {
        move_to_str(&list[i], buf);
        if (strcmp(buf, s) == 0) { *out = list[i]; return 1; }
    }
    return 0;
}
