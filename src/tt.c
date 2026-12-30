#include "chess.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* Transposition table, safe for several threads to probe and store at once
   without a lock.

   Each entry is two 64-bit words, each of them atomic on every machine we
   build for, and the key is stored XORed with the data word:

       ver = key ^ dat          dat = score | move | depth | flag | age

   A reader loads dat and then ver and accepts the entry only if ver ^ dat is
   the key it is looking for. A writer stores dat and then ver. Any interleaving
   of the two words is then either the consistent pair or a failed key check:
   a reader that catches the old data word with the new ver word computes
   key_new ^ dat_new ^ dat_old, which is not key_new unless the two data words
   are equal, and a reader that catches the new data word with the old ver word
   computes key_old ^ dat_old ^ dat_new, which is not key_new either. So a torn
   pair is always a miss, never a wrong score, and no reader ever waits.

   This replaced a plain 16-byte struct, whose fields could be read half-updated
   by another thread. The packing below carries the same fields the struct did,
   with the age narrowed to 6 bits (it wraps at 64 searches, which is harmless:
   age only decides whether an entry is preferred for replacement). */

#ifdef INSTRUMENT
#define CINC(x) ((x)++)
#else
#define CINC(x) ((void)0)
#endif

#define TT_EXACT 1
#define TT_LOWER 2
#define TT_UPPER 3

typedef struct {
    _Atomic uint64_t ver;
    _Atomic uint64_t dat;
} TTEntry;

static uint64_t c_stores = 0, c_replaces = 0, c_skips = 0;
static TTEntry *table = NULL;
static uint64_t entries = 0;
static _Atomic uint8_t cur_age = 0;
static int tt_mb = 16;

static uint64_t pack(int score, int depth, int flag, int age, uint16_t move) {
    return ((uint64_t)(uint16_t)score)
         | ((uint64_t)move << 16)
         | ((uint64_t)((uint8_t)depth) << 32)
         | ((uint64_t)(flag & 3) << 40)
         | ((uint64_t)(age & 63) << 42);
}

static int d_score(uint64_t d) { return (int)(int16_t)(d & 0xFFFF); }
static uint16_t d_move(uint64_t d) { return (uint16_t)((d >> 16) & 0xFFFF); }
static int d_depth(uint64_t d) { return (int)(int8_t)((d >> 32) & 0xFF); }
static int d_flag(uint64_t d) { return (int)((d >> 40) & 3); }
static int d_age(uint64_t d) { return (int)((d >> 42) & 63); }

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

/* Only called between searches, with no thread inside the table. */
void tt_clear(void) {
    if (table) memset(table, 0, entries * sizeof(TTEntry));
    atomic_store_explicit(&cur_age, 0, memory_order_relaxed);
    c_stores = c_replaces = c_skips = 0;
}

int tt_hash_mb(void) { return tt_mb; }

void tt_new_search(void) { atomic_fetch_add_explicit(&cur_age, 1, memory_order_relaxed); }

void tt_counters(uint64_t *stores, uint64_t *replaces, uint64_t *skips) {
#ifdef INSTRUMENT
    *stores = c_stores; *replaces = c_replaces; *skips = c_skips;
#else
    *stores = 0; *replaces = 0; *skips = 0;
#endif
}

/* Ask for the probe's cache line before the probe happens. The probe sits at
   node entry, so the only place with enough work in between is the parent: it
   knows the child's key as soon as the move is made, and the legality check and
   the recursion setup give the prefetch time to land. */
void tt_prefetch(uint64_t key) {
    if (!table) return;
    __builtin_prefetch(&table[key & (entries - 1)], 0, 1);
}

int tt_probe(uint64_t key, int *score, int *depth, int *flag, uint16_t *move) {
    if (!table) return 0;
    TTEntry *e = &table[key & (entries - 1)];
    uint64_t d = atomic_load_explicit(&e->dat, memory_order_acquire);
    if (d == 0) return 0;                       /* empty: flag is never 0 when stored */
    uint64_t v = atomic_load_explicit(&e->ver, memory_order_acquire);
    if ((v ^ d) != key) return 0;
    *score = d_score(d);
    *depth = d_depth(d);
    *flag = d_flag(d);
    *move = d_move(d);
    return 1;
}

unsigned long long g_c_store = 0, g_c_see = 0, g_c_check = 0;

void tt_store(uint64_t key, int score, int depth, int flag, uint16_t move) {
    g_c_store++;
    if (!table) return;
    CINC(c_stores);
    TTEntry *e = &table[key & (entries - 1)];
    int age = (int)atomic_load_explicit(&cur_age, memory_order_relaxed) & 63;

    /* The replacement policy is unchanged from the single-threaded table: an
       entry for the same position is kept if it is more than two plies deeper
       and was written this search, and an entry for another position is kept if
       it is more than two plies deeper and was written this search. */
    uint64_t od = atomic_load_explicit(&e->dat, memory_order_relaxed);
    if (od != 0) {
        uint64_t ov = atomic_load_explicit(&e->ver, memory_order_relaxed);
        int same = ((ov ^ od) == key);
        int odepth = d_depth(od);
        int oage = d_age(od);
        if (same && depth < odepth - 2 && oage == age) { CINC(c_skips); return; }
        if (!same && oage == age && odepth > depth + 2) { CINC(c_skips); return; }
        if (!same) CINC(c_replaces);
    }

    uint64_t nd = pack(score, depth, flag, age, move);
    atomic_store_explicit(&e->dat, nd, memory_order_release);
    atomic_store_explicit(&e->ver, key ^ nd, memory_order_release);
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
