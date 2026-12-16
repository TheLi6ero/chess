#include "chess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

/* MCTS / PUCT with a pluggable evaluator.
   The evaluator supplies a value in [-1,1] from the side to move and a prior
   over the legal moves. Today that is the hand-written evaluation plus a
   capture/promotion prior; a policy+value network drops into the same hook. */

static const int CVAL[7] = {0, 100, 320, 330, 500, 900, 20000};

typedef struct MctsNode {
    int32_t parent;
    int32_t firstChild;
    int32_t nextSibling;
    int32_t visits;
    float value;      /* sum of values, from this node's side-to-move view */
    float evalValue;  /* leaf value at expansion */
    float prior;
    uint16_t move;    /* move that led here, packed */
    uint8_t flags;    /* move flags (capture, ep, castle, double) */
    uint8_t expanded;
    uint8_t terminal;
} MctsNode;

typedef void (*MctsEvalFn)(const Position *p, const Move *moves, int n, float *priors, float *value);

static MctsNode *pool = NULL;
static int poolCount = 0, poolCap = 0;
static MctsEvalFn g_eval = NULL;
static double g_start = 0.0, g_timeLimit = 0.0;
static uint64_t g_nodeLimit = 0;
static int g_stopped = 0;

#define C_PUCT 1.5f

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void handcrafted_eval(const Position *p, const Move *moves, int n, float *priors, float *value) {
    int cp = evaluate(p);
    float v = tanhf((float)cp / 400.0f);
    if (v > 0.98f) v = 0.98f;
    if (v < -0.98f) v = -0.98f;
    *value = v;
    float sum = 0.0f;
    for (int i = 0; i < n; i++) {
        float s = 1.0f;
        if (moves[i].flags & FLAG_CAP) {
            int victim = p->board[moves[i].to];
            int vv = victim ? CVAL[PT(victim)] : 100;
            s += 3.0f * (float)vv / 100.0f;
        }
        if (moves[i].promo) s += 4.0f;
        priors[i] = s;
        sum += s;
    }
    if (sum > 0.0f) for (int i = 0; i < n; i++) priors[i] /= sum;
}

void mcts_set_evaluator(MctsEvalFn fn) { g_eval = fn; }
const char *mcts_evaluator_name(void) { return g_eval == handcrafted_eval ? "handcrafted" : "custom"; }
void mcts_use_handcrafted(void) { g_eval = handcrafted_eval; }
void mcts_stop(void) { g_stopped = 1; }

static int new_node(int parent, uint16_t move, uint8_t flags, float prior) {
    if (poolCount >= poolCap) return -1;
    int i = poolCount++;
    pool[i].parent = parent;
    pool[i].firstChild = -1;
    pool[i].nextSibling = -1;
    pool[i].visits = 0;
    pool[i].value = 0.0f;
    pool[i].evalValue = 0.0f;
    pool[i].prior = prior;
    pool[i].move = move;
    pool[i].flags = flags;
    pool[i].expanded = 0;
    pool[i].terminal = 0;
    if (parent >= 0) {
        pool[i].nextSibling = pool[parent].firstChild;
        pool[parent].firstChild = i;
    }
    return i;
}

static void expand(Position *p, int idx) {
    Move moves[MAX_MOVES];
    float priors[MAX_MOVES];
    float val = 0.0f;
    int n = gen_legal(p, moves);
    pool[idx].expanded = 1;
    if (n == 0) {
        pool[idx].terminal = 1;
        pool[idx].evalValue = in_check(p, p->side) ? -1.0f : 0.0f;
        return;
    }
    if (p->halfmove >= 100) {
        pool[idx].terminal = 1;
        pool[idx].evalValue = 0.0f;
        return;
    }
    g_eval(p, moves, n, priors, &val);
    pool[idx].evalValue = val;
    for (int i = 0; i < n; i++) new_node(idx, pack_move(&moves[i]), (uint8_t)moves[i].flags, priors[i]);
}

