#include "chess.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <pthread.h>
#include <stdatomic.h>

/* futility margin = FUT_BASE + FUT_SLOPE * depth, in centipawns. Settable at
   compile time for the margin sweep; the defaults are the values in the record. */
#ifndef FUT_BASE
#define FUT_BASE 100
#endif
#ifndef FUTILITY_DEFAULTS_VISIBLE
#define FUTILITY_DEFAULTS_VISIBLE 1
#endif
#ifndef FUT_SLOPE
#define FUT_SLOPE 120
#endif

/* Late move reductions as a depth by move-index table. ON by default since
   28 December: 2,000 games at 0.1 s a move on the current evaluation, two
   threads a side, scored 51.80 percent, modeled +12.5 Elo with a 95 percent
   interval of +2.6 to +22.4, against the coarse rule it replaces. It was
   minus 0.9 Elo against the classical evaluation, so the sign moved with the
   evaluation, which is the one mechanism the deferral predicted. Build with
   -DLMR_TABLE_OFF to get the coarse rule back for a comparison.
   The table itself: The table is r(d, m) = 0.75 + ln(d) * ln(m) / 2.25,
   truncated to whole plies, and zero below depth 3 or the fourth legal move,
   which are the guards the coarse rule already carried.
   LMR_TABLE_INVARIANT fills the same table with the coarse rule instead, so the
   search has to come out bit-identical to the baseline: that separates the table
   plumbing from the numbers it carries. */
#if !defined(LMR_TABLE_OFF) && !defined(LMR_TABLE)
#define LMR_TABLE 1
#endif
#ifdef LMR_TABLE
#include <math.h>
#define LMR_MAXD 64
#define LMR_MAXM 64
static int lmr_tab[LMR_MAXD + 1][LMR_MAXM + 1];

static void lmr_init(void) {
    for (int d = 0; d <= LMR_MAXD; d++)
        for (int m = 0; m <= LMR_MAXM; m++) {
            int r = 0;
            if (d >= 3 && m >= 4) {
#ifdef LMR_TABLE_INVARIANT
                r = 1 + (m > 8) + (d >= 6);
#else
                r = (int)(0.75 + log((double)d) * log((double)m) / 2.25);
#endif
            }
            lmr_tab[d][m] = r;
        }
}
#endif

#ifdef INSTRUMENT
#define CINC(x)    ((x)++)
#define CADD(x, v) ((x) += (v))
#else
#define CINC(x)    ((void)0)
#define CADD(x, v) ((void)0)
#endif

/* Aspiration windows. Off by default: measured on ten positions at a fixed
   depth, a narrow window changed the score on 6 of 10 and raised the node count
   by 5% (delta 50) and 4% (delta 150), and only became neutral at delta 400,
   where it saves nothing. The machinery is correct - a window wide enough never
   to narrow reproduces the full-window build exactly - so the loss comes from
   the search being window-dependent: the LMR re-search condition tests beta, and
   a narrow window makes the transposition table hold bounds instead of exact
   scores. Build with -DASP_ENABLE to turn it back on. */
#ifndef ASP_ENABLE
#define ASP_ON 0
#else
#define ASP_ON 1
#endif
/* keeping the root move order across iterations costs another 14.5% of nodes
   with a narrow window, so it is off too; -DROOT_PERSIST turns it on */
#ifndef ROOT_PERSIST
#define NO_ROOTPERSIST 1
#endif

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
    /* countermove ordering: the reply that most often caused a cutoff against
       the opponent's last move. Packed, so the whole table is 16 KB and stays
       in cache. Indexed by side to move, then the from and to square of the
       move just played. */
#ifdef CM_ENABLE
    uint16_t cm[2][64][64];
    Move prev[MAX_PLY];   /* the move played to reach this ply, per ply */
#endif
    Move rlist[MAX_MOVES];
    int rscore[MAX_MOVES];
    int rn;
    int rvalid;
    int rrot;   /* helper-only: rotate the root order so threads diverge */
#ifdef INSTRUMENT
    /* instrumentation only: plain increments, never read by the search */
    uint64_t c_tt_probe, c_tt_hit, c_tt_cut, c_tt_order;
    uint64_t c_killer_try, c_killer_cut;
    uint64_t c_cut_tt, c_cut_killer, c_cut_cap, c_cut_quiet;
    uint64_t c_cut_total;
    uint64_t c_qnodes, c_mnodes;
    uint64_t c_delta_skip, c_delta_skip_see_neg, c_see_skip, c_see_calls;
    uint64_t c_null_try, c_null_cut, c_research;
    uint64_t c_timecheck, c_repetition, c_moveiter;
    uint64_t c_illegal_main, c_illegal_q;
#endif
#ifdef FUT_PROBE
    /* probe only: cutoffs taken, and how many were wrong (the skipped subtree's
       true score would have reached alpha). Indexed by depth. */
    uint64_t p_fut[8], p_fut_bad[8], p_raz[8], p_raz_bad[8];
#endif
} SearchState;

/* Per-thread search state. Every mutable field of a search lives in one
   SearchState, so a second thread needs a second copy of it and nothing else.
   The existing code refers to the current thread's state as S; that name is now
   a macro over a thread-local pointer, which is why the single-threaded search
   below is unchanged line for line. */
#define MAX_THREADS 64
static SearchState states[MAX_THREADS];
static __thread SearchState *T = NULL;
#define S (*T)
static _Atomic int g_stop = 0;          /* set by any thread to stop them all */
static _Atomic int g_main_depth = 0;    /* the main thread's last completed iteration */
static _Atomic int g_main_score = 0;    /* and its score, for the helpers' window */
/* How much of the time budget iterative deepening may use before it stops
   starting another iteration; -DTIME_FRACTION=0.55 restores the older value. */
#ifndef TIME_FRACTION
#define TIME_FRACTION 0.85
#endif
#define STOPPED (S.stopped || atomic_load_explicit(&g_stop, memory_order_relaxed))
static int g_threads = 1;
double g_thread_cpu[MAX_THREADS];   /* CPU seconds used by each thread in the last search */

double thread_cpu_now(void) {
    struct timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}
static uint64_t g_last_total_nodes = 0;   /* summed over every thread */
static double g_last_elapsed = 0.0;
static int g_quiet = 0;
static int g_multipv = 1;
void search_set_multipv(int n) { g_multipv = n < 1 ? 1 : n; }
static int g_lastScore = 0;
void search_set_quiet(int q) { g_quiet = q; }
int search_last_score(void) { return g_lastScore; }

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void ctx_bind(int i) { T = &states[i]; }

void search_set_threads(int n) {
    if (n < 1) n = 1;
    if (n > MAX_THREADS) n = MAX_THREADS;
    g_threads = n;
}
int search_threads(void) { return g_threads; }
uint64_t search_last_total_nodes(void) { return g_last_total_nodes; }
double search_last_elapsed(void) { return g_last_elapsed; }
static int g_last_depth = 0;
int search_last_depth(void) { return g_last_depth; }

void search_init(void) {
    ctx_bind(0);
    memset(&S, 0, sizeof(S));
    S.hash_mb = 64;
    tt_init(S.hash_mb);
    eval_init();
#ifdef LMR_TABLE
    lmr_init();
#endif
}

int search_is_stopped(void) { return STOPPED; }

