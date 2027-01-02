#include "chess.h"
#include <stddef.h>

static const int knightOff[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
static const int kingOff[8][2]   = {{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}};
static const int bishopDir[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
static const int rookDir[4][2]   = {{1,0},{-1,0},{0,1},{0,-1}};

static int on_board(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }

static void add(Move *list, int *n, int from, int to, int promo, int flags) {
    list[*n].from = from; list[*n].to = to;
    list[*n].promo = promo; list[*n].flags = flags;
    (*n)++;
}

static void add_pawn_move(Move *list, int *n, int from, int to, int flags, int promoRank, int rank) {
    if (rank == promoRank) {
        add(list, n, from, to, QUEEN, flags);
        add(list, n, from, to, ROOK, flags);
        add(list, n, from, to, BISHOP, flags);
        add(list, n, from, to, KNIGHT, flags);
    } else {
        add(list, n, from, to, 0, flags);
    }
}

unsigned long long g_c_gen = 0, g_c_make = 0, g_c_score = 0, g_c_sort = 0;
/* gen_moves and gen_tactical share g_c_gen; these split it, and count how many
   moves the generators actually emit, so a per-call cost and a per-node count
   stay separate. */
unsigned long long g_c_gen_full = 0, g_c_gen_tac = 0, g_c_gen_moves = 0;
/* These three count inside the generators, so they are compiled out of a release
   build: a per-call increment in the hottest function is a cost the release line
   should not carry. `make instrument` and profc read them. */
#ifdef INSTRUMENT
#define GINC(x) ((x)++)
#else
#define GINC(x) ((void)0)
#endif

#ifdef MB_BITBOARDS
/* ---- Bitboard generation -------------------------------------------------
   The mailbox generators below walk all 64 squares for every node and read the
   board once per square. These emit the same moves in the same order, so the
   list is identical and the tree cannot move: pieces come from their bitboards in
   ascending square order, knights and kings from precomputed attack tables, and
   sliders from the attack tables already used by square_attacked, masked per
   direction so the emission order stays the outward walk the mailbox does. */
static int addb(Move *list, int n, int from, int to, int promo, int flags) {
    list[n].from = from; list[n].to = to; list[n].promo = promo; list[n].flags = flags;
    return n + 1;
}
static int add_pawn_b(Move *list, int n, int from, int to, int flags, int promoRank, int rank) {
    if (rank == promoRank) {
        n = addb(list, n, from, to, QUEEN, flags);
        n = addb(list, n, from, to, ROOK, flags);
        n = addb(list, n, from, to, BISHOP, flags);
        n = addb(list, n, from, to, KNIGHT, flags);
    } else {
        n = addb(list, n, from, to, 0, flags);
    }
    return n;
}

static uint64_t MB_KN[64], MB_KG[64];
static int mb_ready = 0;
static const int mb_inc[8] = {1, 0, 1, 0, 1, 0, 1, 0};   /* pre_dir order */

static void mb_init(void) {
    for (int sq = 0; sq < 64; sq++) {
        int f = sq & 7, r = sq >> 3;
        uint64_t k = 0, g = 0;
        for (int i = 0; i < 8; i++) {
            int nf = f + knightOff[i][0], nr = r + knightOff[i][1];
            if (on_board(nf, nr)) k |= 1ULL << (nr * 8 + nf);
            nf = f + kingOff[i][0]; nr = r + kingOff[i][1];
            if (on_board(nf, nr)) g |= 1ULL << (nr * 8 + nf);
        }
        MB_KN[sq] = k; MB_KG[sq] = g;
    }
    mb_ready = 1;
}

static int emit_set(Move *list, int n, int from, uint64_t set, int inc,
                    uint64_t occ, uint64_t ours, int tac) {
    while (set) {
        int to = inc ? __builtin_ctzll(set) : 63 - __builtin_clzll(set);
        set &= ~(1ULL << to);
        uint64_t b = 1ULL << to;
        if (!(occ & b)) {
            if (!tac) n = addb(list, n, from, to, 0, FLAG_NONE);
            continue;
        }
        if (ours & b) continue;
        n = addb(list, n, from, to, 0, FLAG_CAP);
    }
    return n;
}

static int gen_bb(const Position *p, Move *list, int tac) {
    int n = 0;
    int side = p->side, opp = side ^ 1;
    uint64_t occ = p->occ;
    uint64_t ours = 0;
    for (int t = 0; t < 7; t++) ours |= p->bb[side][t];
    uint64_t theirs = occ & ~ours;
    int dir = (side == WHITE) ? 8 : -8;
    int startRank = (side == WHITE) ? 1 : 6;
    int promoRank = (side == WHITE) ? 6 : 1;
    int dr = (side == WHITE) ? 1 : -1;

    /* One pass over the side's own pieces in ascending square order, dispatching
       per square exactly as the mailbox does, so the emitted list is identical:
       same moves, same order, same flags. What the bitboards buy is that the
       empty squares are never visited and the slider rays come from a table
       instead of a walk. */
    uint64_t bb = ours;
    while (bb) {
        int sq = __builtin_ctzll(bb);
        bb &= bb - 1;
        int pc = p->board[sq];
        int t = PT(pc), f = sq & 7, r = sq >> 3;

        if (t == PAWN) {
            int one = sq + dir;
            if (r + dr >= 0 && r + dr < 8 && !(occ & (1ULL << one))) {
                if (r == promoRank) n = add_pawn_b(list, n, sq, one, FLAG_NONE, promoRank, r);
                else if (!tac) n = addb(list, n, sq, one, 0, FLAG_NONE);
                if (!tac && r == startRank && !(occ & (1ULL << (sq + 2 * dir))))
                    n = addb(list, n, sq, sq + 2 * dir, 0, FLAG_DOUBLE);
            }
            for (int df = -1; df <= 1; df += 2) {
                int nf = f + df, nr = r + dr;
                if (!on_board(nf, nr)) continue;
                int to = nr * 8 + nf;
                uint64_t b = 1ULL << to;
                if (theirs & b) n = add_pawn_b(list, n, sq, to, FLAG_CAP, promoRank, r);
                else if (!(occ & b) && p->ep >= 0 && to == p->ep)
                    n = addb(list, n, sq, to, 0, FLAG_EP | FLAG_CAP);
            }
        } else if (t == KNIGHT || t == KING) {
            const int (*offs)[2] = (t == KNIGHT) ? knightOff : kingOff;
            for (int i = 0; i < 8; i++) {
                int nf = f + offs[i][0], nr = r + offs[i][1];
                if (!on_board(nf, nr)) continue;
                int to = nr * 8 + nf;
                uint64_t b = 1ULL << to;
                if (ours & b) continue;
                if (tac && !(theirs & b)) continue;
                n = addb(list, n, sq, to, 0, (theirs & b) ? FLAG_CAP : FLAG_NONE);
            }
        } else {
            if (t != ROOK) {
                uint64_t att = bb_attacks(sq, occ, 1);
                for (int i = 0; i < 4; i++) {
                    int d = 4 + i;
                    uint64_t seg = att & bb_ray_from(sq, d);
                    if (seg) n = emit_set(list, n, sq, seg, mb_inc[d], occ, ours, tac);
                }
            }
            if (t != BISHOP) {
                uint64_t att = bb_attacks(sq, occ, 0);
                for (int i = 0; i < 4; i++) {
                    int d = i;
                    uint64_t seg = att & bb_ray_from(sq, d);
                    if (seg) n = emit_set(list, n, sq, seg, mb_inc[d], occ, ours, tac);
                }
            }
        }
    }

    /* castling: unchanged, and never part of a tactical list */
    if (!tac) {
        if (side == WHITE) {
            if ((p->castling & 1) && p->board[4] == PC(KING, WHITE) && p->board[7] == PC(ROOK, WHITE) &&
                p->board[5] == EMPTY && p->board[6] == EMPTY &&
                !square_attacked(p, 4, BLACK) && !square_attacked(p, 5, BLACK) && !square_attacked(p, 6, BLACK))
                n = addb(list, n, 4, 6, 0, FLAG_CASTLE);
            if ((p->castling & 2) && p->board[4] == PC(KING, WHITE) && p->board[0] == PC(ROOK, WHITE) &&
                p->board[1] == EMPTY && p->board[2] == EMPTY && p->board[3] == EMPTY &&
                !square_attacked(p, 4, BLACK) && !square_attacked(p, 3, BLACK) && !square_attacked(p, 2, BLACK))
                n = addb(list, n, 4, 2, 0, FLAG_CASTLE);
        } else {
            if ((p->castling & 4) && p->board[60] == PC(KING, BLACK) && p->board[63] == PC(ROOK, BLACK) &&
                p->board[61] == EMPTY && p->board[62] == EMPTY &&
                !square_attacked(p, 60, WHITE) && !square_attacked(p, 61, WHITE) && !square_attacked(p, 62, WHITE))
                n = addb(list, n, 60, 62, 0, FLAG_CASTLE);
            if ((p->castling & 8) && p->board[60] == PC(KING, BLACK) && p->board[56] == PC(ROOK, BLACK) &&
                p->board[57] == EMPTY && p->board[58] == EMPTY && p->board[59] == EMPTY &&
                !square_attacked(p, 60, WHITE) && !square_attacked(p, 59, WHITE) && !square_attacked(p, 58, WHITE))
                n = addb(list, n, 60, 58, 0, FLAG_CASTLE);
        }
    }
    (void)opp;
    return n;
}
#endif

int gen_moves(const Position *p, Move *list) {
    g_c_gen++;
    GINC(g_c_gen_full);
#ifdef MB_BITBOARDS
    if (!mb_ready) mb_init();
    {
        int n = gen_bb(p, list, 0);
        GINC(g_c_gen_moves);
        return n;
    }
#else
    int n = 0;
    int side = p->side, opp = side ^ 1;

    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc || PCCOL(pc) != side) continue;
        int t = PT(pc), f = sq & 7, r = sq >> 3;

        if (t == PAWN) {
            int dir = (side == WHITE) ? 8 : -8;
            int startRank = (side == WHITE) ? 1 : 6;
            int promoRank = (side == WHITE) ? 6 : 1;
            int one = sq + dir;
            if (on_board(f, r + (side == WHITE ? 1 : -1)) && p->board[one] == EMPTY) {
                add_pawn_move(list, &n, sq, one, FLAG_NONE, promoRank, r);
                if (r == startRank) {
                    int two = sq + 2 * dir;
                    if (p->board[two] == EMPTY) add(list, &n, sq, two, 0, FLAG_DOUBLE);
                }
            }
            for (int df = -1; df <= 1; df += 2) {
                int nf = f + df, nr = r + (side == WHITE ? 1 : -1);
                if (!on_board(nf, nr)) continue;
                int to = nr * 8 + nf;
                int cap = p->board[to];
                if (cap && PCCOL(cap) == opp) {
                    add_pawn_move(list, &n, sq, to, FLAG_CAP, promoRank, r);
                } else if (cap == EMPTY && to == p->ep && p->ep >= 0) {
                    add(list, &n, sq, to, 0, FLAG_EP | FLAG_CAP);
                }
            }
        } else if (t == KNIGHT || t == KING) {
            const int (*offs)[2] = (t == KNIGHT) ? knightOff : kingOff;
            for (int i = 0; i < 8; i++) {
                int nf = f + offs[i][0], nr = r + offs[i][1];
                if (!on_board(nf, nr)) continue;
                int to = nr * 8 + nf;
                int cap = p->board[to];
                if (cap && PCCOL(cap) == side) continue;
                add(list, &n, sq, to, 0, cap ? FLAG_CAP : FLAG_NONE);
            }
        } else {
            const int (*dirs)[2] = (t == BISHOP) ? bishopDir : (t == ROOK) ? rookDir : NULL;
            if (dirs) {
                for (int i = 0; i < 4; i++) {
                    int nf = f, nr = r;
                    for (;;) {
                        nf += dirs[i][0]; nr += dirs[i][1];
                        if (!on_board(nf, nr)) break;
                        int to = nr * 8 + nf;
                        int cap = p->board[to];
                        if (cap) {
                            if (PCCOL(cap) != side) add(list, &n, sq, to, 0, FLAG_CAP);
                            break;
                        }
                        add(list, &n, sq, to, 0, FLAG_NONE);
                    }
                }
            } else { /* queen: both directions */
                for (int pass = 0; pass < 2; pass++) {
                    const int (*ds)[2] = pass == 0 ? bishopDir : rookDir;
                    for (int i = 0; i < 4; i++) {
                        int nf = f, nr = r;
                        for (;;) {
                            nf += ds[i][0]; nr += ds[i][1];
                            if (!on_board(nf, nr)) break;
                            int to = nr * 8 + nf;
                            int cap = p->board[to];
                            if (cap) {
                                if (PCCOL(cap) != side) add(list, &n, sq, to, 0, FLAG_CAP);
                                break;
                            }
                            add(list, &n, sq, to, 0, FLAG_NONE);
                        }
                    }
                }
            }
        }
    }

    /* castling */
    if (side == WHITE) {
        if ((p->castling & 1) && p->board[4] == PC(KING, WHITE) && p->board[7] == PC(ROOK, WHITE) &&
            p->board[5] == EMPTY && p->board[6] == EMPTY &&
            !square_attacked(p, 4, BLACK) && !square_attacked(p, 5, BLACK) && !square_attacked(p, 6, BLACK))
            add(list, &n, 4, 6, 0, FLAG_CASTLE);
        if ((p->castling & 2) && p->board[4] == PC(KING, WHITE) && p->board[0] == PC(ROOK, WHITE) &&
            p->board[1] == EMPTY && p->board[2] == EMPTY && p->board[3] == EMPTY &&
            !square_attacked(p, 4, BLACK) && !square_attacked(p, 3, BLACK) && !square_attacked(p, 2, BLACK))
            add(list, &n, 4, 2, 0, FLAG_CASTLE);
    } else {
        if ((p->castling & 4) && p->board[60] == PC(KING, BLACK) && p->board[63] == PC(ROOK, BLACK) &&
            p->board[61] == EMPTY && p->board[62] == EMPTY &&
            !square_attacked(p, 60, WHITE) && !square_attacked(p, 61, WHITE) && !square_attacked(p, 62, WHITE))
            add(list, &n, 60, 62, 0, FLAG_CASTLE);
        if ((p->castling & 8) && p->board[60] == PC(KING, BLACK) && p->board[56] == PC(ROOK, BLACK) &&
            p->board[57] == EMPTY && p->board[58] == EMPTY && p->board[59] == EMPTY &&
            !square_attacked(p, 60, WHITE) && !square_attacked(p, 59, WHITE) && !square_attacked(p, 58, WHITE))
            add(list, &n, 60, 58, 0, FLAG_CASTLE);
    }
    g_c_gen_moves += (unsigned long long)n;
    return n;
#endif
}

