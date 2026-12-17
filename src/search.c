#include "chess.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#define MATE 32000
#define INF 32001
#define MAX_HIST 2048

static const int CVAL[7] = {0, 100, 320, 330, 500, 900, 20000};

typedef struct {
    uint64_t nodes, node_limit;
    double start, time_limit;
    int stopped;
    int depth, seldepth;
    Move best;
    uint64_t keys[MAX_HIST];
    int keyCount;
    Move killers[MAX_PLY][2];
    int history[2][64][64];
    int hash_mb;
} SearchState;

static SearchState S;
static int g_quiet = 0;
static int g_lastScore = 0;
void search_set_quiet(int q) { g_quiet = q; }
int search_last_score(void) { return g_lastScore; }

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

void search_init(void) {
    memset(&S, 0, sizeof(S));
    S.hash_mb = 16;
    tt_init(S.hash_mb);
    eval_init();
}

int search_is_stopped(void) { return S.stopped; }
void search_stop(void) { S.stopped = 1; }

static int check_limits(void) {
    if (S.node_limit && S.nodes >= S.node_limit) return 1;
    if (S.time_limit > 0 && now_sec() - S.start >= S.time_limit) return 1;
    return 0;
}

static int has_nonpawn(const Position *p, int side) {
    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc || PCCOL(pc) != side) continue;
        int t = PT(pc);
        if (t == KNIGHT || t == BISHOP || t == ROOK || t == QUEEN) return 1;
    }
    return 0;
}

static int is_repetition(const Position *p) {
    int start = S.keyCount - 2;
    int limit = p->halfmove;
    for (int i = start; i >= 0 && (start - i) <= limit; i -= 2)
        if (S.keys[i] == p->key) return 1;
    return 0;
}

static void score_moves(const Position *p, Move *list, int *scores, int n, uint16_t ttMove, int ply) {
    for (int i = 0; i < n; i++) {
        int sc;
        if (ttMove && pack_move(&list[i]) == ttMove) {
            sc = 1 << 24;
        } else if (list[i].flags & FLAG_CAP) {
            int victim = p->board[list[i].to];
            int vv = victim ? CVAL[PT(victim)] : CVAL[PAWN];
            sc = (1 << 21) + vv * 16 - PT(p->board[list[i].from]);
        } else if (list[i].promo) {
            sc = (1 << 21) + CVAL[list[i].promo] * 16;
        } else {
            sc = S.history[p->side][list[i].from][list[i].to];
            if (S.killers[ply][0].from == list[i].from && S.killers[ply][0].to == list[i].to &&
                S.killers[ply][0].promo == list[i].promo)
                sc = (1 << 20);
            else if (S.killers[ply][1].from == list[i].from && S.killers[ply][1].to == list[i].to &&
                     S.killers[ply][1].promo == list[i].promo)
                sc = (1 << 20) - 1;
        }
        scores[i] = sc;
    }
}

static void sort_moves(Move *list, int *scores, int n) {
    for (int i = 1; i < n; i++) {
        Move m = list[i];
        int s = scores[i];
        int j = i - 1;
        while (j >= 0 && scores[j] < s) {
            list[j + 1] = list[j];
            scores[j + 1] = scores[j];
            j--;
        }
        list[j + 1] = m;
        scores[j + 1] = s;
    }
}

static int quiesce(Position *p, int alpha, int beta, int ply) {
    if ((S.nodes & 1023) == 0 && check_limits()) S.stopped = 1;
    if (S.stopped) return 0;
    S.nodes++;
    if (ply > S.seldepth) S.seldepth = ply;
    if (ply >= MAX_PLY - 2) return evaluate(p);

    int inChk = in_check(p, p->side);
    int best;
    Move list[MAX_MOVES];
    int n, cnt = 0;
    Move caps[MAX_MOVES];
    int scores[MAX_MOVES];

    if (inChk) {
        best = -INF;
    } else {
        int stand = evaluate(p);
        if (stand >= beta) return stand;
        if (stand > alpha) alpha = stand;
        best = stand;
    }

    n = gen_moves(p, list);
    for (int i = 0; i < n; i++) {
        int isCap = (list[i].flags & FLAG_CAP);
        if (!inChk && !isCap && !list[i].promo) continue;
        if (!inChk && isCap) {
            int victim = p->board[list[i].to];
            int vv = victim ? CVAL[PT(victim)] : CVAL[PAWN];
            if (best + vv + 200 < alpha) continue; /* delta pruning */
        }
        caps[cnt] = list[i];
        scores[cnt] = 0;
        if (isCap) {
            int victim = p->board[list[i].to];
            int vv = victim ? CVAL[PT(victim)] : CVAL[PAWN];
            scores[cnt] = vv * 16 - PT(p->board[list[i].from]);
        }
        if (list[i].promo) scores[cnt] += CVAL[list[i].promo] * 16;
        cnt++;
    }
    sort_moves(caps, scores, cnt);

    int legal = 0;
    for (int i = 0; i < cnt; i++) {
        Undo u;
        make_move(p, &caps[i], &u);
        if (in_check(p, p->side ^ 1)) { unmake_move(p, &caps[i], &u); continue; }
        legal++;
        int sc = -quiesce(p, -beta, -alpha, ply + 1);
        unmake_move(p, &caps[i], &u);
        if (S.stopped) return 0;
        if (sc > best) best = sc;
        if (sc > alpha) {
            alpha = sc;
            if (alpha >= beta) break;
        }
    }
    if (inChk && legal == 0) return -MATE + ply;
    return best;
}