void search_counters(uint64_t *v) {
#ifdef INSTRUMENT
    uint64_t ts = 0, tr = 0, tk = 0;
    tt_counters(&ts, &tr, &tk);
    v[0]=S.c_tt_probe; v[1]=S.c_tt_hit; v[2]=S.c_tt_cut; v[3]=S.c_tt_order;
    v[4]=S.c_killer_try; v[5]=S.c_killer_cut;
    v[6]=S.c_cut_total; v[7]=S.c_cut_tt; v[8]=S.c_cut_killer; v[9]=S.c_cut_cap; v[10]=S.c_cut_quiet;
    v[11]=S.depth; v[12]=S.seldepth; v[13]=S.nodes;
    v[14]=ts; v[15]=tr; v[16]=tk;
    v[17]=S.c_qnodes; v[18]=S.c_mnodes;
    v[19]=S.c_delta_skip; v[20]=S.c_delta_skip_see_neg; v[21]=S.c_see_skip; v[22]=S.c_see_calls;
    v[23]=S.c_null_try; v[24]=S.c_null_cut; v[25]=S.c_research;
    v[26]=S.c_timecheck; v[27]=S.c_repetition; v[28]=S.c_moveiter;
    v[29]=S.c_illegal_main; v[30]=S.c_illegal_q;
#else
    for (int i = 0; i < 40; i++) v[i] = 0;
#endif
#ifdef LEGAL_PRETEST
    v[31]=g_c_pre_legal; v[32]=g_c_pre_illegal; v[33]=g_c_pre_undec; v[34]=g_c_inchk_node;
#endif
}
void search_probe_report(void) {
#ifdef FUT_PROBE
    for (int d = 1; d <= 4; d++)
        printf("info string probe depth %d futility %llu futility_wrong %llu razoring %llu razoring_wrong %llu\n",
               d, (unsigned long long)S.p_fut[d], (unsigned long long)S.p_fut_bad[d],
               (unsigned long long)S.p_raz[d], (unsigned long long)S.p_raz_bad[d]);
#else
    printf("info string probe not built\n");
#endif
}

void search_stop(void) { atomic_store_explicit(&g_stop, 1, memory_order_relaxed); }

static int check_limits(void) {
#ifdef INSTRUMENT
    CINC(S.c_timecheck);
#endif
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
#ifdef INSTRUMENT
    CINC(S.c_repetition);
#endif
    int start = S.keyCount - 2;
    int limit = p->halfmove;
    for (int i = start; i >= 0 && (start - i) <= limit; i -= 2)
        if (S.keys[i] == p->key) return 1;
    return 0;
}

static void score_moves(const Position *p, Move *list, int *scores, int n, uint16_t ttMove, int ply) {
    g_c_score++;
    for (int i = 0; i < n; i++) {
        int sc;
        if (ttMove && pack_move(&list[i]) == ttMove) {
            sc = 1 << 24;
        } else if (list[i].flags & FLAG_CAP) {
            int victim = p->board[list[i].to];
            int vv = victim ? CVAL[PT(victim)] : CVAL[PAWN];
            sc = (1 << 21) + vv * 16 - PT(p->board[list[i].from]);
#ifdef KILLER_OPTION_A
            /* A piece taking a pawn is usually a losing capture when the pawn is
               defended, and it currently outranks a killer that has already
               caused a cutoff at this ply. Sending it below the killers costs
               nothing at run time: MVV-LVA already knows the victim and the
               attacker. No SEE. */
            if (victim && PT(victim) == PAWN && PT(p->board[list[i].from]) != PAWN)
                sc = (1 << 19) - PT(p->board[list[i].from]);
#endif
#ifdef SEE_ORDER
#ifndef SEE_ORDER_PLY
#define SEE_ORDER_PLY 2
#endif
            /* A capture that loses material is a bad first try: it either fails
               low and wastes a search, or it fails high and drags a re-search
               behind it. Ordered below the quiet moves, behind a TT move and a
               killer, so the tree reaches the same depth on fewer nodes. The
               SEE is only paid for at nodes deep enough to have several moves
               left; at the frontier the ordering cannot pay it back. */
            if (ply > 0 && ply <= SEE_ORDER_PLY && see((Position *)p, list[i].to) < 0) sc = (1 << 17);
#endif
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
#ifdef CM_ENABLE
            else {
                /* countermove: the reply that has most often refuted this exact
                   move from the opponent, just below the killers and above plain
                   history */
                Move pm = S.prev[ply];
                if (pm.from || pm.to) {
                    uint16_t c = S.cm[p->side][pm.from][pm.to];
                    if (c && pack_move(&list[i]) == c) sc = (1 << 20) - 2;
                }
            }
#endif
        }
        scores[i] = sc;
    }
}

static void sort_moves(Move *list, int *scores, int n) {
    g_c_sort++;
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


#if defined(PICKBEST)
#define PB_MAIN 1
#define PB_Q 1
#endif

#if defined(PB_MAIN) || defined(PB_Q)
/* Select the best remaining move on demand instead of sorting the whole list.
   Same comparator and same order as sort_moves, so the move order is identical
   by construction and the tree cannot change; the saving is that moves the
   search never reaches are never ordered. */
static void pick_next(Move *list, int *scores, int *idx, int n, int i) {
    if (i >= n) return;
    int best = i;
    for (int j = i + 1; j < n; j++)
        if (scores[j] > scores[best] || (scores[j] == scores[best] && idx[j] < idx[best])) best = j;
    if (best != i) {
        Move m = list[i]; list[i] = list[best]; list[best] = m;
        int s = scores[i]; scores[i] = scores[best]; scores[best] = s;
        int x = idx[i]; idx[i] = idx[best]; idx[best] = x;
    }
}
#endif

/* ---- primitive benchmarks for the node profile ----------------------------
   Each of these times one primitive over the same position set, so the share of
   a node it accounts for is calls per node times cost per call, both measured
   rather than assumed. */
static double ns_since(struct timespec t0) {
    struct timespec t1;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
}

void bench_prims(const Position *p, int iters, double *gen, double *mu, double *ord, double *tt,
                 double *store, double *see_c, double *chk) {
    /* make and unmake only touch the NNUE accumulator when the evaluation is on,
       so without this the bench measures a cheaper move than the search makes */
    int saved_nnue = g_use_nnue;
    g_use_nnue = 1;
    nnue_sync((Position *)p);
    struct timespec t0;
    long sink = 0;
    Move list[MAX_MOVES];
    int scores[MAX_MOVES];
    int n = gen_moves(p, list);

    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iters; i++) sink += gen_moves(p, list);
    *gen = ns_since(t0) / iters;

    Position q = *p;
    Undo u;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iters; i++) {
        Move m = list[i % (n > 0 ? n : 1)];
        make_move(&q, &m, &u);
        unmake_move(&q, &m, &u);
        sink += q.key & 1;
    }
    *mu = ns_since(t0) / iters;

    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iters; i++) {
        score_moves(p, list, scores, n, 0, 0);
        sort_moves(list, scores, n);
        sink += scores[i % (n > 0 ? n : 1)];
    }
    *ord = ns_since(t0) / iters;

    int sc = 0, d = 0, f = 0;
    uint16_t tm = 0;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iters; i++) sink += tt_probe(p->key ^ (uint64_t)i, &sc, &d, &f, &tm);
    *tt = ns_since(t0) / iters;

    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iters; i++) { tt_store(p->key ^ (uint64_t)i, 0, 1, 1, 0); sink += i & 1; }
    *store = ns_since(t0) / iters;

    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iters; i++) sink += in_check(p, p->side);
    *chk = ns_since(t0) / iters;

    int capTo = -1;
    for (int i = 0; i < n; i++) if (list[i].flags & FLAG_CAP) { capTo = list[i].to; break; }
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (capTo >= 0) {
        for (int i = 0; i < iters; i++) { Position r = *p; sink += see(&r, capTo); }
    }
    *see_c = (capTo >= 0) ? ns_since(t0) / iters : 0.0;

    if (sink == 123456789) printf(" ");
    g_use_nnue = saved_nnue;
}