/* Capture-and-promotion generator for quiescence: the same traversal in the
   same order as gen_moves, with the quiet moves not emitted. Order is preserved
   by construction, which is what makes it equivalent to generating everything
   and filtering afterwards. */
#ifdef EVASION_GEN
/* In check, keep only the moves that could possibly answer it: king moves, a
   capture of the checking piece, and a block when there is exactly one checker.
   Double check leaves king moves alone, which is the only answer to it. En
   passant is kept and left to make-and-test, because it empties two squares at
   once and can answer a check in ways this filter does not describe. */
int gen_evasions_filter(const Position *p, Move *list, int n) {
    int ksq = p->king[p->side];
    if (ksq < 0) return n;
    uint64_t chk = attackers_to(p, ksq, p->side ^ 1);
    if (!chk) return n;
    int dbl = (chk & (chk - 1)) != 0;
    uint64_t block = dbl ? 0 : between_mask(ksq, __builtin_ctzll(chk));
    g_c_evasion_in++;
    int m = 0;
    for (int i = 0; i < n; i++) {
        const Move *mv = &list[i];
        if (mv->from == ksq) { list[m++] = *mv; continue; }
        if (dbl) continue;
        if (mv->flags & FLAG_EP) { list[m++] = *mv; continue; }
        if ((1ULL << mv->to) & chk) { list[m++] = *mv; continue; }
        if (block && ((1ULL << mv->to) & block) && !(mv->flags & FLAG_CAP)) { list[m++] = *mv; continue; }
    }
    g_c_evasion_drop += (unsigned long long)(n - m);
    g_c_evasion_out++;
    return m;
}
#endif

