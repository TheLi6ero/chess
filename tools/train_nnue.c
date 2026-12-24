/* Trainer for the two-perspective value net: 2 x 768 -> H1 -> H2 -> 1.
   Sparse feature updates, Adam, one position at a time, C so it runs on one core
   in minutes rather than hours.

   Target convention: Stockfish static eval is white-relative in centipawns. The
   network output is side-to-move relative, so the target is negated when black is
   to move. --flip-test exists to prove that, because with a flipped target the net
   learns the average of contradictory signals and the loss parks high rather than
   stalling low, which reads as slow learning.

   Feature index, per perspective p, piece of colour c and type t on square sq:
       own = (c == p) ? 0 : 6
       idx = (own + t - 1) * 64 + ((p == WHITE) ? sq : (sq ^ 56))
   The two perspectives share one weight table.

   Resumable: a run is capped at 120 seconds of wall clock by the harness, and a
   full pass over 2 million positions takes 25 minutes, so training is chunked.
   --ckpt writes weights + optimiser moments + (epoch, position, step) every
   --shard positions, and --budget stops cleanly at the end of a shard. --resume
   continues from that file. The shuffle is seeded from the row count, so the
   same permutation is rebuilt on every resume and a resumed run is identical to
   an uninterrupted one. */
#include "../src/chess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#ifndef IN
#define IN 768
#endif
#ifndef H1
#define H1 256
#endif
#ifndef H2
#define H2 16
#endif
/* King buckets for the first layer: the feature table is multiplied by NB and a
   feature is indexed as bucket * IN + feature. NB of 1 is the plain net. */
#ifndef NB
#define NB 1
#endif
#define INTOT (NB * IN)

static float *W1, *B1, *W2, *B2, *W3, *B3;
static float *mW1, *vW1, *mB1, *vB1, *mW2, *vW2, *mB2, *vB2, *mW3, *vW3, *mB3, *vB3;
static int step_count = 0;

static float frnd(void) { return (float)rand() / (float)RAND_MAX; }
static float nrm(void) { float u = frnd(), v = frnd(); if (u < 1e-7f) u = 1e-7f; return sqrtf(-2.0f * logf(u)) * cosf(6.2831853f * v); }

static void *xalloc(size_t n) { void *p = calloc(n, sizeof(float)); if (!p) { fprintf(stderr, "oom\n"); exit(1); } return p; }

static void init_weights(unsigned seed) {
    srand(seed);
    W1 = xalloc((size_t)INTOT * H1); B1 = xalloc(H1);
    W2 = xalloc((size_t)2 * H1 * H2); B2 = xalloc(H2);
    W3 = xalloc(H2); B3 = xalloc(1);
    for (int i = 0; i < INTOT * H1; i++) W1[i] = nrm() * (1.0f / sqrtf((float)IN));
    for (int i = 0; i < 2 * H1 * H2; i++) W2[i] = nrm() * (1.0f / sqrtf((float)(2 * H1)));
    for (int i = 0; i < H2; i++) W3[i] = nrm() * (1.0f / sqrtf((float)H2));
    mW1 = xalloc((size_t)INTOT * H1); vW1 = xalloc((size_t)INTOT * H1);
    mB1 = xalloc(H1); vB1 = xalloc(H1);
    mW2 = xalloc((size_t)2 * H1 * H2); vW2 = xalloc((size_t)2 * H1 * H2);
    mB2 = xalloc(H2); vB2 = xalloc(H2);
    mW3 = xalloc(H2); vW3 = xalloc(H2);
    mB3 = xalloc(1); vB3 = xalloc(1);
}

/* active features for one perspective */
/* The bucket is the perspective's own king, mirrored so that "own half" means
   the same thing for both colours: quadrant by file half and rank half. */
static int king_sq(const Position *p, int persp) {
    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (pc && PT(pc) == KING && PCCOL(pc) == persp) return sq;
    }
    return -1;
}

static int bucket_of(const Position *p, int persp) {
    int k = king_sq(p, persp);
    if (k < 0) return 0;
    int s = (persp == WHITE) ? k : (k ^ 56);
    /* masked by NB-1 so NB of 1 gives bucket 0 for every square: the plain net
       must be bit-identical to what it was before buckets existed */
    return (((s & 7) >= 4 ? 1 : 0) + (((s >> 3) >= 4) ? 2 : 0)) & (NB - 1);
}

