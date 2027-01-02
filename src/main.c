/* the futility constants live in search.c; mirror the same defaults here so
   buildinfo can report them without a second definition */
#ifdef FUTILITY
#ifndef FUT_BASE
#define FUT_BASE 100
#endif
#ifndef FUT_SLOPE
#define FUT_SLOPE 120
#endif
#endif

#ifdef NNUE_CHECK
extern int nn_check_fail, nn_check_total, nn_check_ready0;
#endif
#include "chess.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <strings.h>
#include <unistd.h>

static int default_threads(void);

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

/* ---------- perft suite ---------- */

typedef struct { const char *name; const char *fen; int maxdepth; const uint64_t *expected; } SuiteEntry;

static const uint64_t exp_start[]  = {0, 20, 400, 8902, 197281, 4865609, 119060324};
static const uint64_t exp_kiwi[]   = {0, 48, 2039, 97862, 4085603, 193690690};
static const uint64_t exp_pos3[]   = {0, 14, 191, 2812, 43238, 674624};
static const uint64_t exp_pos4[]   = {0, 6, 264, 9467, 422333};
static const uint64_t exp_pos5[]   = {0, 44, 1486, 62379, 2103487, 89941194};
static const uint64_t exp_pos6[]   = {0, 46, 2079, 89890, 3894594};