static int negamax(Position *p, int depth, int alpha, int beta, int ply);

int quiesce_score(Position *p) {
    S.nodes = 0;
    S.node_limit = 0;
    S.time_limit = 0.0;
    S.stopped = 0;
    S.keyCount = 0;
    return quiesce(p, -INF, INF, 0);
}

static int negamax_inner(Position *p, int depth, int alpha, int beta, int ply) {
    if ((S.nodes & 1023) == 0 && check_limits()) S.stopped = 1;
    if (S.stopped) return 0;

    if (ply >= MAX_PLY - 2) return evaluate(p);

    if (ply > 0) {
        if (p->halfmove >= 100) return 0;
        if (is_repetition(p)) return 0;
        int ma = alpha, mb = beta;
        if (ma < -MATE + ply) ma = -MATE + ply;
        if (mb > MATE - ply - 1) mb = MATE - ply - 1;
        if (ma >= mb) return ma;
        alpha = ma;
        beta = mb;
    }

    int inChk = in_check(p, p->side);
    if (inChk && depth < 8) depth++;

    if (depth <= 0) return quiesce(p, alpha, beta, ply);

    S.nodes++;
    if (ply > S.seldepth) S.seldepth = ply;

    int ttScore = 0, ttDepth = 0, ttFlag = 0;
    uint16_t ttMove = 0;
    int ttHit = tt_probe(p->key, &ttScore, &ttDepth, &ttFlag, &ttMove);
    if (ttHit) {
        if (ttScore > MATE - 500) ttScore -= ply;
        else if (ttScore < -MATE + 500) ttScore += ply;
        if (ply > 0 && ttDepth >= depth) {
            if (ttFlag == 1 || (ttFlag == 2 && ttScore >= beta) || (ttFlag == 3 && ttScore <= alpha))
                return ttScore;
        }
    }

    /* null move pruning */
    if (!inChk && ply > 0 && depth >= 3 && beta < MATE - 500 && has_nonpawn(p, p->side)) {
        Undo u;
        make_null(p, &u);
        int r = 2 + depth / 6;
        int sc = -negamax(p, depth - 1 - r, -beta, -beta + 1, ply + 1);
        unmake_null(p, &u);
        if (S.stopped) return 0;
        if (sc >= beta) return beta;
    }

    Move list[MAX_MOVES];
    int scores[MAX_MOVES];
    int n = gen_moves(p, list);
    score_moves(p, list, scores, n, ttMove, ply);
    sort_moves(list, scores, n);

    int best = -INF, legal = 0, origAlpha = alpha;
    Move bestMove;
    memset(&bestMove, 0, sizeof(bestMove));

    for (int i = 0; i < n; i++) {
        Undo u;
        make_move(p, &list[i], &u);
        if (in_check(p, p->side ^ 1)) { unmake_move(p, &list[i], &u); continue; }
        legal++;
        int sc;
        if (legal == 1) {
            sc = -negamax(p, depth - 1, -beta, -alpha, ply + 1);
        } else {
            int red = 0;
            if (depth >= 3 && legal > 3 && !(list[i].flags & FLAG_CAP) && !list[i].promo && !inChk)
                red = 1 + (legal > 8) + (depth >= 6);
            if (red > depth - 2) red = depth - 2;
            if (red < 0) red = 0;
            sc = -negamax(p, depth - 1 - red, -alpha - 1, -alpha, ply + 1);
            if (sc > alpha && red > 0) sc = -negamax(p, depth - 1, -alpha - 1, -alpha, ply + 1);
            if (sc > alpha && sc < beta) sc = -negamax(p, depth - 1, -beta, -alpha, ply + 1);
        }
        unmake_move(p, &list[i], &u);
        if (S.stopped) return 0;
        if (sc > best) { best = sc; bestMove = list[i]; }
        if (sc > alpha) {
            alpha = sc;
            if (alpha >= beta) {
                if (!(list[i].flags & FLAG_CAP)) {
                    if (!(S.killers[ply][0].from == list[i].from && S.killers[ply][0].to == list[i].to))
                    {
                        S.killers[ply][1] = S.killers[ply][0];
                        S.killers[ply][0] = list[i];
                    }
                    int *h = &S.history[p->side][list[i].from][list[i].to];
                    *h += depth * depth;
                    if (*h > (1 << 19)) {
                        for (int a = 0; a < 2; a++)
                            for (int b = 0; b < 64; b++)
                                for (int c = 0; c < 64; c++) S.history[a][b][c] /= 2;
                    }
                }
                break;
            }
        }
    }

    if (legal == 0) return inChk ? -MATE + ply : 0;

    int stored = best;
    if (stored > MATE - 500) stored += ply;
    else if (stored < -MATE + 500) stored -= ply;
    int flag = (best <= origAlpha) ? 3 : (best >= beta) ? 2 : 1;
    tt_store(p->key, stored, depth, flag, pack_move(&bestMove));
    return best;
}