int mcts_search(Position *root, uint64_t nodeLimit, double timeLimit, int maxdepth, Move *bestOut, uint64_t *nodesOut) {
    if (!g_eval) mcts_use_handcrafted();
    poolCap = (int)(nodeLimit > 0 ? nodeLimit + 4096 : 200000);
    if (poolCap > 4000000) poolCap = 4000000;
    free(pool);
    pool = calloc((size_t)poolCap, sizeof(MctsNode));
    if (!pool) { poolCap = 0; return 0; }
    poolCount = 0;

    g_start = now_sec();
    g_timeLimit = timeLimit;
    g_nodeLimit = nodeLimit;
    g_stopped = 0;

    int rootIdx = new_node(-1, 0, 0, 1.0f);
    expand(root, rootIdx);

    Move pathMoves[MAX_PLY];
    Undo pathUndo[MAX_PLY];
    int pathNodes[MAX_PLY];
    uint64_t sims = 0;
    int depthReached = 0;

    while (!g_stopped) {
        if (nodeLimit && sims >= nodeLimit) break;
        if (timeLimit > 0 && (sims & 63) == 0 && now_sec() - g_start >= timeLimit) break;

        pathNodes[0] = rootIdx;
        int cur = rootIdx, ply = 0;
        Position *p = root;

        /* selection */
        while (pool[cur].expanded && !pool[cur].terminal) {
            float sqrtN = sqrtf((float)pool[cur].visits + 1.0f);
            int best = -1;
            float bestScore = -1e30f;
            for (int c = pool[cur].firstChild; c != -1; c = pool[c].nextSibling) {
                float q = pool[c].visits > 0 ? pool[c].value / (float)pool[c].visits : 0.0f;
                float u = C_PUCT * pool[c].prior * sqrtN / (1.0f + (float)pool[c].visits);
                float s = -q + u;
                if (s > bestScore) { bestScore = s; best = c; }
            }
            if (best < 0) break;
            Move m = unpack_move(pool[best].move);
            m.flags = pool[best].flags;
            Undo u;
            make_move(p, &m, &u);
            pathMoves[ply] = m;
            pathUndo[ply] = u;
            ply++;
            pathNodes[ply] = best;
            cur = best;
            if (ply >= MAX_PLY - 2) break;
        }
        if (ply > depthReached) depthReached = ply;

        /* expansion + evaluation */
        if (!pool[cur].expanded) expand(p, cur);

        float v = pool[cur].evalValue;
        sims++;

        /* backup */
        for (int i = ply; i >= 0; i--) {
            pool[pathNodes[i]].visits++;
            pool[pathNodes[i]].value += ((i % 2) == (ply % 2)) ? v : -v;
        }

        for (int i = ply - 1; i >= 0; i--) unmake_move(p, &pathMoves[i], &pathUndo[i]);
    }

    int best = -1, bestVisits = -1;
    float bestQ = -2.0f;
    for (int c = pool[rootIdx].firstChild; c != -1; c = pool[c].nextSibling) {
        if (pool[c].visits > bestVisits) {
            bestVisits = pool[c].visits;
            best = c;
            bestQ = pool[c].visits > 0 ? pool[c].value / (float)pool[c].visits : 0.0f;
        }
    }
    if (best < 0) { free(pool); pool = NULL; return 0; }
    *bestOut = unpack_move(pool[best].move);
    bestOut->flags = pool[best].flags;
    if (nodesOut) *nodesOut = sims;

    double el = now_sec() - g_start;
    float q = -bestQ;
    if (q > 0.95f) q = 0.95f;
    if (q < -0.95f) q = -0.95f;
    int cp = (int)(200.0f * logf((1.0f + q) / (1.0f - q)));
    char mv[8];
    move_to_str(bestOut, mv);
    printf("info depth %d seldepth %d score cp %d nodes %llu nps %llu time %d pv %s string mcts sims %llu rootvisits %d\n",
           depthReached, depthReached, cp, (unsigned long long)sims,
           (unsigned long long)(el > 0 ? sims / el : 0), (int)(el * 1000), mv,
           (unsigned long long)sims, pool[rootIdx].visits);
    fflush(stdout);
    free(pool);
    pool = NULL;
    return 1;
}
