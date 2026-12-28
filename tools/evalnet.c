/* evalnet <fen-label-file>: score positions with the net compiled into the
   engine and print the mean absolute error against the labels.

   The convention matters and is the reason this tool exists: the engine's
   evaluate() returns a side-to-move relative score, while the label files are
   white-relative. Comparing them directly gives an MAE around 455 cp on the
   ladder's validation rows instead of the true 103.9, which looks like a broken
   net rather than a broken comparison. Converted properly, this tool reproduces
   the trainer's held-out MAE to within 0.2 cp (integer quantisation), which is
   what makes it usable for scoring a net the trainer cannot load.

   Build: gcc -O3 -std=gnu11 -DTAPER_WEIGHTS -DTAPER_PAWNSTRUCT
          -DTAPER_END_ORIG -DFUTILITY -mavx2 -mfma -DNNUE_V2 -DNNUE_AVX2
          -I src -o evalnet tools/evalnet.c src/book.c src/board.c
          src/movegen.c src/hash.c src/tt.c src/eval.c src/see.c src/search.c
          src/mcts.c src/nnue.c -lm
   The net is whatever src/nnue_weights_v2.h holds; regenerate that header with
   tools/gen_nnue_v2_trained.py from the net file you want to score. */
#include "chess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: evalnet <fen-label-file>\n"); return 2; }
    FILE *in = fopen(argv[1], "r");
    if (!in) { fprintf(stderr, "cannot open %s\n", argv[1]); return 3; }
    g_use_nnue = 1;
    char line[512];
    long n = 0;
    double sum = 0, sum_sq = 0;
    while (fgets(line, sizeof(line), in)) {
        char *nl = strchr(line, '\n'); if (nl) *nl = 0;
        char *tab = strchr(line, '\t'); if (!tab) continue;
        *tab = 0;
        double lab = atof(tab + 1);
        Position p;
        if (!pos_set_fen(&p, line)) continue;
        nnue_sync(&p);
        int e = evaluate(&p);
        double w = (p.side == WHITE) ? (double)e : -(double)e;   /* white-relative */
        double d = w - lab; if (d < 0) d = -d;
        sum += d; sum_sq += d * d; n++;
    }
    fprintf(stderr, "EVALNET n=%ld MAE %.1f cp rms %.1f\n", n, n ? sum / n : 0, n ? sqrt(sum_sq / n) : 0);
    return 0;
}