static const SuiteEntry suite[] = {
    {"startpos", START_FEN, 6, exp_start},
    {"kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 5, exp_kiwi},
    {"pos3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, exp_pos3},
    {"pos4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, exp_pos4},
    {"pos5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 5, exp_pos5},
    {"pos6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, exp_pos6},
};

static int run_suite(int only) {
    int total_bad = 0;
    double slowest = 0.0;
    char slowest_name[64] = "";
    int slowest_depth = 0;
    uint64_t slowest_nodes = 0;
    printf("%-9s %5s %14s %14s %6s %10s %12s\n", "position", "depth", "expected", "actual", "match", "sec", "nodes/sec");
    for (int i = 0; i < (int)(sizeof(suite) / sizeof(suite[0])); i++) {
        if (only >= 0 && i != only) continue;
        for (int d = 1; d <= suite[i].maxdepth; d++) {
            Position p;
            if (!pos_set_fen(&p, suite[i].fen)) { printf("FEN parse failed: %s\n", suite[i].name); return 1; }
            double t0 = now_sec();
            uint64_t nodes = perft(&p, d);
            double dt = now_sec() - t0;
            uint64_t exp = suite[i].expected[d];
            int ok = (nodes == exp);
            if (!ok) total_bad++;
            printf("%-9s %5d %14llu %14llu %6s %10.3f %12.0f\n", suite[i].name, d,
                   (unsigned long long)exp, (unsigned long long)nodes, ok ? "OK" : "FAIL", dt,
                   dt > 0 ? nodes / dt : 0.0);
            fflush(stdout);
            if (dt > slowest) {
                slowest = dt; slowest_depth = d; slowest_nodes = nodes;
                snprintf(slowest_name, sizeof(slowest_name), "%s", suite[i].name);
            }
        }
    }
    printf("\nMISMATCHES: %d\n", total_bad);
    if (slowest_name[0])
        printf("SLOWEST: %s depth %d, %llu nodes, %.3f s\n", slowest_name, slowest_depth,
               (unsigned long long)slowest_nodes, slowest);
    return total_bad ? 1 : 0;
}

/* ---------- UCI ---------- */

static void uci_loop(void) {
    Position pos;
    int use_mcts = 0;
    pos_init(&pos);
    char line[4096];
    setvbuf(stdout, NULL, _IOLBF, 0);

    while (fgets(line, sizeof(line), stdin)) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        char *save = NULL;
        char *tok = strtok_r(line, " ", &save);
        if (!tok) continue;

        if (!strcmp(tok, "uci")) {
            printf("id name Baseline 0.2\n");
            printf("id author Instinct\n");
#ifdef BUILD_STAMP
            printf("info string srcstamp %s\n", BUILD_STAMP);
#endif
            printf("option name Hash type spin default 64 min 1 max 512\n");
            printf("option name Threads type spin default %d min 1 max 64\n", default_threads());
            printf("option name SearchType type combo default alpha-beta var alpha-beta var mcts\n");
            printf("option name Eval type combo default handcrafted var handcrafted var nnue\n");
            printf("option name MultiPV type spin default 1 min 1 max 8\n");
            printf("option name OwnBook type check default true\n");
            printf("option name BookFile type string default \n");
            printf("uciok\n");
        } else if (!strcmp(tok, "isready")) {
            printf("readyok\n");
        } else if (!strcmp(tok, "ucinewgame")) {
            pos_init(&pos);
            tt_clear();
        } else if (!strcmp(tok, "setoption")) {
            char *t;
            char name[64] = "", val[64] = "";
            while ((t = strtok_r(NULL, " ", &save))) {
                if (!strcmp(t, "name")) {
                    char *v = strtok_r(NULL, " ", &save);
                    if (v) snprintf(name, sizeof(name), "%s", v);
                } else if (!strcmp(t, "value")) {
                    char *v = strtok_r(NULL, " ", &save);
                    if (v) snprintf(val, sizeof(val), "%s", v);
                }
            }
            if (!strcasecmp(name, "Hash")) {
                int mb = atoi(val);
                if (mb >= 1 && mb <= 512) tt_init(mb);
            } else if (!strcasecmp(name, "Threads")) {
                search_set_threads(atoi(val));
            } else if (!strcasecmp(name, "MultiPV")) {
                search_set_multipv(atoi(val));
            } else if (!strcasecmp(name, "Eval")) {
                g_use_nnue = !strcasecmp(val, "nnue");
            } else if (!strcasecmp(name, "SearchType")) {
                use_mcts = !strcasecmp(val, "mcts");
            } else if (!strcasecmp(name, "OwnBook")) {
                book_set_enabled(!strcasecmp(val, "true"));
            } else if (!strcasecmp(name, "BookFile")) {
                book_load(val);
            }
        } else if (!strcmp(tok, "position")) {
            char *kind = strtok_r(NULL, " ", &save);
            char fen[512] = "";
            if (kind && !strcmp(kind, "startpos")) {
                pos_init(&pos);
                strtok_r(NULL, " ", &save); /* skip "moves" */
            } else if (kind && !strcmp(kind, "fen")) {
                char *t;
                while ((t = strtok_r(NULL, " ", &save)) && strcmp(t, "moves")) {
                    strncat(fen, t, sizeof(fen) - strlen(fen) - 2);
                    strncat(fen, " ", sizeof(fen) - strlen(fen) - 2);
                }
                if (!pos_set_fen(&pos, fen)) printf("info string bad fen\n");
            }
            char *t;
            while ((t = strtok_r(NULL, " ", &save))) {
                Move m;
                if (parse_move(&pos, t, &m)) {
                    Undo u;
                    make_move(&pos, &m, &u);
                } else {
                    printf("info string illegal move %s\n", t);
                }
            }
            /* the accumulator is indexed by the position, so it has to follow a
               position command too: without this, "position ... / eval" reads a
               stale accumulator and the eval command answers with nonsense */
            nnue_sync(&pos);
        } else if (!strcmp(tok, "go")) {
            uint64_t nodes = 0;
            double movetime = 0.0;
            int maxdepth = 0;
            long wtime = 0, btime = 0, winc = 0, binc = 0;
            int movestogo = 0, infinite = 0;
            char *t;
            while ((t = strtok_r(NULL, " ", &save))) {
                char *v = strtok_r(NULL, " ", &save);
                if (!strcmp(t, "depth") && v) maxdepth = atoi(v);
                else if (!strcmp(t, "nodes") && v) nodes = strtoull(v, NULL, 10);
                else if (!strcmp(t, "movetime") && v) movetime = atof(v) / 1000.0;
                else if (!strcmp(t, "wtime") && v) wtime = atol(v);
                else if (!strcmp(t, "btime") && v) btime = atol(v);
                else if (!strcmp(t, "winc") && v) winc = atol(v);
                else if (!strcmp(t, "binc") && v) binc = atol(v);
                else if (!strcmp(t, "movestogo") && v) movestogo = atoi(v);
                else if (!strcmp(t, "infinite")) { infinite = 1; }
                else if (!strcmp(t, "perft") && v) {
                    int d = atoi(v);
                    double t0 = now_sec();
                    uint64_t cnt = perft(&pos, d);
                    printf("info string perft depth %d nodes %llu time %.3f\n", d,
                           (unsigned long long)cnt, now_sec() - t0);
                }
            }
            if (movetime <= 0 && (wtime > 0 || btime > 0)) {
                long left = (pos.side == WHITE) ? wtime : btime;
                long inc = (pos.side == WHITE) ? winc : binc;
                int mtg = movestogo > 0 ? movestogo : 30;
                double t_alloc = (double)left / (double)mtg + inc * 0.8;
                if (t_alloc > left / 2.0) t_alloc = left / 2.0;
                if (t_alloc < 20) t_alloc = 20;
                movetime = t_alloc / 1000.0;
            }
            if (infinite) { nodes = 5000000; }
            Move bookmv;
            if (book_enabled() && book_probe(&pos, &bookmv)) {
                char b[8];
                move_to_str(&bookmv, b);
                printf("info string book move %s\n", b);
                /* a pv line as well: a UCI client that reads the move from the
                   info pv rather than from bestmove sees no move otherwise, and
                   that is how the book silently failed to play in the match
                   harness. depth 0 and a score of 0 say "from the book, not
                   from a search", which is the truth. */
                printf("info depth 0 score cp 0 pv %s\n", b);
                printf("bestmove %s\n", b);
                fflush(stdout);
            } else if (use_mcts) {
                Move best;
                uint64_t sims = 0;
                memset(&best, 0, sizeof(best));
                if (mcts_search(&pos, nodes, movetime, maxdepth, &best, &sims)) {
                    char b[8];
                    move_to_str(&best, b);
                    printf("bestmove %s\n", b);
                } else {
                    Move list[MAX_MOVES];
                    int n = gen_legal(&pos, list);
                    if (n > 0) { char b[8]; move_to_str(&list[0], b); printf("bestmove %s\n", b); }
                    else printf("bestmove 0000\n");
                }
                fflush(stdout);
            } else {
                search_go(&pos, nodes, movetime, maxdepth);
            }
        } else if (!strcmp(tok, "perft")) {
            char *v = strtok_r(NULL, " ", &save);
            int d = v ? atoi(v) : 1;
            double t0 = now_sec();
            uint64_t nodes = perft(&pos, d);
            printf("perft %d nodes %llu time %.3f\n", d, (unsigned long long)nodes, now_sec() - t0);
        } else if (!strcmp(tok, "fen")) {
            char f[128];
            static const char *sym = ".PNBRQK..pnbrqk";
            char *w = f;
            for (int r = 7; r >= 0; r--) {
                int empty = 0;
                for (int fl = 0; fl < 8; fl++) {
                    int pc = pos.board[r * 8 + fl];
                    if (!pc) { empty++; continue; }
                    if (empty) { *w++ = '0' + empty; empty = 0; }
                    *w++ = sym[pc];
                }
                if (empty) *w++ = '0' + empty;
                if (r) *w++ = '/';
            }
            *w = 0;
            printf("info string fen %s %c %s %s %d %d\n", f, pos.side == WHITE ? 'w' : 'b',
                   pos.castling == 0 ? "-" : "KQkq", pos.ep >= 0 ? "e3" : "-", pos.halfmove, pos.fullmove);
        } else if (!strcmp(tok, "counters")) {
            uint64_t v[23];
            search_counters(v);
#ifdef INSTRUMENT
            printf("info string counters tt_probe %llu tt_hit %llu tt_cut %llu tt_order %llu killer_try %llu killer_cut %llu cut_total %llu cut_tt %llu cut_killer %llu cut_cap %llu cut_quiet %llu depth %llu seldepth %llu nodes %llu tt_stores %llu tt_replaces %llu tt_skips %llu\n",
                   (unsigned long long)v[0],(unsigned long long)v[1],(unsigned long long)v[2],(unsigned long long)v[3],
                   (unsigned long long)v[4],(unsigned long long)v[5],(unsigned long long)v[6],(unsigned long long)v[7],
                   (unsigned long long)v[8],(unsigned long long)v[9],(unsigned long long)v[10],(unsigned long long)v[11],
                   (unsigned long long)v[12],(unsigned long long)v[13],(unsigned long long)v[14],(unsigned long long)v[15],
                   (unsigned long long)v[16]);
            printf("info string qsplit quiesce %llu main %llu\n", (unsigned long long)v[17], (unsigned long long)v[18]);
            printf("info string see delta_skip %llu delta_skip_see_neg %llu see_skip %llu see_calls %llu\n",
                   (unsigned long long)v[19], (unsigned long long)v[20], (unsigned long long)v[21], (unsigned long long)v[22]);
            printf("info string extra null_try %llu null_cut %llu research %llu\n",
                   (unsigned long long)v[23], (unsigned long long)v[24], (unsigned long long)v[25]);
#else
            printf("info string counters not instrumented (build with -DINSTRUMENT)\n");
#endif
        } else if (!strcmp(tok, "buildinfo")) {
            /* what this binary can actually do. A pruning flag that is silently
               absent is a configuration fault with the code still correct, so it
               has to be readable from the binary rather than from the build line. */
            printf("info string build"
#ifdef TAPER_WEIGHTS
                   " TAPER_WEIGHTS=1"
#else
                   " TAPER_WEIGHTS=0"
#endif
#ifdef TAPER_PAWNSTRUCT
                   " TAPER_PAWNSTRUCT=1"
#else
                   " TAPER_PAWNSTRUCT=0"
#endif
#ifdef TAPER_END_ORIG
                   " TAPER_END_ORIG=1"
#else
                   " TAPER_END_ORIG=0"
#endif
#ifdef NNUE_V2
                   " NNUE_V2=1"
#else
                   " NNUE_V2=0"
#endif
#ifdef NNUE_AVX2
                   " NNUE_AVX2=1"
#else
                   " NNUE_AVX2=0"
#endif
#ifdef FUTILITY
                   " FUTILITY=1 FUT_BASE=%d FUT_SLOPE=%d"
#else
                   " FUTILITY=0 FUT_BASE=0 FUT_SLOPE=0"
#endif
#ifdef RAZOR
                   " RAZOR=1"
#else
                   " RAZOR=0"
#endif
#ifdef LMR_TABLE
                   " LMR_TABLE=1"
#else
                   " LMR_TABLE=0"
#endif
#ifdef FUTILITY
                   , FUT_BASE, FUT_SLOPE
#endif
                   );
        } else if (!strcmp(tok, "eval")) {
            printf("info string eval %d side %s\n", evaluate(&pos), pos.side == WHITE ? "white" : "black");
        } else if (!strcmp(tok, "terms")) {
            double tv[64];
            int nf = eval_nfeatures();
            eval_terms(&pos, tv);
            for (int i = 0; i < nf; i++)
                printf("info string term %s %.3f\n", eval_feature_name(i), tv[i]);
        } else if (!strcmp(tok, "probe")) {
            search_probe_report();
        } else if (!strcmp(tok, "d")) {
            pos_print(&pos);
        } else if (!strcmp(tok, "quit")) {
#ifdef NNUE_CHECK
            fprintf(stderr, "NNUE_CHECK total %d, not-ready %d, mismatches %d\n",
                    nn_check_total, nn_check_ready0, nn_check_fail);
#endif
            break;
        }
        fflush(stdout);
    }
}

/* Physical cores, not logical processors.

   A hyperthread pair shares one core's execution units, so a second search
   thread placed on the sibling adds contention, not throughput. The earlier SMP
   measurement on a four-vCPU box found two threads neutral and four threads
   harmful for exactly this reason: four logical processors were two physical
   cores. Reading the topology is the only way to size the default honestly. */
/* The default thread count is every hardware thread the machine has, floored at
   one and capped at the UCI maximum of 64. Playing on its own, the engine should
   use the whole machine. A match is the exception and the division lives in the
   harness: every match sets Threads explicitly on both sides, so a measurement
   never inherits the machine's full count by accident. */
static int default_threads(void) {
    long hw = sysconf(_SC_NPROCESSORS_ONLN);
    if (hw < 1) hw = 1;
    if (hw > 64) hw = 64;
    return (int)hw;
}

static void gh_walk(Position *p, int depth, unsigned long long *h,
                    unsigned long long *lists, unsigned long long *moves) {
    Move list[MAX_MOVES];
    Undo u;
    int side = p->side;
    int n = gen_moves(p, list);
    (*lists)++;
    for (int i = 0; i < n; i++) {
        *h = (*h ^ (unsigned long long)(list[i].from | (list[i].to << 8) |
                                        (list[i].promo << 16) | (list[i].flags << 20))) * 1099511628211ULL;
    }
    *moves += (unsigned long long)n;
    if (depth <= 1) return;
    for (int i = 0; i < n; i++) {
        make_move(p, &list[i], &u);
        if (!in_check(p, side)) gh_walk(p, depth - 1, h, lists, moves);
        unmake_move(p, &list[i], &u);
    }
}

#ifdef EVASION_GEN
static char ec_buf[128];
static const char *line_of(const Position *p) {
    snprintf(ec_buf, sizeof ec_buf, "pos key %016llx side %d", (unsigned long long)p->key, p->side);
    return ec_buf;
}

static void ec_walk(Position *p, int depth, uint64_t *tot, uint64_t *inchk,
                    uint64_t *drop, uint64_t *bad) {
    Move list[MAX_MOVES], full[MAX_MOVES];
    Undo u;
    int side = p->side;
    int inChk = in_check(p, side);
    int n = gen_moves(p, list);
    memcpy(full, list, sizeof(Move) * (size_t)n);
    int m = n;
    if (inChk) {
        (*inchk)++;
        m = gen_evasions_filter(p, list, n);
        *drop += (uint64_t)(n - m);
    }
    /* legal set from the full list */
    int la = 0, lb = 0;
    char sa[MAX_MOVES][8], sb[MAX_MOVES][8];
    for (int i = 0; i < n; i++) {
        make_move(p, &full[i], &u);
        if (!in_check(p, side)) { move_to_str(&full[i], sa[la]); la++; }
        unmake_move(p, &full[i], &u);
    }
    for (int i = 0; i < m; i++) {
        make_move(p, &list[i], &u);
        if (!in_check(p, side)) { move_to_str(&list[i], sb[lb]); lb++; }
        unmake_move(p, &list[i], &u);
    }
    if (la != lb) {
        printf("EVASION SET SIZE MISMATCH %d vs %d in %s\n", la, lb, line_of(p));
        (*bad)++;
    } else {
        for (int i = 0; i < la; i++) {
            int found = 0;
            for (int j = 0; j < lb; j++) if (!strcmp(sa[i], sb[j])) { found = 1; break; }
            if (!found) {
                printf("EVASION MISSING %s in %s\n", sa[i], line_of(p));
                (*bad)++;
                break;
            }
        }
    }
    tot[0] += (uint64_t)m;
    if (depth <= 1) return;
    for (int i = 0; i < m; i++) {
        make_move(p, &list[i], &u);
        if (!in_check(p, side)) ec_walk(p, depth - 1, tot, inchk, drop, bad);
        unmake_move(p, &list[i], &u);
    }
}
#endif

#ifdef LEGAL_PRETEST
static int pc_find(Position *p, int depth, char *path, size_t cap) {
    Move list[MAX_MOVES];
    Undo u;
    int side = p->side;
    int inChk = in_check(p, side);
    Pretest pt;
    if (!inChk) pretest_init(p, &pt);
    int n = gen_moves(p, list);
    for (int i = 0; i < n; i++) {
        int pre = pretest_move(p, &list[i], inChk, &pt);
        if (pre != PRETEST_UNDECIDED) {
            make_move(p, &list[i], &u);
            int illegal = in_check(p, side);
            unmake_move(p, &list[i], &u);
            if ((pre == PRETEST_ILLEGAL) != (illegal != 0)) {
                char mv[8];
                move_to_str(&list[i], mv);
                printf("MISMATCH at depth-left %d after [%s] move %s: pre=%d illegal=%d\n",
                       depth, path, mv, pre, illegal);
                return 1;
            }
        }
        if (depth <= 1) continue;
        make_move(p, &list[i], &u);
        int bad = (pre == PRETEST_UNDECIDED) && in_check(p, side);
        if (!bad) {
            char mv[8];
            move_to_str(&list[i], mv);
            char sub[512];
            snprintf(sub, sizeof sub, "%s%s ", path, mv);
            if (pc_find(p, depth - 1, sub, sizeof sub)) { unmake_move(p, &list[i], &u); return 1; }
        }
        unmake_move(p, &list[i], &u);
    }
    return 0;
}
#endif

int main(int argc, char **argv) {
    search_init();
    search_set_threads(default_threads());

    if (argc > 3 && !strcmp(argv[1], "smpbench")) {
        /* smpbench <movetime_ms> <threads>: the same positions, the same fixed
           time, at a given thread count. Prints nodes per second summed over
           every thread and the depth the main thread reached, which are the two
           quantities a thread-scaling claim has to be built from. */
        static const char *bf[] = {
            "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4",
            "r2q1rk1/ppp2ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPP2PPP/R1BQR1K1 w - - 0 8",
            "2r3k1/1q2bppp/p2pbn2/1p2p3/4P3/1BN2N2/PPPQ1PPP/2R2RK1 w - - 0 14",
            "rnbq1rk1/pp3ppp/2pb1n2/3p4/3P4/2NBPN2/PP3PPP/R1BQ1RK1 w - - 0 9",
            "4rrk1/pp1n1ppp/2pb4/8/2B1P3/2N2P2/PP3P1P/R2R2K1 w - - 0 16",
            "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
            "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
            "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1",
        };
        int ms = atoi(argv[2]);
        int th = atoi(argv[3]);
        int mb = (argc > 4) ? atoi(argv[4]) : 0;
        if (mb > 0) tt_init(mb);
        search_set_threads(th);
        g_use_nnue = 1;
        search_set_quiet(1);
        uint64_t tn = 0;
        double te = 0.0;
        int dsum = 0;
        int n = (int)(sizeof(bf) / sizeof(bf[0]));
        for (int i = 0; i < n; i++) {
            Position p;
            if (!pos_set_fen(&p, bf[i])) { printf("bad fen %d\n", i); return 2; }
            tt_clear();
            search_go(&p, 0, ms / 1000.0, 0);
            tn += search_last_total_nodes();
            te += search_last_elapsed();
            dsum += search_last_depth();
            printf("pos %d depth %d nodes %llu elapsed %.3f\n", i, search_last_depth(),
                   (unsigned long long)search_last_total_nodes(), search_last_elapsed());
            fflush(stdout);
        }
        printf("SMPBENCH threads %d movetime_ms %d positions %d nodes %llu elapsed %.3f nps %.0f depthsum %d hash_mb %d\n",
               th, ms, n, (unsigned long long)tn, te, te > 0 ? tn / te : 0.0, dsum, tt_hash_mb());
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "perft")) {
        int only = -1;
        if (argc > 2) {
            for (int i = 0; i < (int)(sizeof(suite) / sizeof(suite[0])); i++)
                if (!strcmp(argv[2], suite[i].name)) only = i;
            if (only < 0) { printf("unknown position %s\n", argv[2]); return 2; }
        }
        return run_suite(only);
    }

    if (argc > 4 && !strcmp(argv[1], "evalpair")) {
        /* evalpair <fen> <uci a> <uci b>: the network's evaluation of the
           position after each move, from the mover's side, plus the handcrafted
           term decomposition of the same two positions. Used to ask which
           feature class would have to move for the engine to prefer b over a. */
        Position p0;
        if (!pos_set_fen(&p0, argv[2])) { printf("bad fen\n"); return 2; }
        const char *mv[2] = {argv[3], argv[4]};
        double net[2], tot[2];
        double terms[2][64];
        int nf = eval_nfeatures();
        if (nf > 64) nf = 64;
        for (int k = 0; k < 2; k++) {
            Position q = p0;
            Move list[MAX_MOVES];
            int n = gen_legal(&q, list), found = 0;
            Move m = {0};
            for (int i = 0; i < n; i++) {
                char buf[8];
                move_to_str(&list[i], buf);
                if (!strcmp(buf, mv[k])) { m = list[i]; found = 1; break; }
            }
            if (!found) { printf("bad move %s\n", mv[k]); return 2; }
            int sgn = (q.side == WHITE) ? 1 : -1;
            Undo u;
            make_move(&q, &m, &u);
            net[k] = sgn * (double)evaluate_nnue(&q);
            eval_terms(&q, terms[k]);
            tot[k] = 0.0;
            for (int i = 0; i < nf; i++) tot[k] += terms[k][i];
        }
        printf("NET a %.1f b %.1f gap %.1f\n", net[0], net[1], net[1] - net[0]);
        for (int i = 0; i < nf; i++)
            printf("TERM %s a %.2f b %.2f delta %.2f\n", eval_feature_name(i),
                   terms[0][i], terms[1][i], terms[1][i] - terms[0][i]);
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "labelq")) {
        FILE *in = fopen(argv[2], "r");
        FILE *out = fopen(argv[3], "a");
        if (!in || !out) { printf("cannot open\n"); return 2; }
        double budget = argc > 4 ? atof(argv[4]) : 1e9;
        char line[512];
        long done = 0, wrote = 0;
        {
            FILE *prev = fopen(argv[3], "r");
            if (prev) { char buf[512]; while (fgets(buf, sizeof(buf), prev)) done++; fclose(prev); }
        }
        for (long k = 0; k < done; k++) if (!fgets(line, sizeof(line), in)) break;
        double t0 = now_sec();
        while (fgets(line, sizeof(line), in)) {
            if (now_sec() - t0 > budget) break;
            char *nl = strchr(line, '\n');
            if (nl) *nl = 0;
            char *sp = strrchr(line, ' ');
            if (!sp) continue;
            *sp = 0;
            char *sp2 = strrchr(line, ' ');
            if (!sp2) continue;
            *sp2 = 0;
            double res = atof(sp + 1);
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            int cp = quiesce_score(&p);
            if (p.side == BLACK) cp = -cp;
            if (cp > 1500) cp = 1500;
            if (cp < -1500) cp = -1500;
            fprintf(out, "%s %d %.1f\n", line, cp, res);
            wrote++;
            if ((wrote % 500) == 0) fflush(out);
        }
        fflush(out); fclose(in); fclose(out);
        printf("labelled %ld in %.1fs\n", wrote, now_sec()-t0);
        return 0;
    }
    if (argc > 4 && !strcmp(argv[1], "labelsearch")) {
        FILE *in = fopen(argv[2], "r");
        FILE *out = fopen(argv[3], "a");
        if (!in || !out) { printf("cannot open\n"); return 2; }
        uint64_t nodes = strtoull(argv[4], NULL, 10);
        double budget = argc > 5 ? atof(argv[5]) : 1e9;
        char line[512];
        long done = 0, wrote = 0;
        /* resume: skip the lines already present in the output file */
        {
            FILE *prev = fopen(argv[3], "r");
            if (prev) {
                char buf[512];
                while (fgets(buf, sizeof(buf), prev)) done++;
                fclose(prev);
            }
        }
        for (long k = 0; k < done; k++) if (!fgets(line, sizeof(line), in)) break;
        double t0 = now_sec();
        search_set_quiet(1);
        while (fgets(line, sizeof(line), in)) {
            if (now_sec() - t0 > budget) break;
            char *nl = strchr(line, '\n');
            if (nl) *nl = 0;
            char *sp = strrchr(line, ' ');
            if (!sp) continue;
            *sp = 0;
            char *sp2 = strrchr(line, ' ');
            if (!sp2) continue;
            *sp2 = 0;
            double res = atof(sp + 1);
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            search_go(&p, nodes, 0.0, 0);
            int cp = search_last_score();
            if (p.side == BLACK) cp = -cp;
            if (cp > 1500) cp = 1500;
            if (cp < -1500) cp = -1500;
            fprintf(out, "%s %d %.1f\n", line, cp, res);
            wrote++;
            if ((wrote % 200) == 0) fflush(out);
        }
        fflush(out);
        fclose(in); fclose(out);
        printf("labelled %ld positions in %.1f s (%.1f ms/pos)\n", wrote, now_sec() - t0, 1000.0*(now_sec()-t0)/ (wrote?wrote:1));
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "relabel")) {
        FILE *in = fopen(argv[2], "r");
        FILE *out = fopen(argv[3], "w");
        if (!in || !out) { printf("cannot open\n"); return 2; }
        char line[512];
        long n = 0;
        while (fgets(line, sizeof(line), in)) {
            char *nl = strchr(line, '\n');
            if (nl) *nl = 0;
            char *sp = strrchr(line, ' ');
            if (!sp) continue;
            *sp = 0;
            char *sp2 = strrchr(line, ' ');
            if (!sp2) continue;
            *sp2 = 0;
            double res = atof(sp + 1);
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            int cp = evaluate(&p);
            if (p.side != WHITE) cp = -cp;
            if (cp > 1500) cp = 1500;
            if (cp < -1500) cp = -1500;
            fprintf(out, "%s %d %.1f\n", line, cp, res);
            n++;
        }
        fclose(in); fclose(out);
        printf("relabelled %ld rows\n", n);
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "dumpfeatures")) {
        FILE *in = fopen(argv[2], "r");
        FILE *out = fopen(argv[3], "w");
        if (!in || !out) { printf("cannot open files\n"); return 2; }
        char line[512];
        int nf = eval_nfeatures();
        double f[64];
        long n = 0;
        while (fgets(line, sizeof(line), in)) {
            char *nl = strchr(line, '\n');
            if (nl) *nl = 0;
            char *sp = strrchr(line, ' ');
            if (!sp) continue;
            *sp = 0;
            double res = atof(sp + 1);
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            eval_features(&p, f);
            for (int i = 0; i < nf; i++) fprintf(out, "%.6f ", f[i]);
            fprintf(out, "%.3f\n", res);
            n++;
        }
        fclose(in); fclose(out);
        printf("wrote %ld rows\n", n);
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "see")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int to = atoi(argv[3]);
        printf("%d\n", see(&p, to));
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "seecheck")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        Move list[MAX_MOVES];
        int n = gen_moves(&p, list);
        for (int i = 0; i < n; i++) {
            if (!(list[i].flags & FLAG_CAP)) continue;
            Position a = p, b = p;
            int fast = see(&a, list[i].to);
            int slow = see_slow(&b, list[i].to);
            printf("%d-%d %d %d\n", list[i].from, list[i].to, fast, slow);
        }
        return 0;
    }
    if (argc > 4 && !strcmp(argv[1], "seebench")) {
        /* seebench <fen> <impl> <iters>: time the SEE implementations directly.
           impl: 0 exact, 1 approx, 2 replay, 3 slow. Times every capture in the
           position, iters times, and prints nanoseconds per call. */
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int impl = atoi(argv[3]), iters = atoi(argv[4]);
        Move list[MAX_MOVES];
        int nm = gen_moves(&p, list);
        int tos[MAX_MOVES], nc = 0;
        for (int i = 0; i < nm; i++) {
            if (!(list[i].flags & FLAG_CAP)) continue;
            if (p.board[list[i].to] == 0) continue; /* skip en passant, all impls return 0 */
            tos[nc++] = list[i].to;
        }
        if (!nc) { printf("0\n"); return 0; }
        struct timespec t0, t1;
        long long sink = 0;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        for (int it = 0; it < iters; it++) {
            for (int i = 0; i < nc; i++) {
                Position q = p;
                switch (impl) {
                case 0: sink += see(&q, tos[i]); break;
                case 1: sink += see_approx(&q, tos[i]); break;
                case 2: sink += see_replay(&q, tos[i]); break;
                default: sink += see_slow(&q, tos[i]); break;
                }
            }
        }
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double ns = (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
        printf("%.2f %lld\n", ns / (double)(iters * nc), sink);
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "seeapprox")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        printf("%d\n", see_approx(&p, atoi(argv[3])));
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "seereplay")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        printf("%d\n", see_replay(&p, atoi(argv[3])));
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "see3")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int to = atoi(argv[3]);
        printf("%d %d %d %d\n", see(&p, to), see_approx(&p, to), see_replay(&p, to), see_slow(&p, to));
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "seeslow")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        printf("%d\n", see_slow(&p, atoi(argv[3])));
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "dbg")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        Move m; Undo u;
        if (!parse_move(&p, argv[3], &m)) { printf("bad move\n"); return 2; }
        make_move(&p, &m, &u);
        pos_print(&p);
        Move list[MAX_MOVES];
        int n = gen_moves(&p, list);
        printf("pseudo %d\n", n);
        for (int i = 0; i < n; i++) { char b[8]; move_to_str(&list[i], b); printf("%s ", b); }
        printf("\n");
        printf("in_check black=%d white=%d\n", in_check(&p, BLACK), in_check(&p, WHITE));
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "divide")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int d = atoi(argv[3]);
        Move list[MAX_MOVES];
        Undo u;
        int n = gen_moves(&p, list);
        int side = p.side;
        uint64_t total = 0;
        for (int i = 0; i < n; i++) {
            make_move(&p, &list[i], &u);
            if (in_check(&p, side)) { unmake_move(&p, &list[i], &u); continue; }
            uint64_t c = (d == 1) ? 1 : perft(&p, d - 1);
            unmake_move(&p, &list[i], &u);
            char b[8];
            move_to_str(&list[i], b);
            printf("%s %llu\n", b, (unsigned long long)c);
            total += c;
        }
        printf("total %llu\n", (unsigned long long)total);
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "fenperft")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int d = argc > 3 ? atoi(argv[3]) : 1;
        double t0 = now_sec();
        uint64_t nodes = perft(&p, d);
        printf("%llu %.3f\n", (unsigned long long)nodes, now_sec() - t0);
        return 0;
    }
    /* A hash over every generated move list in a tree walk, so two builds with
       different generators can be compared for an identical sequence, not only an
       identical set: from, to, promotion and flags in emission order. */
    if (argc > 3 && !strcmp(argv[1], "genhash")) {
        FILE *f = fopen(argv[2], "r");
        if (!f) { printf("no file\n"); return 2; }
        int depth = atoi(argv[3]);
        char line[512];
        unsigned long long h = 1469598103934665603ULL;
        unsigned long long lists = 0, moves = 0;
        while (fgets(line, sizeof line, f)) {
            char *nl = strchr(line, '\n'); if (nl) *nl = 0;
            if (!line[0] || line[0] == '#') continue;
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            gh_walk(&p, depth, &h, &lists, &moves);
        }
        fclose(f);
        printf("GENHASH %016llx lists %llu moves %llu depth %d\n",
               h, lists, moves, depth);
        return 0;
    }