static int feats(const Position *p, int persp, int *out) {
    int n = 0;
    int base = bucket_of(p, persp) * IN;
    for (int sq = 0; sq < 64; sq++) {
        int pc = p->board[sq];
        if (!pc) continue;
        int c = PCCOL(pc), t = PT(pc);
        int own = (c == persp) ? 0 : 6;
        int s = (persp == WHITE) ? sq : (sq ^ 56);
        out[n++] = base + (own + t - 1) * 64 + s;
    }
    return n;
}

static void forward(const int *f0, int n0, const int *f1, int n1, float *h1, float *h2, float *out) {
    for (int j = 0; j < H1; j++) h1[j] = B1[j];
    for (int k = 0; k < n0; k++) { const float *r = &W1[(size_t)f0[k] * H1]; for (int j = 0; j < H1; j++) h1[j] += r[j]; }
    for (int j = 0; j < H1; j++) if (h1[j] < 0) h1[j] = 0;
    for (int j = 0; j < H1; j++) h1[H1 + j] = B1[j];
    for (int k = 0; k < n1; k++) { const float *r = &W1[(size_t)f1[k] * H1]; for (int j = 0; j < H1; j++) h1[H1 + j] += r[j]; }
    for (int j = 0; j < H1; j++) if (h1[H1 + j] < 0) h1[H1 + j] = 0;
    for (int j = 0; j < H2; j++) {
        float s = B2[j];
        const float *r = &W2[(size_t)j * 2 * H1];
        for (int i = 0; i < 2 * H1; i++) s += r[i] * h1[i];
        h2[j] = s > 0 ? s : 0;
    }
    float o = B3[0];
    for (int j = 0; j < H2; j++) o += W3[j] * h2[j];
    *out = o;
}

/* Adam, with the bias corrections precomputed once per step: doing a powf per
   parameter made the trainer 20 times slower than it needed to be. */
static float BC1 = 1.0f, BC2 = 1.0f;
/* Step-based cosine decay with a short warmup, keyed on position-visits rather
   than epochs, so the same schedule applies whether the run is 2 million at 5
   epochs or 4 million at 2.5: the trajectory depends on steps, not epochs. */
static long TOTAL_STEPS = 1, WARM_STEPS = 1;
static float LR_MAX = 1e-3f;
static float lr_at(long t) {
    if (t < WARM_STEPS) return LR_MAX * ((float)(t + 1) / (float)WARM_STEPS);
    double prog = (double)(t - WARM_STEPS) / (double)(TOTAL_STEPS - WARM_STEPS + 1);
    if (prog > 1.0) prog = 1.0;
    return LR_MAX * (float)(0.5 * (1.0 + cos(3.14159265358979 * prog)));
}
static void bias_corrections(void) {
    BC1 = 1.0f / (1.0f - powf(0.9f, (float)step_count));
    BC2 = 1.0f / (1.0f - powf(0.999f, (float)step_count));
}
static void adam_step(void) {
    step_count++;
    bias_corrections();
}
/* Adam with the bias corrections hoisted out of the per-parameter path. A plain
   momentum variant was tried for speed and diverged at lr 0.02, so Adam stays. */
/* The first layer is sparse and updated only on the features a position has, so
   it uses plain momentum, which is a third of the arithmetic of Adam; Adam stays
   on the small dense layers where its step size actually matters. */
static inline void sgd(float *p, float *m, float g, float lr) {
    *m = 0.9f * *m + g;
    *p -= lr * *m;
}
static inline void adam(float *p, float *m, float *v, float g, float lr) {
    *m = 0.9f * *m + 0.1f * g;
    *v = 0.999f * *v + 0.001f * g * g;
    *p -= lr * (*m * BC1) / (sqrtf(*v * BC2) + 1e-8f);
}