static int negamax(Position *p, int depth, int alpha, int beta, int ply) {
    if (S.keyCount >= MAX_HIST - 2) return evaluate(p);
    S.keys[S.keyCount++] = p->key;
    int r = negamax_inner(p, depth, alpha, beta, ply);
    S.keyCount--;
    return r;
}

static int root_search(Position *p, int depth, int *outScore) {
    Move list[MAX_MOVES];
    int scores[MAX_MOVES];
    uint16_t ttMove = 0;
    int s, d, f;
    uint16_t tm;
    if (tt_probe(p->key, &s, &d, &f, &tm)) ttMove = tm;

    S.keyCount = 0;
    S.keys[S.keyCount++] = p->key;

    int n = gen_moves(p, list);
    score_moves(p, list, scores, n, ttMove, 0);
    sort_moves(list, scores, n);

    int alpha = -INF, beta = INF, best = -INF, legal = 0;
    Move bestMove;
    memset(&bestMove, 0, sizeof(bestMove));

    for (int i = 0; i < n; i++) {
        Undo u;
        make_move(p, &list[i], &u);
        if (in_check(p, p->side ^ 1)) { unmake_move(p, &list[i], &u); continue; }
        legal++;
        int sc;
        if (legal == 1) {
            sc = -negamax(p, depth - 1, -beta, -alpha, 1);
        } else {
            sc = -negamax(p, depth - 1, -alpha - 1, -alpha, 1);
            if (sc > alpha) sc = -negamax(p, depth - 1, -beta, -alpha, 1);
        }
        unmake_move(p, &list[i], &u);
        if (S.stopped) return 0;
        if (sc > best) { best = sc; bestMove = list[i]; }
        if (sc > alpha) alpha = sc;
    }
    if (legal == 0) {
        *outScore = in_check(p, p->side) ? -MATE : 0;
        memset(&S.best, 0, sizeof(S.best));
        return 0;
    }
    S.best = bestMove;
    *outScore = best;
    tt_store(p->key, best, depth, 1, pack_move(&bestMove));
    return 1;
}

void search_go(Position *p, uint64_t nodes, double movetime, int maxdepth) {
    S.nodes = 0;
    S.node_limit = nodes;
    S.time_limit = movetime;
    S.stopped = 0;
    S.seldepth = 0;
    S.depth = 0;
    S.start = now_sec();
    S.keyCount = 0;
    memset(S.killers, 0, sizeof(S.killers));
    memset(S.history, 0, sizeof(S.history));
    tt_new_search();

    Move best = {0};
    int score = 0;
    int have = 0;
    int limit = (maxdepth > 0) ? maxdepth : MAX_PLY - 8;

    for (int d = 1; d <= limit; d++) {
        S.keyCount = 0;
        int sc = 0;
        int ok = root_search(p, d, &sc);
        if (S.stopped) break;
        if (!ok) { score = sc; have = 1; break; }
        score = sc;
        have = 1;
        best = S.best;
        S.depth = d;
        g_lastScore = score;
        char mv[8];
        move_to_str(&best, mv);
        double el = now_sec() - S.start;
        uint64_t nps = el > 0 ? (uint64_t)(S.nodes / el) : 0;
        if (g_quiet) { /* no info output */ }
        else if (score > MATE - 500) printf("info depth %d seldepth %d score mate %d nodes %llu nps %llu time %d pv %s\n",
                                       d, S.seldepth, (MATE - score + 1) / 2, (unsigned long long)S.nodes,
                                       (unsigned long long)nps, (int)(el * 1000), mv);
        else if (score < -MATE + 500) printf("info depth %d seldepth %d score mate -%d nodes %llu nps %llu time %d pv %s\n",
                                             d, S.seldepth, (MATE + score + 1) / 2, (unsigned long long)S.nodes,
                                             (unsigned long long)nps, (int)(el * 1000), mv);
        else printf("info depth %d seldepth %d score cp %d nodes %llu nps %llu time %d pv %s\n",
                    d, S.seldepth, score, (unsigned long long)S.nodes,
                    (unsigned long long)nps, (int)(el * 1000), mv);
        fflush(stdout);
        if (score > MATE - 500 || score < -MATE + 500) break;
        if (S.time_limit > 0 && now_sec() - S.start > 0.55 * S.time_limit) break;
        if (S.node_limit && S.nodes >= S.node_limit) break;
    }

    char mv[8];
    if (g_quiet) return;
    if (have) {
        move_to_str(&best, mv);
        printf("bestmove %s\n", mv);
    } else {
        /* stopped before the first completed iteration: fall back to first legal move */
        Move list[MAX_MOVES];
        int n = gen_legal(p, list);
        if (n > 0) { move_to_str(&list[0], mv); printf("bestmove %s\n", mv); }
        else printf("bestmove 0000\n");
    }
    fflush(stdout);
}
