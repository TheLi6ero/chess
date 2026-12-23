#include "chess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Opening book. The file is plain text, one position per line:

       <fen> | e2e4:120 d2d4:40

   Each move carries the number of games it was played in, so the engine picks
   among them with that weight instead of always playing the same line. Keys are
   the engine's own position key, computed once at load, so a probe is a lookup
   and costs nothing on the clock.

   This is a product feature and not a strength change: it exists because the
   engine's own opening evaluation is its weakest part, and left alone it leaves
   the book immediately. It changes no evaluation and no search, and it is off
   unless a BookFile is given, so a match run cannot pick it up by accident. */

#define BOOK_MAX_ENTRIES 65536
#define BOOK_MAX_MOVES 8

typedef struct {
    uint64_t key;
    int n;
    char mv[BOOK_MAX_MOVES][6];
    int wt[BOOK_MAX_MOVES];
} BookEntry;

static BookEntry *book_tab;
static int book_n, book_cap;
static int book_on = 1;
static uint64_t book_rng = 0x9E3779B97F4A7C15ULL;

int book_enabled(void) { return book_on; }
void book_set_enabled(int on) { book_on = on ? 1 : 0; }
int book_size(void) { return book_n; }

static unsigned book_rand(void) {
    book_rng ^= book_rng << 13;
    book_rng ^= book_rng >> 7;
    book_rng ^= book_rng << 17;
    return (unsigned)(book_rng >> 33);
}

int book_load(const char *path) {
    if (!path || !*path) return 0;
    FILE *fp = fopen(path, "r");
    if (!fp) return 0;
    if (!book_tab) {
        book_cap = BOOK_MAX_ENTRIES;
        book_tab = (BookEntry *)calloc((size_t)book_cap, sizeof(BookEntry));
        if (!book_tab) { fclose(fp); return 0; }
    }
    book_n = 0;
    char line[512];
    while (fgets(line, sizeof(line), fp) && book_n < book_cap) {
        char *bar = strchr(line, '|');
        if (!bar) continue;
        *bar = 0;
        size_t L = strlen(line);
        while (L && (line[L-1] == ' ' || line[L-1] == '\t' || line[L-1] == '\n' || line[L-1] == '\r')) line[--L] = 0;
        Position p;
        if (!pos_set_fen(&p, line)) continue;
        BookEntry *e = &book_tab[book_n];
        e->key = p.key;
        e->n = 0;
        char *tok = strtok(bar + 1, " \t\n\r");
        while (tok && e->n < BOOK_MAX_MOVES) {
            char *colon = strchr(tok, ':');
            if (!colon) break;
            *colon = 0;
            snprintf(e->mv[e->n], 6, "%s", tok);
            e->wt[e->n] = atoi(colon + 1);
            if (e->wt[e->n] > 0) e->n++;
            tok = strtok(NULL, " \t\n\r");
        }
        if (e->n) book_n++;
    }
    fclose(fp);
    return book_n;
}

int book_probe(const Position *p, Move *out) {
    if (!book_on || !book_tab || book_n <= 0) return 0;
    for (int i = 0; i < book_n; i++) {
        if (book_tab[i].key != p->key) continue;
        BookEntry *e = &book_tab[i];
        int tot = 0;
        for (int j = 0; j < e->n; j++) tot += e->wt[j];
        if (tot <= 0) return 0;
        unsigned r = book_rand() % (unsigned)tot;
        int pick = e->n - 1;
        for (int j = 0; j < e->n; j++) {
            if (r < (unsigned)e->wt[j]) { pick = j; break; }
            r -= (unsigned)e->wt[j];
        }
        return parse_move(p, e->mv[pick], out);
    }
    return 0;
}