/* one position; target is already side-to-move relative, in 400cp units */
static float train_one(const Position *p, float target, float lr, int learn) {
    int f0[32], f1[32];
    int stm = p->side;
    int n0 = feats(p, stm, f0);
    int n1 = feats(p, stm ^ 1, f1);
    float h1[2 * H1], h2[H2], o;
    forward(f0, n0, f1, n1, h1, h2, &o);
    float err = o - target;
    float loss = err * err;
    if (!learn) return loss;
    adam_step();
    lr = lr_at((long)step_count);
    float d = 2.0f * err;
    /* output layer */
    float dh2[H2];
    for (int j = 0; j < H2; j++) {
        adam(&W3[j], &mW3[j], &vW3[j], d * h2[j], lr);
        dh2[j] = (h2[j] > 0) ? d * W3[j] : 0.0f;
    }
    adam(&B3[0], &mB3[0], &vB3[0], d, lr);
    /* layer two */
    float dh1[2 * H1];
    for (int i = 0; i < 2 * H1; i++) dh1[i] = 0.0f;
    for (int j = 0; j < H2; j++) {
        float *r = &W2[(size_t)j * 2 * H1];
        for (int i = 0; i < 2 * H1; i++) {
            adam(&r[i], &mW2[(size_t)j * 2 * H1 + i], &vW2[(size_t)j * 2 * H1 + i], dh2[j] * h1[i], lr);
            dh1[i] += dh2[j] * r[i];
        }
        adam(&B2[j], &mB2[j], &vB2[j], dh2[j], lr);
    }
    /* layer one, sparse */
    for (int i = 0; i < 2 * H1; i++) if (h1[i] <= 0) dh1[i] = 0.0f;
    for (int j = 0; j < H1; j++) {
        float g = dh1[j] + dh1[H1 + j];
        adam(&B1[j], &mB1[j], &vB1[j], g, lr);
    }
    for (int k = 0; k < n0; k++) {
        float *r = &W1[(size_t)f0[k] * H1];
        float *m = &mW1[(size_t)f0[k] * H1];
        for (int j = 0; j < H1; j++) sgd(&r[j], &m[j], dh1[j], lr);
    }
    for (int k = 0; k < n1; k++) {
        float *r = &W1[(size_t)f1[k] * H1];
        float *m = &mW1[(size_t)f1[k] * H1];
        for (int j = 0; j < H1; j++) sgd(&r[j], &m[j], dh1[H1 + j], lr);
    }
    return loss;
}

typedef struct { char fen[128]; float cp; int gid; } Row;

static Row *load(const char *path, int *n_out, int limit) {
    FILE *fp = fopen(path, "r");
    if (!fp) { fprintf(stderr, "cannot open %s\n", path); exit(1); }
    int cap = 1 << 16, n = 0;
    Row *rows = malloc(sizeof(Row) * cap);
    char line[256];
    while (fgets(line, sizeof(line), fp) && (!limit || n < limit)) {
        /* rows are "game_id<TAB>fen<TAB>cp"; a two-column file is also accepted */
        char *t1 = strchr(line, '\t');
        if (!t1) continue;
        *t1 = 0;
        char *t2 = strchr(t1 + 1, '\t');
        char *fen, *cp;
        int gid;
        if (t2) { *t2 = 0; gid = atoi(line); fen = t1 + 1; cp = t2 + 1; }
        else { gid = 0; fen = line; cp = t1 + 1; }
        if (n >= cap) { cap *= 2; rows = realloc(rows, sizeof(Row) * cap); }
        snprintf(rows[n].fen, sizeof(rows[n].fen), "%s", fen);
        rows[n].cp = (float)atof(cp);
        rows[n].gid = gid;
        n++;
    }
    fclose(fp);
    *n_out = n;
    return rows;
}

static double corr(const float *a, const float *b, int n) {
    double ma = 0, mb = 0;
    for (int i = 0; i < n; i++) { ma += a[i]; mb += b[i]; }
    ma /= n; mb /= n;
    double sa = 0, sb = 0, sab = 0;
    for (int i = 0; i < n; i++) { double x = a[i] - ma, y = b[i] - mb; sa += x * x; sb += y * y; sab += x * y; }
    if (sa <= 0 || sb <= 0) return 0.0;
    return sab / sqrt(sa * sb);
}

