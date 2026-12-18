#include "chess.h"
#include <stdlib.h>
#include <string.h>

/* Modest transposition table: 16 bytes per entry, default 16 MB (~1M entries).
   A weak CPU is cache-starved, so a bigger table mostly adds misses; 16 MB
   keeps the working set close to L3 on small machines. */

#ifdef INSTRUMENT
#define CINC(x) ((x)++)
#else
#define CINC(x) ((void)0)
#endif

#define TT_EXACT 1
#define TT_LOWER 2
#define TT_UPPER 3

typedef struct {
    uint64_t key;
    int16_t score;
    uint16_t move;
    int8_t depth;
    uint8_t flag;
    uint8_t age;
    uint8_t pad;
} TTEntry;

static uint64_t c_stores = 0, c_replaces = 0, c_skips = 0;
static TTEntry *table = NULL;
static uint64_t entries = 0;
static uint8_t cur_age = 0;
static int tt_mb = 16;

void tt_init(int mb) {
    if (mb < 1) mb = 1;
    tt_mb = mb;
    uint64_t bytes = (uint64_t)mb * 1024 * 1024;
    entries = bytes / sizeof(TTEntry);
    uint64_t p = 1;
    while (p * 2 <= entries) p *= 2;
    entries = p;
    free(table);
    table = calloc(entries, sizeof(TTEntry));
}

void tt_clear(void) {
    if (table) memset(table, 0, entries * sizeof(TTEntry));
    cur_age = 0;
    c_stores = c_replaces = c_skips = 0;
}

int tt_hash_mb(void) { return tt_mb; }

void tt_new_search(void) { cur_age++; }

void tt_counters(uint64_t *stores, uint64_t *replaces, uint64_t *skips) {
#ifdef INSTRUMENT
    *stores = c_stores; *replaces = c_replaces; *skips = c_skips;
#else
    *stores = 0; *replaces = 0; *skips = 0;
#endif
}

int tt_probe(uint64_t key, int *score, int *depth, int *flag, uint16_t *move) {
    if (!table) return 0;
    TTEntry *e = &table[key & (entries - 1)];
    if (e->flag == 0 || e->key != key) return 0;
    *score = e->score;
    *depth = e->depth;
    *flag = e->flag;
    *move = e->move;
    return 1;
}

void tt_store(uint64_t key, int score, int depth, int flag, uint16_t move) {
    if (!table) return;
    CINC(c_stores);
    TTEntry *e = &table[key & (entries - 1)];
    if (e->flag != 0 && e->key == key && depth < e->depth - 2 && e->age == cur_age) { CINC(c_skips); return; }
    if (e->flag != 0 && e->key != key && e->age == cur_age && e->depth > depth + 2) { CINC(c_skips); return; }
    if (e->flag != 0 && e->key != key) CINC(c_replaces);
    e->key = key;
    e->score = (int16_t)score;
    e->move = move;
    e->depth = (int8_t)depth;
    e->flag = (uint8_t)flag;
    e->age = cur_age;
}

uint16_t pack_move(const Move *m) {
    return (uint16_t)((m->from & 63) | ((m->to & 63) << 6) | ((m->promo & 7) << 12));
}

Move unpack_move(uint16_t v) {
    Move m;
    m.from = v & 63;
    m.to = (v >> 6) & 63;
    m.promo = (v >> 12) & 7;
    m.flags = 0;
    return m;
}