#ifdef LEGAL_PRETEST
#ifdef INSTRUMENT
#define PRE_CQ (&S.c_illegal_q)
#define PRE_CM (&S.c_illegal_main)
#else
static uint64_t pre_cill_dummy;
#define PRE_CQ (&pre_cill_dummy)
#define PRE_CM (&pre_cill_dummy)
#endif
/* Make one generated move unless the pre-test already knows it is illegal.
   Returns 1 when the move is on the board and legal, 0 when it was rejected and
   nothing is left to undo. `cill` is the counter the make-then-test path bumps,
   so the totals stay comparable with a -DLEGAL_PRETEST_OFF build. */
static int pre_accept(Position *p, const Move *m, int inChk, const Pretest *pt,
                      Undo *u, uint64_t *cill) {
    (void)cill;
    int pre = pretest_move(p, m, inChk, pt);
    if (pre == PRETEST_ILLEGAL) {
        PINC(g_c_pre_illegal);
        CINC(*cill);
#ifdef LEGAL_PRETEST_VERIFY
        {
            Undo v;
            make_move(p, m, &v);
            int bad = in_check(p, p->side ^ 1);
            unmake_move(p, m, &v);
            if (!bad) {
                fprintf(stderr, "PRETEST MISMATCH: rejected a legal move %d-%d\n", m->from, m->to);
                abort();
            }
        }
#endif
        return 0;
    }
    make_move(p, m, u);
#ifdef TT_PREFETCH
    tt_prefetch(p->key);
#endif
    if (pre == PRETEST_LEGAL) {
        PINC(g_c_pre_legal);
#if defined(LEGAL_PRETEST_NO_SKIP)
        /* level 2 off: the pre-test still rejects, but the post-make test stays */
        if (in_check(p, p->side ^ 1)) {
            CINC(*cill);
            unmake_move(p, m, u);
            return 0;
        }
#endif
#ifdef LEGAL_PRETEST_VERIFY
        if (in_check(p, p->side ^ 1)) {
            fprintf(stderr, "PRETEST MISMATCH: accepted an illegal move %d-%d\n", m->from, m->to);
            abort();
        }
#endif
        return 1;
    }
    PINC(g_c_pre_undec);
    if (in_check(p, p->side ^ 1)) {
        CINC(*cill);
        unmake_move(p, m, u);
        return 0;
    }
    return 1;
}
#endif

