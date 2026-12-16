#include "chess.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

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
            printf("id name Baseline 0.1\n");
            printf("id author Instinct\n");
            printf("option name Hash type spin default 16 min 1 max 1024\n");
            printf("uciok\n");
        } else if (!strcmp(tok, "isready")) {
            printf("readyok\n");
        } else if (!strcmp(tok, "ucinewgame")) {
            pos_init(&pos);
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
        } else if (!strcmp(tok, "go")) {
            int depth = 1;
            char *t;
            while ((t = strtok_r(NULL, " ", &save))) {
                if (!strcmp(t, "depth")) {
                    char *v = strtok_r(NULL, " ", &save);
                    if (v) depth = atoi(v);
                } else if (!strcmp(t, "perft")) {
                    char *v = strtok_r(NULL, " ", &save);
                    int d = v ? atoi(v) : 1;
                    double t0 = now_sec();
                    uint64_t nodes = perft(&pos, d);
                    printf("info string perft depth %d nodes %llu time %.3f\n", d,
                           (unsigned long long)nodes, now_sec() - t0);
                }
            }
            Move list[MAX_MOVES];
            int n = gen_legal(&pos, list);
            if (n == 0) {
                printf("bestmove 0000\n");
            } else {
                char buf[8];
                move_to_str(&list[0], buf);
                printf("info depth %d nodes 0\n", depth);
                printf("bestmove %s\n", buf);
            }
        } else if (!strcmp(tok, "perft")) {
            char *v = strtok_r(NULL, " ", &save);
            int d = v ? atoi(v) : 1;
            double t0 = now_sec();
            uint64_t nodes = perft(&pos, d);
            printf("perft %d nodes %llu time %.3f\n", d, (unsigned long long)nodes, now_sec() - t0);
        } else if (!strcmp(tok, "d")) {
            pos_print(&pos);
        } else if (!strcmp(tok, "quit")) {
            break;
        }
        fflush(stdout);
    }
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "perft")) {
        int only = -1;
        if (argc > 2) {
            for (int i = 0; i < (int)(sizeof(suite) / sizeof(suite[0])); i++)
                if (!strcmp(argv[2], suite[i].name)) only = i;
            if (only < 0) { printf("unknown position %s\n", argv[2]); return 2; }
        }
        return run_suite(only);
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
    uci_loop();
    return 0;
}