#ifdef EVASION_GEN
    /* Does the evasion filter keep exactly the legal moves? Walks the tree and at
       every in-check node compares the legal set with and without the filter. */
    if (argc > 3 && !strcmp(argv[1], "evasioncheck")) {
        FILE *f = fopen(argv[2], "r");
        if (!f) { printf("no file\n"); return 2; }
        int depth = atoi(argv[3]);
        char line[512];
        int npos = 0; uint64_t nodes = 0, inchk = 0, drop = 0, bad = 0;
        while (fgets(line, sizeof line, f)) {
            char *nl = strchr(line, '\n'); if (nl) *nl = 0;
            if (!line[0] || line[0] == '#') continue;
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            npos++;
            uint64_t tot[3] = {0, 0, 0};
            ec_walk(&p, depth, tot, &inchk, &drop, &bad);
            nodes += tot[0];
        }
        fclose(f);
        printf("EVASIONCHECK positions %d depth %d nodes %llu in_check_nodes %llu moves_dropped %llu mismatches %llu\n",
               npos, depth, (unsigned long long)nodes, (unsigned long long)inchk,
               (unsigned long long)drop, (unsigned long long)bad);
        return bad ? 1 : 0;
    }
#endif
#ifdef LEGAL_PRETEST
    /* First node in the walk where the pre-test and make-and-test disagree, with
       the move path from the root so it can be replayed. */
    if (argc > 3 && !strcmp(argv[1], "pretestfind")) {
        FILE *f = fopen(argv[2], "r");
        if (!f) { printf("no file\n"); return 2; }
        int depth = atoi(argv[3]);
        char line[512];
        int found = 0;
        while (fgets(line, sizeof line, f) && !found) {
            char *nl = strchr(line, '\n'); if (nl) *nl = 0;
            if (!line[0] || line[0] == '#') continue;
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            char path[512]; path[0] = 0;
            found = pc_find(&p, depth, path, sizeof path);
        }
        fclose(f);
        return found ? 1 : 0;
    }
    /* Differential over a file of FENs: at every node of the walk, every
       pseudo-legal move is judged both ways, by the pre-test and by
       make-and-test, and the two verdicts must agree. Also counts the tree both
       ways, so a move either path would have accepted or rejected alone changes
       the total. */
    if (argc > 3 && !strcmp(argv[1], "pretestcheck")) {
        extern uint64_t perft_pre(Position *p, int depth);
        FILE *f = fopen(argv[2], "r");
        if (!f) { printf("no file\n"); return 2; }
        int depth = atoi(argv[3]);
        char line[512];
        int npos = 0;
        uint64_t mv = 0, bad = 0, nodes_a = 0, nodes_b = 0, tots = 0;
        while (fgets(line, sizeof line, f)) {
            char *nl = strchr(line, '\n'); if (nl) *nl = 0;
            if (!line[0] || line[0] == '#') continue;
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            npos++;
            uint64_t a = perft(&p, depth), b = perft_pre(&p, depth);
            nodes_a += a; nodes_b += b;
            if (a != b) { printf("NODE MISMATCH %llu vs %llu  %s\n", (unsigned long long)a, (unsigned long long)b, line); bad++; }
            /* verdict comparison one ply deep at the root of every position */
            Move list[MAX_MOVES]; Undo u;
            int side = p.side;
            int inChk = in_check(&p, side);
            Pretest pt;
            if (!inChk) pretest_init(&p, &pt);
            int n = gen_moves(&p, list);
            for (int i = 0; i < n; i++) {
                int pre = pretest_move(&p, &list[i], inChk, &pt);
                if (pre == PRETEST_UNDECIDED) continue;
                make_move(&p, &list[i], &u);
                int illegal = in_check(&p, side);
                unmake_move(&p, &list[i], &u);
                mv++;
                if ((pre == PRETEST_ILLEGAL) != (illegal != 0)) {
                    char b1[8]; move_to_str(&list[i], b1);
                    printf("VERDICT MISMATCH %s pre=%d illegal=%d  %s\n", b1, pre, illegal, line);
                    bad++;
                }
            }
            tots += n;
        }
        fclose(f);
        printf("PRETESTCHECK positions %d depth %d nodes_make %llu nodes_pre %llu moves_judged %llu of %llu pseudo mismatches %llu\n",
               npos, depth, (unsigned long long)nodes_a, (unsigned long long)nodes_b,
               (unsigned long long)mv, (unsigned long long)tots, (unsigned long long)bad);
        return bad ? 1 : 0;
    }
    /* The legal move list as the pre-test sees it, one move per line, so it can
       be diffed against `divide FEN 1` move for move rather than only in total. */
    if (argc > 2 && !strcmp(argv[1], "legalpre")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        Move list[MAX_MOVES];
        int side = p.side;
        int inChk = in_check(&p, side);
        Pretest pt;
        if (!inChk) pretest_init(&p, &pt);
        int n = gen_moves(&p, list);
        for (int i = 0; i < n; i++) {
            int pre = pretest_move(&p, &list[i], inChk, &pt);
            if (pre == PRETEST_ILLEGAL) continue;
            if (pre == PRETEST_UNDECIDED) {
                Undo u;
                make_move(&p, &list[i], &u);
                int bad = in_check(&p, side);
                unmake_move(&p, &list[i], &u);
                if (bad) continue;
            }
            char b[8];
            move_to_str(&list[i], b);
            printf("%s\n", b);
        }
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "perftpre")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        uint64_t nodes = perft_pre(&p, atoi(argv[3]));
        printf("%llu\n", (unsigned long long)nodes);
        return 0;
    }