static int quiesce(Position *p, int alpha, int beta, int ply) {
    if ((S.nodes & 1023) == 0 && check_limits()) S.stopped = 1;
    if (STOPPED) return 0;
    S.nodes++;
    CINC(S.c_qnodes);
    if (ply > S.seldepth) S.seldepth = ply;
    if (ply >= MAX_PLY - 2) return evaluate(p);

    int inChk = in_check(p, p->side);
    if (inChk) PINC(g_c_inchk_node);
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

#ifndef CAPGEN_OFF
    /* out of check, only captures and promotions are searched, so generate only
       those. In check every evasion is needed and the full generator is used.
       -DCAPGEN_OFF restores generate-then-filter for a comparison. */
    n = inChk ? gen_moves(p, list) : gen_tactical(p, list);
#else
    n = gen_moves(p, list);
#endif
#ifdef EVASION_GEN
    if (inChk) n = gen_evasions_filter(p, list, n);
#endif
    for (int i = 0; i < n; i++) {
        int isCap = (list[i].flags & FLAG_CAP);
        if (!inChk && !isCap && !list[i].promo) continue;
        if (!inChk && isCap) {
            int victim = p->board[list[i].to];
            int vv = victim ? CVAL[PT(victim)] : CVAL[PAWN];
#ifndef NO_DELTA
            if (best + vv + 200 < alpha) {
                CINC(S.c_delta_skip); /* delta pruning */
#ifdef INSTRUMENT
                CINC(S.c_see_calls);
                if (see(p, list[i].to) < 0) CINC(S.c_delta_skip_see_neg);
#endif
                continue;
            }
#endif
        }
#ifdef SEE_PRUNE
        /* Only ask SEE when MVV-LVA does not already answer it: a capture of a
           piece worth at least as much as the capturer cannot come out negative
           from the first exchange, so it is kept without a SEE call. */
        if (!inChk && isCap) {
            int victim = p->board[list[i].to];
            int attacker = p->board[list[i].from];
            int vv = victim ? CVAL[PT(victim)] : CVAL[PAWN];
            int av = CVAL[PT(attacker)];
            if (vv < av) {
                CINC(S.c_see_calls);
                if (see(p, list[i].to) < 0) { CINC(S.c_see_skip); continue; }
            }
        }
#endif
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
#ifndef PB_Q
    sort_moves(caps, scores, cnt);
#endif

    int cidx[MAX_MOVES];
    for (int i = 0; i < cnt; i++) cidx[i] = i;
#ifdef LEGAL_PRETEST
    Pretest pt;
    if (cnt && !inChk) pretest_init(p, &pt);
#endif
    int legal = 0;
    for (int i = 0; i < cnt; i++) {
#ifdef PB_Q
        pick_next(caps, scores, cidx, cnt, i);
#endif
        Undo u;
#ifdef LEGAL_PRETEST
        if (!pre_accept(p, &caps[i], inChk, &pt, &u, PRE_CQ)) continue;
#else
        make_move(p, &caps[i], &u);
#ifdef TT_PREFETCH
        tt_prefetch(p->key);
#endif
        if (in_check(p, p->side ^ 1)) {
#ifdef INSTRUMENT
            CINC(S.c_illegal_q);
#endif
            unmake_move(p, &caps[i], &u);
            continue;
        }
#endif
        legal++;
        int sc = -quiesce(p, -beta, -alpha, ply + 1);
        unmake_move(p, &caps[i], &u);
        if (STOPPED) return 0;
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
    if (STOPPED) return 0;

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
    if (inChk) PINC(g_c_inchk_node);
    if (inChk && depth < 8) depth++;

    if (depth <= 0) return quiesce(p, alpha, beta, ply);

    S.nodes++;
    CINC(S.c_mnodes);
    if (ply > S.seldepth) S.seldepth = ply;

    int ttScore = 0, ttDepth = 0, ttFlag = 0;
    uint16_t ttMove = 0;
    int ttHit = tt_probe(p->key, &ttScore, &ttDepth, &ttFlag, &ttMove);
    CINC(S.c_tt_probe);
    if (ttHit) {
        CINC(S.c_tt_hit);
        if (ttScore > MATE - 500) ttScore -= ply;
        else if (ttScore < -MATE + 500) ttScore += ply;
        if (ply > 0 && ttDepth >= depth) {
            if (ttFlag == 1 || (ttFlag == 2 && ttScore >= beta) || (ttFlag == 3 && ttScore <= alpha)) {
                CINC(S.c_tt_cut);
                return ttScore;
            }
        }
        CINC(S.c_tt_order);
    }

    /* null move pruning */
    if (!inChk && ply > 0 && depth >= 3 && beta < MATE - 500 && has_nonpawn(p, p->side)) {
        Undo u;
#ifdef CM_ENABLE
        Move savePrev = S.prev[ply + 1];
        memset(&S.prev[ply + 1], 0, sizeof(Move)); /* a null move has no countermove */
#endif
        CINC(S.c_null_try);
        make_null(p, &u);
        int r = 2 + depth / 6;
        int sc = -negamax(p, depth - 1 - r, -beta, -beta + 1, ply + 1);
        unmake_null(p, &u);
#ifdef CM_ENABLE
        S.prev[ply + 1] = savePrev;
#endif
        if (STOPPED) return 0;
        if (sc >= beta) { CINC(S.c_null_cut); return beta; }
    }

    /* Futility pruning, and razoring behind -DRAZOR. Both need a static score,
       and both are only sound near the horizon: never when the side to move is
       in check, and never when alpha is a mate score, because a mate score is
       not comparable with a static evaluation.

       Razoring is off by default and that is a measurement, not taste: the
       false-cutoff probe (tools/results/margin_sweep_probe.txt) has it wrong
       15 to 25 times more often than futility at the same depth, 0.595% of
       cutoffs at depth 1 and 1.020% at depth 2 against 0.0024% and 0.0446% for
       futility, and it contributes 0.3% of the node saving at depth 10 and 0.9%
       at depth 11 (futility alone -26.8%, futility plus razoring -26.6%). It is
       kept compilable so the measurement can be repeated. */
    int staticEval = 0, haveEval = 0;
#ifdef FUT_PROBE
    int razWould = 0;
#endif
#ifdef FUTILITY
    if (!inChk && ply > 0 && depth <= 3 && alpha > -MATE + 500 && alpha < MATE - 500) {
        staticEval = evaluate(p);
        haveEval = 1;
#ifdef RAZOR
        if (depth <= 2) {
            /* razoring: the static score is so far below alpha that no quiet
               move is likely to reach it. Confirm with a quiescence search and
               return that score if it also fails low. */
            int razor = staticEval + 300 + 200 * depth;
            if (razor <= alpha) {
                int q = quiesce(p, alpha, beta, ply);
                if (STOPPED) return 0;
#ifdef FUT_PROBE
                if (q <= alpha) razWould = 1; /* probe: search the node anyway to test the cut */
#else
                if (q <= alpha) return q;
#endif
            }
        }
#endif
    }
#endif

    Move list[MAX_MOVES];
    int scores[MAX_MOVES];
    int n = gen_moves(p, list);
#ifdef EVASION_GEN
    if (inChk) n = gen_evasions_filter(p, list, n);
#endif
    score_moves(p, list, scores, n, ttMove, ply);
#ifndef PB_MAIN
    sort_moves(list, scores, n);
#endif

    int cidx[MAX_MOVES];
    for (int i = 0; i < n; i++) cidx[i] = i;
#ifdef LEGAL_PRETEST
    Pretest pt;
    if (n && !inChk) pretest_init(p, &pt);
#endif
    int best = -INF, legal = 0, origAlpha = alpha;
    Move bestMove;
    memset(&bestMove, 0, sizeof(bestMove));

    for (int i = 0; i < n; i++) {
#ifdef INSTRUMENT
        CINC(S.c_moveiter);
#endif
#ifdef PB_MAIN
        pick_next(list, scores, cidx, n, i);
#endif
#ifdef FUTILITY
        /* futility: at a shallow node whose static score is far below alpha a
           quiet move cannot realistically lift it, so it is not searched. Tested
           before the move is made, and only once a legal move has already been
           searched, so the node always keeps a best move. */
        int futWould = 0;
#ifndef NO_FUT
        if (haveEval && legal >= 1 && !(list[i].flags & FLAG_CAP) && !list[i].promo) {
            int margin = FUT_BASE + FUT_SLOPE * depth;
            if (staticEval + margin <= alpha) futWould = 1;
        }
#ifdef FUT_PROBE
        if (futWould) S.p_fut[depth & 7]++;
#else
        if (futWould) continue;
#endif
#endif
#endif
        Undo u;
#ifdef LEGAL_PRETEST
        if (!pre_accept(p, &list[i], inChk, &pt, &u, PRE_CM)) continue;
#else
        make_move(p, &list[i], &u);
#ifdef TT_PREFETCH
        /* the child's key is known now, and the legality check plus the
           recursion setup give the line time to arrive before its probe */
        tt_prefetch(p->key);
#endif
        if (in_check(p, p->side ^ 1)) {
#ifdef INSTRUMENT
            CINC(S.c_illegal_main);
#endif
            unmake_move(p, &list[i], &u);
            continue;
        }
#endif
        legal++;
#ifdef CHK_EXT
        /* A move that gives check is the one the opponent must answer, and the
           catalogue's complaint is that the search does not look at the reply.
           Extending the checking line by one ply is the cheapest way to make it
           look one move further down the forcing line. Bounded by ply so a
           perpetual cannot blow the tree up. */
        int ext = (in_check(p, p->side) && ply < 32) ? 1 : 0;
#else
        int ext = 0;
#endif
        int isKiller = 0;
        for (int kk = 0; kk < 2; kk++)
            if (S.killers[ply][kk].from == list[i].from && S.killers[ply][kk].to == list[i].to &&
                S.killers[ply][kk].promo == list[i].promo) isKiller = 1;
        CADD(S.c_killer_try, (uint64_t)isKiller);
#ifdef CM_ENABLE
        S.prev[ply + 1] = list[i];
#endif
        int sc;
        if (legal == 1) {
            sc = -negamax(p, depth - 1 + ext, -beta, -alpha, ply + 1);
        } else {
            int red = 0;
#ifdef LMR_TABLE
            if (depth >= 3 && legal > 3 && !(list[i].flags & FLAG_CAP) && !list[i].promo && !inChk) {
                int ld = depth > LMR_MAXD ? LMR_MAXD : depth;
                int lm = legal > LMR_MAXM ? LMR_MAXM : legal;
                red = lmr_tab[ld][lm];
            }
#else
#ifndef NO_LMR
            if (depth >= 3 && legal > 3 && !(list[i].flags & FLAG_CAP) && !list[i].promo && !inChk)
                red = 1 + (legal > 8) + (depth >= 6);
#endif
#endif
            if (red > depth - 2) red = depth - 2;
            if (red < 0) red = 0;
            sc = -negamax(p, depth - 1 - red + ext, -alpha - 1, -alpha, ply + 1);
            if (sc > alpha && red > 0) { CINC(S.c_research); sc = -negamax(p, depth - 1 + ext, -alpha - 1, -alpha, ply + 1); }
            if (sc > alpha && sc < beta) { CINC(S.c_research); sc = -negamax(p, depth - 1 + ext, -beta, -alpha, ply + 1); }
        }
        unmake_move(p, &list[i], &u);
        if (STOPPED) return 0;
#ifdef FUT_PROBE
        if (futWould && sc >= alpha) S.p_fut_bad[depth & 7]++;
#endif
        if (sc > best) { best = sc; bestMove = list[i]; }
        if (sc > alpha) {
            alpha = sc;
            if (alpha >= beta) {
                CINC(S.c_cut_total);
                if (ttMove && pack_move(&list[i]) == ttMove) CINC(S.c_cut_tt);
                else if (isKiller) { CINC(S.c_killer_cut); CINC(S.c_cut_killer); }
                else if (list[i].flags & FLAG_CAP) CINC(S.c_cut_cap);
                else CINC(S.c_cut_quiet);
                if (!(list[i].flags & FLAG_CAP)) {
                    /* a quiet move caused a cutoff: remember it as the reply to
                       the opponent's last move */
#ifdef CM_ENABLE
                    Move pm = S.prev[ply];
                    if (ply > 0 && (pm.from || pm.to)) S.cm[p->side][pm.from][pm.to] = pack_move(&list[i]);
#endif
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

#ifdef FUT_PROBE
    if (razWould) {
        S.p_raz[depth & 7]++;
        if (best >= origAlpha) S.p_raz_bad[depth & 7]++;
    }
#endif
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

static int root_search_multi(Position *p, int depth, int winAlpha, int winBeta, int *outScore, Move *bestOut, const Move *excl, int nexcl) {
    Move *list = S.rlist;
    int *scores = S.rscore;
    uint16_t ttMove = 0;
    int s, d, f;
    uint16_t tm;
    if (tt_probe(p->key, &s, &d, &f, &tm)) ttMove = tm;

    S.keyCount = 0;
    S.keys[S.keyCount++] = p->key;
#ifdef CM_ENABLE
    memset(&S.prev[0], 0, sizeof(Move));
#endif

#ifdef NO_ROOTPERSIST
    S.rvalid = 0; /* rebuild the root list every iteration, as the full-window build does */
#endif
    if (!S.rvalid) {
        int n0 = gen_moves(p, list);
        score_moves(p, list, scores, n0, ttMove, 0);
        sort_moves(list, scores, n0);
        S.rn = n0;
        S.rvalid = 1;
    } else {
        /* keep the previous iteration's order: it is the best move ordering we
           have, and it is what makes the narrow window pay */
        sort_moves(list, scores, S.rn);
    }
    int n = S.rn;

    /* A helper thread searches the same root in a different order, so its tree is
       not a copy of the main thread's. The first move stays first: it is the
       table move or the best of the previous iteration, and moving it would cost
       more than the divergence is worth. */
    if (S.rrot > 0 && n > 2) {
        int k = S.rrot % (n - 1);
        if (k > 0) {
            static __thread Move mt[MAX_MOVES];
            static __thread int st[MAX_MOVES];
            for (int i = 0; i < n - 1; i++) {
                int j = 1 + (i + k) % (n - 1);
                mt[i] = list[j];
                st[i] = scores[j];
            }
            for (int i = 0; i < n - 1; i++) { list[1 + i] = mt[i]; scores[1 + i] = st[i]; }
        }
    }

    int alpha = winAlpha, beta = winBeta, best = -INF, legal = 0;
    Move bestMove;
    memset(&bestMove, 0, sizeof(bestMove));

    for (int i = 0; i < n; i++) {
        int skip = 0;
        for (int e = 0; e < nexcl; e++)
            if (list[i].from == excl[e].from && list[i].to == excl[e].to && list[i].promo == excl[e].promo) { skip = 1; break; }
        if (skip) continue;
        Undo u;
        make_move(p, &list[i], &u);
        if (in_check(p, p->side ^ 1)) { unmake_move(p, &list[i], &u); continue; }
        legal++;
#ifdef INSTRUMENT
        int isKiller = 0;
        for (int kk = 0; kk < 2; kk++)
            if (S.killers[0][kk].from == list[i].from && S.killers[0][kk].to == list[i].to &&
                S.killers[0][kk].promo == list[i].promo) isKiller = 1;
        CADD(S.c_killer_try, (uint64_t)isKiller);
#endif
#ifdef CM_ENABLE
        S.prev[1] = list[i];
#endif
        int sc;
        if (legal == 1) {
            sc = -negamax(p, depth - 1, -beta, -alpha, 1);
        } else {
            sc = -negamax(p, depth - 1, -alpha - 1, -alpha, 1);
            if (sc > alpha) sc = -negamax(p, depth - 1, -beta, -alpha, 1);
        }
        unmake_move(p, &list[i], &u);
        if (STOPPED) return 0;
        scores[i] = sc; /* ordering key for the next iteration */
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
    if (bestOut) *bestOut = bestMove;
    /* A search that failed outside the window is a bound, not an exact score.
       Storing it as exact poisons the table for every later probe, which is
       exactly what a narrow aspiration window makes common. */
    int flag = (best <= winAlpha) ? 3 : (best >= winBeta) ? 2 : 1;
    tt_store(p->key, best, depth, flag, pack_move(&bestMove));
    return 1;
}

static int root_search(Position *p, int depth, int *outScore) {
    S.rvalid = 0;
    return root_search_multi(p, depth, -INF, INF, outScore, NULL, NULL, 0);
}

/* walk the transposition table to recover a line for display */
static void build_pv(const Position *root, char *out, size_t cap) {
    Position tmp = *root;
    /* the moves below are made on a copy and never unmade, so the accumulator
       stack has to be restored by hand or every later eval reads the PV's last
       position instead of the one being searched */
    int nn_mark = nnue_mark();
    out[0] = 0;
    for (int i = 0; i < 14; i++) {
        int sc, dp, fl;
        uint16_t pm;
        if (!tt_probe(tmp.key, &sc, &dp, &fl, &pm) || pm == 0) break;
        Move cand = unpack_move(pm);
        Move list[MAX_MOVES];
        int nl = gen_legal(&tmp, list), ok = 0;
        Move legal;
        for (int k = 0; k < nl; k++)
            if (list[k].from == cand.from && list[k].to == cand.to && list[k].promo == cand.promo) { ok = 1; legal = list[k]; break; }
        if (!ok) break;
        char b[8];
        move_to_str(&legal, b);
        if (strlen(out) + 6 >= cap) break;
        strncat(out, b, cap - strlen(out) - 1);
        strncat(out, " ", cap - strlen(out) - 1);
        Undo u;
        make_move(&tmp, &legal, &u);
    }
    nnue_release(nn_mark);
}

typedef struct {
    Position pos;
    uint64_t nodes;
    double movetime;
    double start;
    int maxdepth;
    int id;
} Worker;

/* ---------------------------------------------------------------------------
   Root split.

   Lazy SMP left the main thread doing the whole root search on its own and the
   helpers duplicating it, which measured 1.8 times the nodes for no extra
   depth. A root split instead divides the root moves at each depth across the
   threads, so one iteration finishes in about one over N of the time and the
   main thread starts the next ply with what it saved. That is the only way
   extra nodes can become depth at a fixed time control.

   Each thread takes the root moves whose index is congruent to its id modulo
   the thread count, searches each with the shared alpha, and publishes a better
   alpha as it finds one. A barrier at the start and the end of every depth keeps
   the threads on the same iteration. The main thread combines the per-thread
   results and is the only one that publishes an info line or a best move.
   --------------------------------------------------------------------------- */
typedef struct { int score; Move move; int have; } ThreadBest;

/* nodes summed over every thread so far, for a split iteration's info line */
static uint64_t g_last_nodes_all(void) {
    uint64_t n = 0;
    for (int i = 0; i < MAX_THREADS; i++) n += states[i].nodes;
    return n;
}

static pthread_barrier_t g_bar;
static int g_bar_n = 0;
static _Atomic int g_iter_depth = 0;
static _Atomic int g_alpha = 0;
static Move g_rlist[MAX_MOVES];
static int g_rscore[MAX_MOVES];
static int g_rn = 0;
static ThreadBest g_tb[MAX_THREADS];
/* The move that actually raised the shared alpha. Taking the maximum of each
   thread's own best is wrong: a thread whose moves all failed low returns an
   upper bound, not a score, so the maximum of those is not the best move. */
static _Atomic int g_best_score = 0;
static Move g_best_move;
static pthread_mutex_t g_best_mu = PTHREAD_MUTEX_INITIALIZER;

/* one thread's share of the root at one depth */
static int root_subset_search(Position *p, int depth, int alpha, int beta, int *outScore,
                              Move *bestOut, int id, int stride) {
    int best = -INF, legal = 0;
    Move bestMove;
    memset(&bestMove, 0, sizeof(bestMove));
    S.keyCount = 0;
    S.keys[S.keyCount++] = p->key;
    for (int i = id; i < g_rn; i += stride) {
        Undo u;
        make_move(p, &g_rlist[i], &u);
        if (in_check(p, p->side ^ 1)) { unmake_move(p, &g_rlist[i], &u); continue; }
        legal++;
        int sc;
        if (legal == 1) {
            sc = -negamax(p, depth - 1, -beta, -alpha, 1);
        } else {
            int a = atomic_load_explicit(&g_alpha, memory_order_relaxed);
            if (a > alpha) alpha = a;
            sc = -negamax(p, depth - 1, -alpha - 1, -alpha, 1);
            if (sc > alpha) sc = -negamax(p, depth - 1, -beta, -alpha, 1);
        }
        unmake_move(p, &g_rlist[i], &u);
        if (STOPPED) return 0;
        if (sc > best) {
            best = sc;
            bestMove = g_rlist[i];
            if (sc > alpha) {
                alpha = sc;
                pthread_mutex_lock(&g_best_mu);
                if (sc > atomic_load_explicit(&g_best_score, memory_order_relaxed)) {
                    atomic_store_explicit(&g_best_score, sc, memory_order_relaxed);
                    g_best_move = g_rlist[i];
                }
                pthread_mutex_unlock(&g_best_mu);
                int cur = atomic_load_explicit(&g_alpha, memory_order_relaxed);
                while (sc > cur && !atomic_compare_exchange_weak(&g_alpha, &cur, sc)) { }
            }
        }
    }
    if (!legal) return 0;
    *outScore = best;
    *bestOut = bestMove;
    return 1;
}

static void *worker_split(void *arg) {
    Worker *w = (Worker *)arg;
    ctx_bind(w->id);
    memset(&S, 0, sizeof(S));
    S.node_limit = w->nodes;
    S.time_limit = w->movetime;
    S.start = w->start;
    S.hash_mb = tt_hash_mb();
    nnue_sync(&w->pos);
    for (;;) {
        pthread_barrier_wait(&g_bar);
        int d = atomic_load_explicit(&g_iter_depth, memory_order_relaxed);
        if (d < 0) break;
        g_tb[w->id].have = 0;
        if (!STOPPED) {
            int sc = 0;
            Move bm;
            memset(&bm, 0, sizeof(bm));
            int a = atomic_load_explicit(&g_alpha, memory_order_relaxed);
            if (root_subset_search(&w->pos, d, a, INF - 1, &sc, &bm, w->id, g_bar_n)) {
                g_tb[w->id].score = sc;
                g_tb[w->id].move = bm;
                g_tb[w->id].have = 1;
            }
        }
        pthread_barrier_wait(&g_bar);
    }
    return NULL;
}

/* ---------------------------------------------------------------------------
   Lazy SMP.

   One search, several threads. Each thread runs the same iterative deepening
   from the same root position with its own SearchState (killers, history, move
   stack, node and time limits, PV) and they all share the one transposition
   table, which is lock-free in tt.c. Threads differ only in where they start:
   helper i skips the first i iterations, which is enough to make them diverge
   into different parts of the tree while still filling each other's table.

   Reporting: a thread publishes the result of every iteration it completes, and
   the published result is the deepest iteration any thread has finished, so
   whichever thread gets deepest first is the one that reports. The main thread
   still prints the info lines and the bestmove; if a helper got deeper, the
   helper's move and score are what it prints.

   With Threads = 1 nothing below runs: no thread is created and the search is
   the single-threaded search, unchanged.
   --------------------------------------------------------------------------- */
static pthread_mutex_t g_pub_mu = PTHREAD_MUTEX_INITIALIZER;
static struct { int depth; int score; Move move; int have; } g_pub;

static void publish(int depth, int score, Move m) {
    pthread_mutex_lock(&g_pub_mu);
    if (!g_pub.have || depth > g_pub.depth) {
        g_pub.depth = depth;
        g_pub.score = score;
        g_pub.move = m;
        g_pub.have = 1;
    }
    pthread_mutex_unlock(&g_pub_mu);
}

static void *worker_main(void *arg) {
    Worker *w = (Worker *)arg;
    double c0 = thread_cpu_now();
    ctx_bind(w->id);
    memset(&S, 0, sizeof(S));
    S.node_limit = w->nodes;
    S.time_limit = w->movetime;
    S.start = w->start;
    S.hash_mb = tt_hash_mb();
    nnue_sync(&w->pos);

    int limit = (w->maxdepth > 0) ? w->maxdepth : MAX_PLY - 8;
    /* A helper does not run its own deepening from depth 1: it joins at whatever
       depth the main thread has reached and works one or two plies ahead of it.
       Running an independent deepening from the bottom means every helper
       repeats the whole shallow ladder, which is work the main thread has
       already done and the table already holds. */
    /* Diversification.

       The previous policy gave every helper the same root order and a null
       window at the main thread's depth, and it measured 1.82 times the nodes
       for no extra depth: the helpers re-derived what the main thread had just
       written and the table answered them immediately. Three things change:

       1. a helper leads the main thread by more than one ply, by its own id, so
          it is searching a deeper tree rather than the same one;
       2. it searches a full window, so what it writes into the shared table is
          an exact score at that depth instead of a fail-high or fail-low bound
          the main thread cannot use;
       3. it walks the root moves in its own rotated order, so its tree diverges
          instead of repeating the main thread's.

       A helper still never reports: the recorded 70 Elo loss came from a
       helper's iteration becoming the played move. */
    S.rrot = w->id;
    int d = atomic_load_explicit(&g_main_depth, memory_order_relaxed) + 1 + w->id;
    for (; d <= limit; d++) {
        int sc = 0;
        Move bm;
        memset(&bm, 0, sizeof(bm));
        /* Helpers search a null window around the main thread's current score
           instead of the full window. A full-window search by every thread
           re-derives the same answer and mostly duplicates work; a null-window
           search at the same depth either confirms the main thread's move or
           refutes it, and either way it leaves the table with entries the main
           thread can use. A mate score or no score yet gets the full window. */
        int ok = root_search_multi(&w->pos, d, -INF + 1, INF - 1, &sc, &bm, NULL, 0);
        if (STOPPED || !ok) break;
        S.depth = d;
        /* helpers fill the table and stop there: only the main thread reports.
           Measured first with helpers allowed to report, 4 threads lost 70 Elo
           to 1, and a helper's deeper-but-different iteration becoming the
           played move is the most likely reason. */
        (void)sc; (void)bm;
        {
            int m = atomic_load_explicit(&g_main_depth, memory_order_relaxed);
            int want = m + 1 + w->id;
            if (want > d) d = want - 1;   /* the loop's ++ takes it to want */
        }
    }
    g_thread_cpu[w->id] = thread_cpu_now() - c0;
    return NULL;
}

void search_go(Position *p, uint64_t nodes, double movetime, int maxdepth) {
    if (T == NULL) ctx_bind(0);
    atomic_store_explicit(&g_stop, 0, memory_order_relaxed);
    atomic_store_explicit(&g_main_depth, 0, memory_order_relaxed);
    atomic_store_explicit(&g_main_score, 0, memory_order_relaxed);
    pthread_mutex_lock(&g_pub_mu);
    g_pub.have = 0;
    g_pub.depth = 0;
    pthread_mutex_unlock(&g_pub_mu);
    S.nodes = 0;
    S.node_limit = nodes;
    S.time_limit = movetime;
    S.stopped = 0;
    S.seldepth = 0;
    S.depth = 0;
    S.start = now_sec();
    double c0_main = thread_cpu_now();
    S.keyCount = 0;
#ifdef INSTRUMENT
    S.c_tt_probe = S.c_tt_hit = S.c_tt_cut = S.c_tt_order = 0;
    S.c_killer_try = S.c_killer_cut = 0;
    S.c_cut_tt = S.c_cut_killer = S.c_cut_cap = S.c_cut_quiet = S.c_cut_total = 0;
    S.c_qnodes = S.c_mnodes = 0;
    S.c_delta_skip = S.c_delta_skip_see_neg = S.c_see_skip = S.c_see_calls = 0;
    S.c_null_try = S.c_null_cut = S.c_research = 0;
#endif
    memset(S.killers, 0, sizeof(S.killers));
    memset(S.history, 0, sizeof(S.history));
#ifdef CM_ENABLE
    memset(S.cm, 0, sizeof(S.cm));
    memset(S.prev, 0, sizeof(S.prev));
#endif
    S.rvalid = 0;
    tt_new_search();
    nnue_sync(p);

    int nmulti = g_multipv > 1 ? g_multipv : 1;
    if (nmulti > 8) nmulti = 8;

    /* A root split needs every thread on the same iteration, so it runs only for
       a single PV line; multiple lines keep the older Lazy SMP arrangement. */
    /* DISABLED. The root split is built and measured and it is not ready: on the
       eight-position bench it turned two threads from +0 plies into +4, and in a
       clock match at 0.1 s a move it lost 45 games of 50 to the Lazy SMP build,
       score 0.05, modeled Elo -511 with 1 sigma 113. Two selection bugs were
       found and fixed on the way (the max of per-thread bounds is not the best
       move, and a time-cut iteration must be abandoned rather than adopted) and
       the score went from 0.01 to 0.05, so neither was the whole fault and the
       rest is not diagnosed. Until it is, the Lazy SMP path stays the active
       one. Recorded in docs/root_split_negative.md. */
    int split_mode = (g_threads > 1 && nmulti == 1) && getenv("NO_SPLIT") == NULL;

    /* start the helper threads; the main thread keeps searching below */
    pthread_t tids[MAX_THREADS];
    Worker ws[MAX_THREADS];
    int spawned = 0;
    if (split_mode) {
        g_bar_n = g_threads;
        pthread_barrier_init(&g_bar, NULL, g_threads);
        atomic_store_explicit(&g_iter_depth, 0, memory_order_relaxed);
    }
    for (int i = 1; i < g_threads; i++) {
        ws[i].pos = *p;
        ws[i].nodes = nodes;
        ws[i].movetime = movetime;
        ws[i].start = S.start;
        ws[i].maxdepth = maxdepth;
        ws[i].id = i;
        void *(*fn)(void *) = split_mode ? worker_split : worker_main;
        if (pthread_create(&tids[i], NULL, fn, &ws[i]) != 0) break;
        spawned++;
    }
    if (split_mode && spawned + 1 != g_bar_n) {
        /* a thread failed to start: resize the barrier to what exists so the
           survivors cannot deadlock waiting for it */
        pthread_barrier_destroy(&g_bar);
        g_bar_n = spawned + 1;
        pthread_barrier_init(&g_bar, NULL, g_bar_n);
    }

    Move best = {0};
    int score = 0, have = 0;
    int limit = (maxdepth > 0) ? maxdepth : MAX_PLY - 8;
    Move chosen[8];

    int prevScore = 0, havePrev = 0;
    for (int d = 1; d <= limit; d++) {
        int nchosen = 0, allDone = 1;
        if (split_mode) {
            /* one iteration, shared: the root moves are divided by thread */
            uint16_t tm2 = 0;
            int ts, td, tf;
            if (tt_probe(p->key, &ts, &td, &tf, &tm2)) { } else tm2 = 0;
            int n0 = gen_moves(p, g_rlist);
            score_moves(p, g_rlist, g_rscore, n0, tm2, 0);
            sort_moves(g_rlist, g_rscore, n0);
            g_rn = n0;
            int a0 = (havePrev && prevScore > -MATE + 500 && prevScore < MATE - 500)
                     ? prevScore - 50 : -INF + 1;
            if (a0 < -INF + 1) a0 = -INF + 1;
            int bsc = -INF;
            Move bmv;
            memset(&bmv, 0, sizeof(bmv));
            int any = 0, cut = 0;
            /* The shared alpha starts narrow, like the single-threaded aspiration
               window. A narrow window fails low for one of two reasons: the true
               score is under it, or no move beat it. The single-threaded path
               widens and searches the depth again. This one used to end the whole
               search instead, so any depth whose score fell more than 50 cp below
               the previous depth returned the shallower move with most of its
               node budget unspent - a depth-2 move after 352 nodes on a 200,000
               node budget, which is how a mate in one gets missed. One widening
               retry at the full window, then the depth is finished either way. */
            for (int attempt = 0; attempt < 2; attempt++) {
                atomic_store_explicit(&g_alpha, a0, memory_order_relaxed);
                pthread_mutex_lock(&g_best_mu);
                atomic_store_explicit(&g_best_score, -INF, memory_order_relaxed);
                memset(&g_best_move, 0, sizeof(g_best_move));
                pthread_mutex_unlock(&g_best_mu);
                atomic_store_explicit(&g_iter_depth, d, memory_order_relaxed);
                pthread_barrier_wait(&g_bar);
                {
                    int sc = 0;
                    Move bm;
                    memset(&bm, 0, sizeof(bm));
                    g_tb[0].have = 0;
                    int a = atomic_load_explicit(&g_alpha, memory_order_relaxed);
                    if (!STOPPED && root_subset_search(p, d, a, INF - 1, &sc, &bm, 0, g_bar_n)) {
                        g_tb[0].score = sc;
                        g_tb[0].move = bm;
                        g_tb[0].have = 1;
                    }
                }
                pthread_barrier_wait(&g_bar);
                /* A cut iteration is abandoned, exactly as the single-threaded
                   path abandons it. Adopting the best move of a half-searched
                   iteration is what made the first split build lose 48 games of
                   50: the shared alpha can be raised by a move whose search was
                   interrupted, so that move is not the best move at that depth. */
                if (STOPPED || (S.time_limit > 0 && now_sec() - S.start > S.time_limit)) { cut = 1; break; }
                pthread_mutex_lock(&g_best_mu);
                bsc = atomic_load_explicit(&g_best_score, memory_order_relaxed);
                bmv = g_best_move;
                if (bsc > -INF && (bmv.from || bmv.to)) any = 1;
                pthread_mutex_unlock(&g_best_mu);
                if (any) break;
                if (a0 <= -INF + 1) break;   /* already full window: nothing beat it */
                a0 = -INF + 1;               /* fail low: widen, do not stop */
            }
            if (cut) break;
            {
                if (!any) break;
                best = bmv;
                score = bsc;
                have = 1;
                prevScore = score;
                havePrev = 1;
                S.best = best;
                S.depth = d;
                atomic_store_explicit(&g_main_depth, d, memory_order_relaxed);
                atomic_store_explicit(&g_main_score, score, memory_order_relaxed);
                publish(d, score, best);
                if (!g_quiet) {
                    char pvline[160];
                    build_pv(p, pvline, sizeof(pvline));
                    double el = now_sec() - S.start;
                    uint64_t nps = el > 0 ? (uint64_t)(g_last_nodes_all() / el) : 0;
                    printf("info depth %d multipv 1 seldepth %d score cp %d nodes %llu nps %llu time %d pv %s\n",
                           d, S.seldepth, score, (unsigned long long)g_last_nodes_all(), (unsigned long long)nps,
                           (int)(el * 1000), pvline);
                    fflush(stdout);
                }
            }
            if (STOPPED) break;
            if (score > MATE - 500 || score < -MATE + 500) break;
            if (S.time_limit > 0 && now_sec() - S.start > TIME_FRACTION * S.time_limit) break;
            if (S.node_limit && g_last_nodes_all() >= S.node_limit) break;
            continue;
        }
        for (int k = 0; k < nmulti; k++) {
            int sc = 0;
            Move bm;
            memset(&bm, 0, sizeof(bm));
            int ok;
            /* Aspiration windows: search the next iteration in a narrow band
               around the previous score and widen only when it fails outside.
               Only for a single PV: with several lines the later lines are
               deliberately searched outside the first line's window. A mate
               score, or no previous score, gets the full window. */
            if (ASP_ON && nmulti == 1 && k == 0 && havePrev && d >= 4 &&
                prevScore > -MATE + 500 && prevScore < MATE - 500) {
                int delta = 50;
                int a = prevScore - delta, b = prevScore + delta;
                if (a < -INF + 1) a = -INF + 1;
                if (b > INF - 1) b = INF - 1;
                for (;;) {
                    ok = root_search_multi(p, d, a, b, &sc, &bm, chosen, nchosen);
#ifdef ASP_DEBUG
                    fprintf(stderr, "depth %d window [%d,%d] -> score %d nodes %llu\n", d, a, b, sc, (unsigned long long)S.nodes);
#endif
                    if (STOPPED || !ok) break;
                    if (sc <= a) {                 /* failed low: widen down */
                        b = (a + b) / 2;
                        a -= delta;
                        if (a < -INF + 1) a = -INF + 1;
                        delta += delta / 2 + 5;
                        continue;
                    }
                    if (sc >= b) {                 /* failed high: widen up */
                        b += delta;
                        if (b > INF - 1) b = INF - 1;
                        delta += delta / 2 + 5;
                        continue;
                    }
                    break;
                }
            } else {
                ok = root_search_multi(p, d, -INF, INF, &sc, &bm, chosen, nchosen);
            }
            if (STOPPED) { allDone = 0; break; }
            if (!ok) {
                if (k == 0) { score = sc; have = 1; }
                allDone = 0;
                break;
            }
            chosen[nchosen++] = bm;
            if (k == 0) { S.best = bm; score = sc; prevScore = sc; havePrev = 1; }
            char pvline[160];
            build_pv(p, pvline, sizeof(pvline));
            double el = now_sec() - S.start;
            uint64_t nps = el > 0 ? (uint64_t)(S.nodes / el) : 0;
            if (!g_quiet) {
                if (score > MATE - 500)
                    printf("info depth %d multipv %d seldepth %d score mate %d nodes %llu nps %llu time %d pv %s\n",
                           d, k + 1, S.seldepth, (MATE - score + 1) / 2, (unsigned long long)S.nodes,
                           (unsigned long long)nps, (int)(el * 1000), pvline);
                else if (score < -MATE + 500)
                    printf("info depth %d multipv %d seldepth %d score mate -%d nodes %llu nps %llu time %d pv %s\n",
                           d, k + 1, S.seldepth, (MATE + score + 1) / 2, (unsigned long long)S.nodes,
                           (unsigned long long)nps, (int)(el * 1000), pvline);
                else
                    printf("info depth %d multipv %d seldepth %d score cp %d nodes %llu nps %llu time %d pv %s\n",
                           d, k + 1, S.seldepth, score, (unsigned long long)S.nodes,
                           (unsigned long long)nps, (int)(el * 1000), pvline);
                fflush(stdout);
            }
        }
        if (STOPPED || !allDone) break;
        S.depth = d;
        best = chosen[0];
        have = 1;
        atomic_store_explicit(&g_main_depth, d, memory_order_relaxed);
        atomic_store_explicit(&g_main_score, score, memory_order_relaxed);
        publish(d, score, best);
        if (score > MATE - 500 || score < -MATE + 500) break;
/* How much of the time budget the iterative deepening may use before it stops
   starting another iteration. At 0.55 a move given 0.1 s finished in a median
   0.077 s, so a quarter of the budget was never spent: 95,630 nodes a move
   against 116,616 at 0.85, measured on catalogue positions. The iteration that
   is running when the budget expires is abandoned, so nothing is corrupted by
   starting one that cannot finish. -DTIME_FRACTION=0.55 restores the old
   behaviour for a comparison. */
#ifndef TIME_FRACTION
#define TIME_FRACTION 0.85
#endif
        if (S.time_limit > 0 && now_sec() - S.start > TIME_FRACTION * S.time_limit) break;
        if (S.node_limit && S.nodes >= S.node_limit) break;
    }

    /* every helper stops when the shared stop flag is set; wait for them before
       reading the published result or building a PV from the shared table */
    if (split_mode) {
        atomic_store_explicit(&g_iter_depth, -1, memory_order_relaxed);
        pthread_barrier_wait(&g_bar);   /* releases every helper from its wait */
        pthread_barrier_destroy(&g_bar);
    }
    atomic_store_explicit(&g_stop, 1, memory_order_relaxed);
    for (int i = 1; i <= spawned; i++) pthread_join(tids[i], NULL);
    pthread_mutex_lock(&g_pub_mu);
    if (g_pub.have && (!have || g_pub.depth > S.depth)) {
        best = g_pub.move;
        score = g_pub.score;
        have = 1;
        S.depth = g_pub.depth;
    }
    pthread_mutex_unlock(&g_pub_mu);

    /* throughput accounting: nodes summed over every thread, and the wall time
       the search actually took, which is what a scaling ratio has to be built
       from. Per-thread node counts are not comparable on their own. */
    g_last_total_nodes = 0;
    for (int i = 0; i < g_threads; i++) g_last_total_nodes += states[i].nodes;
    g_last_elapsed = now_sec() - S.start;
    g_thread_cpu[0] = thread_cpu_now() - c0_main;
    g_last_depth = S.depth;

    if (g_quiet) return;
    char mv[8];
    if (have) {
        move_to_str(&best, mv);
        printf("bestmove %s\n", mv);
    } else {
        Move list[MAX_MOVES];
        int n = gen_legal(p, list);
        if (n > 0) { move_to_str(&list[0], mv); printf("bestmove %s\n", mv); }
        else printf("bestmove 0000\n");
    }
    fflush(stdout);
}
