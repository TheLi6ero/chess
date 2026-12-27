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
}

int in_check(const Position *p, int color) {
    extern unsigned long long g_c_check;
    g_c_check++;
    if (p->king[color] < 0) return 0;
    return square_attacked(p, p->king[color], color ^ 1);
}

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
    }

    int newpc = m->promo ? PC(m->promo, side) : pc;
    p->board[m->to] = newpc;
    p->board[m->from] = EMPTY;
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
    p->board[m->from] = pc;
    p->board[m->to] = EMPTY;

    if (m->flags & FLAG_CASTLE) {
        switch (m->to) {
            case 6:  p->board[7]  = p->board[5];  p->board[5]  = EMPTY; break;
            case 2:  p->board[0]  = p->board[3];  p->board[3]  = EMPTY; break;
            case 62: p->board[63] = p->board[61]; p->board[61] = EMPTY; break;
            case 58: p->board[56] = p->board[59]; p->board[59] = EMPTY; break;
        }
    }
    if (u->captured) {
        int capSq = m->to;
        if (m->flags & FLAG_EP) capSq = (side == WHITE) ? m->to - 8 : m->to + 8;
        p->board[capSq] = u->captured;
    }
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