int gen_tactical(const Position *p, Move *list) {
    g_c_gen++;
    GINC(g_c_gen_tac);
#ifdef MB_BITBOARDS
    if (!mb_ready) mb_init();
    return gen_bb(p, list, 1);
#else
    int n = 0;
    int side = p->side, opp = side ^ 1;

    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc || PCCOL(pc) != side) continue;
        int t = PT(pc), f = sq & 7, r = sq >> 3;

        if (t == PAWN) {
            int dir = (side == WHITE) ? 8 : -8;
            int startRank = (side == WHITE) ? 1 : 6;
            int promoRank = (side == WHITE) ? 6 : 1;
            int one = sq + dir;
            if (on_board(f, r + (side == WHITE ? 1 : -1)) && p->board[one] == EMPTY) {
                if (r == promoRank) add_pawn_move(list, &n, sq, one, FLAG_NONE, promoRank, r);
            }
            for (int df = -1; df <= 1; df += 2) {
                int nf = f + df, nr = r + (side == WHITE ? 1 : -1);
                if (!on_board(nf, nr)) continue;
                int to = nr * 8 + nf;
                int cap = p->board[to];
                if (cap && PCCOL(cap) == opp) {
                    add_pawn_move(list, &n, sq, to, FLAG_CAP, promoRank, r);
                } else if (cap == EMPTY && to == p->ep && p->ep >= 0) {
                    add(list, &n, sq, to, 0, FLAG_EP | FLAG_CAP);
                }
            }
        } else if (t == KNIGHT || t == KING) {
            const int (*offs)[2] = (t == KNIGHT) ? knightOff : kingOff;
            for (int i = 0; i < 8; i++) {
                int nf = f + offs[i][0], nr = r + offs[i][1];
                if (!on_board(nf, nr)) continue;
                int to = nr * 8 + nf;
                int cap = p->board[to];
                if (!cap) continue;
                if (PCCOL(cap) == side) continue;
                add(list, &n, sq, to, 0, FLAG_CAP);
            }
        } else {
            const int (*dirs)[2] = (t == BISHOP) ? bishopDir : (t == ROOK) ? rookDir : NULL;
            if (dirs) {
                for (int i = 0; i < 4; i++) {
                    int nf = f, nr = r;
                    for (;;) {
                        nf += dirs[i][0]; nr += dirs[i][1];
                        if (!on_board(nf, nr)) break;
                        int to = nr * 8 + nf;
                        int cap = p->board[to];
                        if (cap) {
                            if (PCCOL(cap) != side) add(list, &n, sq, to, 0, FLAG_CAP);
                            break;
                        }
                    }
                }
            } else { /* queen: both directions */
                for (int pass = 0; pass < 2; pass++) {
                    const int (*ds)[2] = pass == 0 ? bishopDir : rookDir;
                    for (int i = 0; i < 4; i++) {
                        int nf = f, nr = r;
                        for (;;) {
                            nf += ds[i][0]; nr += ds[i][1];
                            if (!on_board(nf, nr)) break;
                            int to = nr * 8 + nf;
                            int cap = p->board[to];
                            if (cap) {
                                if (PCCOL(cap) != side) add(list, &n, sq, to, 0, FLAG_CAP);
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    g_c_gen_moves += (unsigned long long)n;
    return n;
#endif
}
int gen_legal(const Position *p, Move *list) {
    Move pseudo[MAX_MOVES];
    Undo u;
    Position *mp = (Position *)p;
    int np = gen_moves(p, pseudo);
    int n = 0, side = p->side;
    for (int i = 0; i < np; i++) {
        make_move(mp, &pseudo[i], &u);
        if (!in_check(p, side)) list[n++] = pseudo[i];
        unmake_move(mp, &pseudo[i], &u);
    }
    return n;
}

uint64_t perft(Position *p, int depth) {
    if (depth == 0) return 1;
    Move list[MAX_MOVES];
    Undo u;
    int side = p->side;
    int n = gen_moves(p, list);
    uint64_t nodes = 0;
    for (int i = 0; i < n; i++) {
        make_move(p, &list[i], &u);
        if (!in_check(p, side)) {
            nodes += (depth == 1) ? 1 : perft(p, depth - 1);
        }
        unmake_move(p, &list[i], &u);
    }
    return nodes;
}

#ifdef LEGAL_PRETEST
/* The same walk with the legality pre-test in place of the make-and-test. A
   pre-test that is wrong in either direction changes the count, so equal counts
   at depth 5 are a differential over every position the walk reaches. */
uint64_t perft_pre(Position *p, int depth) {
    if (depth == 0) return 1;
    Move list[MAX_MOVES];
    Undo u;
    int side = p->side;
    int inChk = in_check(p, side);
    Pretest pt;
    if (!inChk) pretest_init(p, &pt);
    int n = gen_moves(p, list);
    uint64_t nodes = 0;
    for (int i = 0; i < n; i++) {
        int pre = pretest_move(p, &list[i], inChk, &pt);
        if (pre == PRETEST_ILLEGAL) continue;
        make_move(p, &list[i], &u);
        int bad = (pre == PRETEST_UNDECIDED) && in_check(p, side);
        if (!bad) nodes += (depth == 1) ? 1 : perft_pre(p, depth - 1);
        unmake_move(p, &list[i], &u);
    }
    return nodes;
}
#endif