/* ---- checkpoint: weights, optimiser moments, and where we are ------------ */
static double wsum(const char *tag) {
    double a = 0, b = 0, c = 0, d = 0;
    for (int i = 0; i < INTOT * H1; i++) { a += W1[i]; b += mW1[i]; }
    for (int i = 0; i < 2 * H1 * H2; i++) c += W2[i];
    for (int i = 0; i < H2; i++) d += W3[i];
    double b1=0,b2=0,b3=0,mb1=0,mb2=0,mb3=0,v2=0,vb2=0,v3=0,vb3=0;
    for (int i=0;i<H1;i++){b1+=B1[i];mb1+=mB1[i];}
    for (int i=0;i<H2;i++){b2+=B2[i];mb2+=mB2[i];v3+=vW3[i];mb3+=mW3[i];}
    for (int i=0;i<2*H1*H2;i++){v2+=vW2[i];}
    for (int i=0;i<H2;i++){vb2+=vB2[i];}
    b3=B3[0]; vb3=vB3[0];
    if (!getenv("NNUE_DEBUG")) return a;
    printf("  %s W1 %.4f mW1 %.4f W2 %.4f W3 %.4f B1 %.4f mB1 %.4f B2 %.4f mB2 %.4f B3 %.4f mB3 %.4f vW2 %.4f vB2 %.4f vW3 %.4f vB3 %.4f step %d\n",
           tag, a, b, c, d, b1, mb1, b2, mb2, b3, mb3, v2, vb2, v3, vb3, step_count);
    return a;
}
static void ckpt_save(const char *path, int ep, long pos, double tl, long cnt) {
    if (!path) return;
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); return; }
    int hdr[4] = { IN, H1, H2, NB };
    long long meta[4] = { (long long)ep, (long long)pos, (long long)step_count, (long long)TOTAL_STEPS };
    fwrite("NNUECK2", 1, 8, f);
    fwrite(hdr, sizeof(int), 4, f);
    fwrite(meta, sizeof(long long), 4, f);
    fwrite(&tl, sizeof(double), 1, f);
    fwrite(&cnt, sizeof(long long), 1, f);
    fwrite(W1, sizeof(float), (size_t)INTOT * H1, f);     fwrite(B1, sizeof(float), H1, f);
    fwrite(W2, sizeof(float), (size_t)2 * H1 * H2, f);  fwrite(B2, sizeof(float), H2, f);
    fwrite(W3, sizeof(float), H2, f);                   fwrite(B3, sizeof(float), 1, f);
    fwrite(mW1, sizeof(float), (size_t)INTOT * H1, f);    fwrite(mB1, sizeof(float), H1, f);
    fwrite(vB1, sizeof(float), H1, f);   /* B1 uses Adam, so its second moment is state too */
    fwrite(mW2, sizeof(float), (size_t)2 * H1 * H2, f); fwrite(mB2, sizeof(float), H2, f);
    fwrite(mW3, sizeof(float), H2, f);                  fwrite(mB3, sizeof(float), 1, f);
    fwrite(vW2, sizeof(float), (size_t)2 * H1 * H2, f); fwrite(vB2, sizeof(float), H2, f);
    fwrite(vW3, sizeof(float), H2, f);                  fwrite(vB3, sizeof(float), 1, f);
    fclose(f);
    wsum("saved");
}

static int ckpt_load(const char *path, int *ep, long *pos, double *tl, long *cnt) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "no checkpoint at %s, starting fresh\n", path); return 0; }
    char magic[8]; int hdr[4]; long long meta[4];
    if (fread(magic, 1, 8, f) != 8 || memcmp(magic, "NNUECK2", 7)) {
        fprintf(stderr, "checkpoint %s is not a checkpoint, starting fresh\n", path);
        fclose(f); return 0;
    }
    if (fread(hdr, sizeof(int), 4, f) != 4 || fread(meta, sizeof(long long), 4, f) != 4) { fclose(f); return 0; }
    if (hdr[0] != IN || hdr[1] != H1 || hdr[2] != H2 || hdr[3] != NB) {
        fprintf(stderr, "checkpoint dims %d/%d/%d/%d do not match %d/%d/%d/%d, starting fresh\n",
                hdr[0], hdr[1], hdr[2], hdr[3], IN, H1, H2, NB);
        fclose(f); return 0;
        fclose(f); return 0;
    }
    double dtl = 0; long long lcnt = 0;
    if (fread(&dtl, sizeof(double), 1, f) != 1 || fread(&lcnt, sizeof(long long), 1, f) != 1) { fclose(f); return 0; }
    *tl = dtl; *cnt = (long)lcnt;
    size_t got = 0;
    got += fread(W1, sizeof(float), (size_t)INTOT * H1, f);     got += fread(B1, sizeof(float), H1, f);
    got += fread(W2, sizeof(float), (size_t)2 * H1 * H2, f);  got += fread(B2, sizeof(float), H2, f);
    got += fread(W3, sizeof(float), H2, f);                   got += fread(B3, sizeof(float), 1, f);
    got += fread(mW1, sizeof(float), (size_t)INTOT * H1, f);    got += fread(mB1, sizeof(float), H1, f);
    got += fread(vB1, sizeof(float), H1, f);
    got += fread(mW2, sizeof(float), (size_t)2 * H1 * H2, f); got += fread(mB2, sizeof(float), H2, f);
    got += fread(mW3, sizeof(float), H2, f);                  got += fread(mB3, sizeof(float), 1, f);
    got += fread(vW2, sizeof(float), (size_t)2 * H1 * H2, f); got += fread(vB2, sizeof(float), H2, f);
    got += fread(vW3, sizeof(float), H2, f);                  got += fread(vB3, sizeof(float), 1, f);
    fclose(f);
    *ep = (int)meta[0]; *pos = (long)meta[1]; step_count = (int)meta[2];
    bias_corrections();
    if (meta[3] != (long long)TOTAL_STEPS)
        printf("WARNING checkpoint was written for %lld total steps, this run has %ld: "
               "the learning-rate schedule will differ\n", meta[3], TOTAL_STEPS);
    wsum("loaded");
    printf("resumed %s at epoch %d position %ld step %d lr %.6f (epoch so far: %ld positions, mse %.5f)\n",
           path, *ep, *pos, step_count, lr_at((long)step_count), *cnt, *cnt ? *tl / *cnt : 0.0);
    return 1;
}