#endif
    if (argc > 2 && !strcmp(argv[1], "evalshare")) {
        /* evaluations per node, so the cost of one evaluation can be turned into
           its share of the cost of one node instead of being guessed at */
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int ms = argc > 3 ? atoi(argv[3]) : 300;
        g_use_nnue = 1;
        search_set_quiet(1);
        search_set_threads(1);
        tt_clear();
        nn_eval_calls = 0;
        search_go(&p, 0, ms / 1000.0, 0);
        unsigned long long nodes = search_last_total_nodes();
        double el = search_last_elapsed();
        printf("EVALSHARE nodes %llu evals %llu evals_per_node %.3f elapsed %.3f ns_per_node %.1f\n",
               nodes, nn_eval_calls, nodes ? (double)nn_eval_calls / (double)nodes : 0.0,
               el, nodes && el > 0 ? el * 1e9 / (double)nodes : 0.0);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "benchlayer2")) {
        int iters = argc > 2 ? atoi(argv[2]) : 2000000;
        double a = bench_layer2(iters);
        printf("layer2 %.1f ns/call\n", a);
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "benchdelta")) {
        /* cost of one make_move + unmake_move with the accumulator live against
           the same with it off, so the delta work is measured and not assumed */
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int iters = argc > 3 ? atoi(argv[3]) : 500000;
        Move list[MAX_MOVES];
        int n = gen_legal(&p, list);
        if (n <= 0) { printf("no moves\n"); return 2; }
        Move m = list[0];
        double t_off, t_on;
        {
            g_use_nnue = 0; nnue_sync(&p);
            struct timespec a, b; long sink = 0;
            clock_gettime(CLOCK_MONOTONIC, &a);
            for (int i = 0; i < iters; i++) { Undo u; make_move(&p, &m, &u); sink += p.key & 1; unmake_move(&p, &m, &u); }
            clock_gettime(CLOCK_MONOTONIC, &b);
            if (sink == 123456789) printf(" ");
            t_off = ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / iters;
        }
        {
            g_use_nnue = 1; nnue_sync(&p);
            struct timespec a, b; long sink = 0;
            clock_gettime(CLOCK_MONOTONIC, &a);
            for (int i = 0; i < iters; i++) { Undo u; make_move(&p, &m, &u); sink += p.key & 1; unmake_move(&p, &m, &u); }
            clock_gettime(CLOCK_MONOTONIC, &b);
            if (sink == 123456789) printf(" ");
            t_on = ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / iters;
            g_use_nnue = 0; nnue_sync(&p);
        }
        printf("make+unmake %.1f ns/move accumulator off, %.1f ns/move on, delta %.1f ns/move\n", t_off, t_on, t_on - t_off);
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "nnuegate")) {
        /* walk random legal lines from each position and check the incremental
           accumulator against a full recompute at every step, both perspectives */
        const char *path = argv[2];
        int npos = argc > 3 ? atoi(argv[3]) : 1000;
        int plies = argc > 4 ? atoi(argv[4]) : 8;
        FILE *fp = fopen(path, "r");
        if (!fp) { printf("bad file\n"); return 2; }
        g_use_nnue = 1;
        char line[512];
        int tested = 0, bad = 0, checks = 0;
        int n_cap = 0, n_ep = 0, n_promo = 0, n_under = 0, n_castle = 0;
        uint64_t rng = 0x243F6A8885A308D3ULL;
        while (fgets(line, sizeof(line), fp) && tested < npos) {
            char *bar = strchr(line, '|');
            if (bar) *bar = 0;
            size_t L = strlen(line);
            while (L && (line[L-1] == '\n' || line[L-1] == '\r' || line[L-1] == ' ')) line[--L] = 0;
            if (!L) continue;
            Position p;
            if (!pos_set_fen(&p, line)) continue;
            nnue_sync(&p);
            checks++; if (!nnue_gate(&p)) bad++;
            tested++;
            int exhaustive = (plies <= 2);
            for (int k = 0; k < plies; k++) {
                Move list[MAX_MOVES];
                int n = gen_legal(&p, list);
                if (n <= 0) break;
                for (int mi = 0; mi < (exhaustive ? n : 1); mi++) {
                rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
                Move m = exhaustive ? list[mi] : list[(int)(rng % (uint64_t)n)];
                if (m.flags & FLAG_CAP) n_cap++;
                if (m.flags & FLAG_EP) n_ep++;
                if (m.flags & FLAG_CASTLE) n_castle++;
                if (m.promo) { n_promo++; if (m.promo != QUEEN) n_under++; }
                Undo u;
                make_move(&p, &m, &u);
                checks++; if (!nnue_gate(&p)) bad++;
                unmake_move(&p, &m, &u);
                checks++; if (!nnue_gate(&p)) bad++;
                }
            }
        }
        fclose(fp);
        g_use_nnue = 0;
        printf("nnuegate positions %d, plies %d, checks %d, mismatches %d\n", tested, plies, checks, bad);
        printf("moves exercised: captures %d, en passant %d, promotions %d (underpromotions %d), castles %d\n",
               n_cap, n_ep, n_promo, n_under, n_castle);
        return bad ? 1 : 0;
    }
    if (argc > 2 && !strcmp(argv[1], "utilbench")) {
        /* CPU seconds per thread against wall seconds, so "the cores are both
           working" is measured rather than inferred from a node ratio */
        Position p;
        const char *fen = "r2q1rk1/ppp2ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPP2PPP/R1BQR1K1 w - - 0 8";
        if (!pos_set_fen(&p, fen)) { printf("bad fen\n"); return 2; }
        int ms = atoi(argv[2]);
        int th = argc > 3 ? atoi(argv[3]) : 2;
        int mb = argc > 4 ? atoi(argv[4]) : 128;
        g_use_nnue = 1;
        search_set_quiet(1);
        search_set_threads(th);
        tt_init(mb);
        tt_clear();
        for (int i = 0; i < 64; i++) g_thread_cpu[i] = 0;
        search_go(&p, 0, ms / 1000.0, 0);
        double wall = search_last_elapsed();
        double sum = 0;
        for (int i = 0; i < th; i++) sum += g_thread_cpu[i];
        for (int i = 0; i < th; i++)
            printf("UTIL thread %d cpu %.3f s  wall %.3f s  util %.1f pct\n",
                   i, g_thread_cpu[i], wall, wall > 0 ? 100.0 * g_thread_cpu[i] / wall : 0.0);
        printf("UTIL threads %d ms %d hash %d  total cpu %.3f s  wall %.3f s  mean util %.1f pct  nodes %llu  nps %.0f\n",
               th, ms, mb, sum, wall, wall > 0 ? 100.0 * sum / (wall * th) : 0.0,
               (unsigned long long)search_last_total_nodes(),
               wall > 0 ? search_last_total_nodes() / wall : 0.0);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "components")) {
        /* the cost of one call of each node primitive, over the same eight
           positions the scaling bench uses, so calls per node from a real search
           turn into a share of the node */
        static const char *bf[] = {
            "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4",
            "r2q1rk1/ppp2ppp/2npbn2/2b1p3/2B1P3/2NP1N2/PPP2PPP/R1BQR1K1 w - - 0 8",
            "2r3k1/1q2bppp/p2pbn2/1p2p3/4P3/1BN2N2/PPPQ1PPP/2R2RK1 w - - 0 14",
            "rnbq1rk1/pp3ppp/2pb1n2/3p4/3P4/2NBPN2/PP3PPP/R1BQ1RK1 w - - 0 9",
            "4rrk1/pp1n1ppp/2pb4/8/2B1P3/2N2P2/PP3P1P/R2R2K1 w - - 0 16",
            "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
            "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
            "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1",
        };
        int iters = argc > 2 ? atoi(argv[2]) : 200000;
        int n = (int)(sizeof(bf) / sizeof(bf[0]));
        double tg = 0, tm = 0, to = 0, tt = 0, ts = 0, tsee = 0, tc = 0;
        for (int i = 0; i < n; i++) {
            Position p;
            if (!pos_set_fen(&p, bf[i])) { printf("bad fen %d\n", i); return 2; }
            double g, m, o, t, st, se, ck;
            bench_prims(&p, iters, &g, &m, &o, &t, &st, &se, &ck);
            tg += g; tm += m; to += o; tt += t; ts += st; tsee += se; tc += ck;
            printf("COMP pos %d gen %.1f makeunmake %.1f order %.1f ttprobe %.1f ttstore %.1f see %.1f incheck %.1f\n",
                   i, g, m, o, t, st, se, ck);
        }
        printf("COMPONENTS positions %d iters %d  gen %.1f  makeunmake %.1f  order %.1f  ttprobe %.1f  ttstore %.1f  see %.1f  incheck %.1f ns per call\n",
               n, iters, tg / n, tm / n, to / n, tt / n, ts / n, tsee / n, tc / n);
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "profc")) {
        /* one real search, then the counters per node */
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int ms = argc > 3 ? atoi(argv[3]) : 300;
        int maxdepth = 0;
        if (argc > 3 && argv[3][0] == 'd') { maxdepth = atoi(argv[3] + 1); ms = 0; }
        g_use_nnue = 1;
        search_set_quiet(1);
        search_set_threads(1);
        tt_clear();
        g_c_gen = g_c_make = g_c_score = g_c_sort = 0;
        g_c_gen_full = g_c_gen_tac = g_c_gen_moves = 0;
        nn_eval_calls = 0;
        search_go(&p, 0, maxdepth ? 0.0 : ms / 1000.0, maxdepth);
        unsigned long long nodes = search_last_total_nodes();
        double el = search_last_elapsed();
        uint64_t v[64];
        search_counters(v);
        printf("PROFC nodes %llu gen %llu make %llu order %llu sort %llu evals %llu store %llu see %llu check %llu timecheck %llu repetition %llu moveiter %llu nulltry %llu\n",
               nodes, g_c_gen, g_c_make, g_c_score, g_c_sort, nn_eval_calls, g_c_store, g_c_see, g_c_check,
               v[26], v[27], v[28], v[23]);
#ifdef LEGAL_PRETEST
        printf("PROFC pretest per node legal %.3f illegal %.3f undecided %.3f inchk_nodes %.4f\n",
               nodes ? (double)v[31] / nodes : 0.0,
               nodes ? (double)v[32] / nodes : 0.0,
               nodes ? (double)v[33] / nodes : 0.0,
               nodes ? (double)v[34] / nodes : 0.0);
#endif
        printf("PROFC per node gen %.3f make %.3f order %.3f evals %.3f store %.3f see %.3f check %.3f timecheck %.4f repetition %.3f moveiter %.3f nulltry %.3f illegal_main %.3f illegal_q %.3f genfull %.3f gentac %.3f genmoves %.3f  ns_per_node %.1f\n",
               nodes ? (double)g_c_gen / nodes : 0.0, nodes ? (double)g_c_make / nodes : 0.0,
               nodes ? (double)g_c_score / nodes : 0.0, nodes ? (double)nn_eval_calls / nodes : 0.0,
               nodes ? (double)g_c_store / nodes : 0.0, nodes ? (double)g_c_see / nodes : 0.0,
               nodes ? (double)g_c_check / nodes : 0.0,
               nodes ? (double)v[26] / nodes : 0.0,
               nodes ? (double)v[27] / nodes : 0.0,
               nodes ? (double)v[28] / nodes : 0.0,
               nodes ? (double)v[23] / nodes : 0.0,
               nodes ? (double)v[29] / nodes : 0.0,
               nodes ? (double)v[30] / nodes : 0.0,
               nodes ? (double)g_c_gen_full / nodes : 0.0,
               nodes ? (double)g_c_gen_tac / nodes : 0.0,
               nodes ? (double)g_c_gen_moves / nodes : 0.0,
               nodes && el > 0 ? el * 1e9 / nodes : 0.0);
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "profileeval")) {
        /* where the nanoseconds in one evaluation actually go, measured in the
           same process and build rather than inferred from a net-size sweep */
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int iters = argc > 3 ? atoi(argv[3]) : 300000;
        g_use_nnue = 1;
        nnue_sync(&p);
        double total = bench_nnue(&p, iters, 0);
        double l2 = bench_layer2(iters);
        double out = bench_output(iters);
        double clamp = bench_clamp(iters);
        double rest = total - l2 - out - clamp;
        printf("PROFILE total %.1f ns  layer2 %.1f  output %.1f  clamp_read %.1f  remainder %.1f\n",
               total, l2, out, clamp, rest);
        printf("PROFILE share total100 layer2 %.1f output %.1f clamp_read %.1f remainder %.1f\n",
               100 * l2 / total, 100 * out / total, 100 * clamp / total, 100 * rest / total);
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "benchnnue")) {
        Position p;
        if (!pos_set_fen(&p, argv[2])) { printf("bad fen\n"); return 2; }
        int iters = argc > 3 ? atoi(argv[3]) : 1000000;
        double a = bench_nnue(&p, iters, 0);
        double b = bench_nnue(&p, iters, 1);
        printf("nnue %.1f ns/eval   handcrafted %.1f ns/eval   ratio %.2f\n", a, b, a / b);
        printf("eval nnue %d   handcrafted %d\n", evaluate_nnue(&p), (g_use_nnue = 0, evaluate(&p)));
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "nnue")) {
        g_use_nnue = 1;
        uci_loop();
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "weights")) {
        if (!eval_load_weights(argv[2])) { printf("info string failed to load weights\n"); }
        uci_loop();
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "mcts")) {
        Position p;
        pos_init(&p);
        char line[4096];
        setvbuf(stdout, NULL, _IOLBF, 0);
        while (fgets(line, sizeof(line), stdin)) {
            char *nl = strchr(line, '\n');
            if (nl) *nl = 0;
            char *save = NULL;
            char *tok = strtok_r(line, " ", &save);
            if (!tok) continue;
            if (!strcmp(tok, "uci")) {
                printf("id name Baseline-MCTS 0.1\nid author Instinct\n");
                printf("option name SearchType type combo default mcts var alpha-beta var mcts\n");
                printf("option name Hash type spin default 64 min 1 max 512\n");
            printf("option name Threads type spin default %d min 1 max 64\n", default_threads());
                printf("uciok\n");
            } else if (!strcmp(tok, "isready")) {
                printf("readyok\n");
            } else if (!strcmp(tok, "ucinewgame")) {
                pos_init(&p);
            } else if (!strcmp(tok, "position")) {
                char *kind = strtok_r(NULL, " ", &save);
                char fen[512] = "";
                if (kind && !strcmp(kind, "startpos")) {
                    pos_init(&p);
                    strtok_r(NULL, " ", &save);
                } else if (kind && !strcmp(kind, "fen")) {
                    char *t;
                    while ((t = strtok_r(NULL, " ", &save)) && strcmp(t, "moves")) {
                        strncat(fen, t, sizeof(fen) - strlen(fen) - 2);
                        strncat(fen, " ", sizeof(fen) - strlen(fen) - 2);
                    }
                    if (!pos_set_fen(&p, fen)) printf("info string bad fen\n");
                }
                char *t;
                while ((t = strtok_r(NULL, " ", &save))) {
                    Move mv;
                    if (parse_move(&p, t, &mv)) { Undo u; make_move(&p, &mv, &u); }
                }
            } else if (!strcmp(tok, "go")) {
                uint64_t nodes = 0;
                double movetime = 0.0;
                int maxdepth = 0;
                char *t;
                while ((t = strtok_r(NULL, " ", &save))) {
                    char *v = strtok_r(NULL, " ", &save);
                    if (!strcmp(t, "depth") && v) maxdepth = atoi(v);
                    else if (!strcmp(t, "nodes") && v) nodes = strtoull(v, NULL, 10);
                    else if (!strcmp(t, "movetime") && v) movetime = atof(v) / 1000.0;
                }
                if (!nodes && movetime <= 0) nodes = 100000;
                Move best;
                uint64_t sims = 0;
                if (mcts_search(&p, nodes, movetime, maxdepth, &best, &sims)) {
                    char b[8];
                    move_to_str(&best, b);
                    printf("bestmove %s\n", b);
                } else printf("bestmove 0000\n");
                fflush(stdout);
            } else if (!strcmp(tok, "quit")) {
                break;
            }
            fflush(stdout);
        }
        return 0;
    }
    uci_loop();
    return 0;
}