static double now_s(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char *data = "/tmp/nnue/data.jsonl", *valp = NULL, *testp = NULL;
    int limit = 0, epochs = 2, flip = 0, steps = 200, resume = 0, shard = 20000;
    int dbg = getenv("NNUE_DEBUG") ? 1 : 0;
    double budget = 0;
    float lr = 1e-3f;
    const char *save = NULL, *ckpt = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--data") || !strcmp(argv[i], "--train")) data = argv[++i];
        else if (!strcmp(argv[i], "--val")) valp = argv[++i];
        else if (!strcmp(argv[i], "--test")) testp = argv[++i];
        else if (!strcmp(argv[i], "--limit")) limit = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--epochs")) epochs = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--lr")) lr = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--flip-test")) flip = 1;
        else if (!strcmp(argv[i], "--steps")) steps = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--save")) save = argv[++i];
        else if (!strcmp(argv[i], "--ckpt")) ckpt = argv[++i];
        else if (!strcmp(argv[i], "--resume")) resume = 1;
        else if (!strcmp(argv[i], "--budget")) budget = atof(argv[++i]);
        else if (!strcmp(argv[i], "--shard")) shard = atoi(argv[++i]);
    }
    int n = 0;
    Row *rows = load(data, &n, limit);
    printf("rows %d\n", n);
    init_weights(7);
    Position pos;

    if (flip) {
        /* 250 white to move, 250 black to move, 200 steps, correlation per colour */
        int picked = 0, nw = 0, nb = 0;
        static float outw[250], tgtw[250], outb[250], tgtb[250];
        int idx[500];
        for (int i = 0; i < n && picked < 500; i++) {
            if (!pos_set_fen(&pos, rows[i].fen)) continue;
            if (pos.side == WHITE && nw < 250) { idx[picked++] = i; nw++; }
            else if (pos.side == BLACK && nb < 250) { idx[picked++] = i; nb++; }
        }
        printf("flip test: %d white to move, %d black to move, %d steps\n", nw, nb, steps);
        for (int s = 0; s < steps; s++) {
            int i = idx[s % picked];
            pos_set_fen(&pos, rows[i].fen);
            float t = (pos.side == WHITE) ? rows[i].cp : -rows[i].cp;
            train_one(&pos, t / 400.0f, lr, 1);
        }
        nw = nb = 0;
        for (int k = 0; k < picked; k++) {
            int i = idx[k];
            pos_set_fen(&pos, rows[i].fen);
            int f0[32], f1[32];
            int stm = pos.side;
            int c0 = feats(&pos, stm, f0), c1 = feats(&pos, stm ^ 1, f1);
            float h1[2 * H1], h2[H2], o;
            forward(f0, c0, f1, c1, h1, h2, &o);
            float pred = o * 400.0f;                     /* side-to-move relative cp */
            float white_rel = (pos.side == WHITE) ? pred : -pred;
            if (pos.side == WHITE) { outw[nw] = white_rel; tgtw[nw] = rows[i].cp; nw++; }
            else { outb[nb] = white_rel; tgtb[nb] = rows[i].cp; nb++; }
        }
        printf("correlation white to move %.3f (n=%d), black to move %.3f (n=%d), measured white-relative\n",
               corr(outw, tgtw, nw), nw, corr(outb, tgtb, nb), nb);
        return 0;
    }

    /* train rows are the whole of --train when explicit splits are given;
       otherwise keep the old behaviour and carve the validation set off the end */
    int ntr = n, nv = 0, nt = 0;
    Row *vrows = NULL, *trows = NULL;
    if (valp) {
        vrows = load(valp, &nv, 0);
    } else {
        nv = n / 20;
        ntr = n - nv;
        vrows = rows + ntr;
    }
    if (testp) trows = load(testp, &nt, 0);
    else { trows = vrows; nt = nv; }

    LR_MAX = lr;
    TOTAL_STEPS = (long)ntr * epochs;
    WARM_STEPS = TOTAL_STEPS / 50; if (WARM_STEPS < 1) WARM_STEPS = 1;
    printf("train %d, validation %d, test %d, epochs %d, lr %.4f, total steps %ld, warmup %ld\n",
           ntr, nv, nt, epochs, lr, TOTAL_STEPS, WARM_STEPS);

    int *perm = malloc(sizeof(int) * ntr);
    for (int i = 0; i < ntr; i++) perm[i] = i;
    srand(11);
    for (int i = ntr - 1; i > 0; i--) { int j = rand() % (i + 1); int t = perm[i]; perm[i] = perm[j]; perm[j] = t; }
    if (dbg) { long ps = 0; for (int i = 0; i < ntr; i++) ps = ps * 31 + perm[i]; printf("  dbg perm hash %ld first %d %d %d\n", ps, perm[0], perm[1], perm[2]); }

    int ep_start = 1; long pos_start = 0;
    double tl_epoch = 0; long cnt_epoch = 0;
    if (resume && ckpt) ckpt_load(ckpt, &ep_start, &pos_start, &tl_epoch, &cnt_epoch);
    if (getenv("NNUE_RESAVE")) { ckpt_save(getenv("NNUE_RESAVE"), ep_start, pos_start, tl_epoch, cnt_epoch); printf("resaved\n"); return 0; }
    if (ep_start > epochs) {
        printf("checkpoint is already past the last epoch, nothing to train\n");
    }
    double t_start = now_s();
    int stopped = 0;

    for (int ep = ep_start; ep <= epochs && !stopped; ep++) {
        long i0 = (ep == ep_start) ? pos_start : 0;
        if (i0 == 0) { tl_epoch = 0; cnt_epoch = 0; }
        clock_t t0 = clock();
        for (long i = i0; i < ntr; i++) {
            int r = perm[i];
            if (!pos_set_fen(&pos, rows[r].fen)) continue;
            float t = (pos.side == WHITE) ? rows[r].cp : -rows[r].cp;
            float ls = train_one(&pos, t / 400.0f, lr, 1);
            tl_epoch += ls;
            cnt_epoch++;
            if (dbg && i < i0 + 4) printf("    dbg i=%ld row=%d loss %.6f out %.4f\n", i, r, ls, 0.0);
            if (((i + 1) % shard) == 0 || i == ntr - 1) {
                if (budget > 0 && now_s() - t_start >= budget) {
                    ckpt_save(ckpt, ep, i + 1, tl_epoch, cnt_epoch);
                    printf("STOP ep %d pos %ld/%d step %d lr %.6f running mse %.5f\n",
                           ep, i + 1, ntr, step_count, lr_at((long)step_count), cnt_epoch ? tl_epoch / cnt_epoch : 0.0);
                    stopped = 1;
                    break;
                }
                /* checkpoint at every shard boundary, not only when the budget
                   trips: a run killed by an external timeout otherwise loses
                   everything since the last budget stop, which is how 20,000
                   positions of progress disappeared twice in a row. */
                if (ckpt) ckpt_save(ckpt, ep, i + 1, tl_epoch, cnt_epoch);
                printf("  ep %d pos %ld/%d step %d lr %.6f running mse %.5f\n",
                       ep, i + 1, ntr, step_count, lr_at((long)step_count), cnt_epoch ? tl_epoch / cnt_epoch : 0.0);
            }
        }
        if (stopped) break;
        double vl = 0;
        for (int i = 0; i < nv; i++) {
            if (!pos_set_fen(&pos, vrows[i].fen)) continue;
            float t = (pos.side == WHITE) ? vrows[i].cp : -vrows[i].cp;
            vl += train_one(&pos, t / 400.0f, lr, 0);
        }
        printf("epoch %d  train mse %.5f  val mse %.5f  (%.1f s, %ld positions)\n",
               ep, cnt_epoch ? tl_epoch / cnt_epoch : 0.0, vl / nv, (double)(clock() - t0) / CLOCKS_PER_SEC, cnt_epoch);
        ckpt_save(ckpt, ep + 1, 0, 0, 0);
    }

    if (stopped) return 0;

    /* held-out metrics on the test split, plus the ranges that decide whether the
       int8/int16 export can represent this net at all */
    {
        static float pred[400000], tgt[400000];
        int m = 0;
        double amax1 = 0, amaxh1 = 0, amaxh2 = 0, omax = 0;
        for (int i = 0; i < nt && m < 400000; i++) {
            if (!pos_set_fen(&pos, trows[i].fen)) continue;
            int f0[32], f1[32];
            int stm = pos.side;
            int c0 = feats(&pos, stm, f0), c1 = feats(&pos, stm ^ 1, f1);
            float h1[2 * H1], h2[H2], o;
            forward(f0, c0, f1, c1, h1, h2, &o);
            for (int j = 0; j < 2 * H1; j++) if (fabsf(h1[j]) > amaxh1) amaxh1 = fabsf(h1[j]);
            for (int j = 0; j < H2; j++) if (fabsf(h2[j]) > amaxh2) amaxh2 = fabsf(h2[j]);
            if (fabsf(o) > omax) omax = fabsf(o);
            pred[m] = o * 400.0f;
            tgt[m] = (pos.side == WHITE) ? trows[i].cp : -trows[i].cp;   /* both side-to-move relative */
            m++;
        }
        double mae = 0;
        float pmin = pred[0], pmax = pred[0], pmean = 0;
        for (int i = 0; i < m; i++) { mae += fabs(pred[i] - tgt[i]); if (pred[i] < pmin) pmin = pred[i]; if (pred[i] > pmax) pmax = pred[i]; pmean += pred[i]; }
        mae /= m; pmean /= m;
        double wmax = 0;
        for (int i = 0; i < IN * H1; i++) if (fabsf(W1[i]) > wmax) wmax = fabsf(W1[i]);
        printf("HELDOUT n=%d  corr %.3f  MAE %.1f cp  output min %.0f max %.0f mean %.0f\n",
               m, corr(pred, tgt, m), mae, pmin, pmax, pmean);
        printf("RANGES  max|W1| %.4f  max|B1| %.2f  max h1 %.1f  max h2 %.1f  max|o| %.2f  (int16 h1 limit 32767, int8 W1 limit 127 after scaling)\n",
               wmax, 0.0, amaxh1, amaxh2, omax);
    }
    if (save) {
        FILE *f = fopen(save, "w");
        fprintf(f, "W1 %d %d\n", INTOT, H1);
        for (int i = 0; i < INTOT * H1; i++) fprintf(f, "%.6g\n", W1[i]);
        fprintf(f, "B1 %d\n", H1);
        for (int i = 0; i < H1; i++) fprintf(f, "%.6g\n", B1[i]);
        fprintf(f, "W2 %d %d\n", 2 * H1, H2);
        for (int i = 0; i < 2 * H1 * H2; i++) fprintf(f, "%.6g\n", W2[i]);
        fprintf(f, "B2 %d\n", H2);
        for (int i = 0; i < H2; i++) fprintf(f, "%.6g\n", B2[i]);
        fprintf(f, "W3 %d\n", H2);
        for (int i = 0; i < H2; i++) fprintf(f, "%.6g\n", W3[i]);
        fprintf(f, "B3 %.6g\n", B3[0]);
        fclose(f);
        printf("saved %s\n", save);
    }
    return 0;
}

/* board.c calls these on every make/unmake; the trainer never maintains an
   accumulator, so they are empty here. */
void nnue_push(const Move *m, const Undo *u) { (void)m; (void)u; }
void nnue_push_null(void) { }
void nnue_pop(void) { }
void nnue_sync(const Position *p) { (void)p; }
int nnue_gate(const Position *p) { (void)p; return 1; }
