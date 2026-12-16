#include "chess.h"

uint64_t zob_piece[16][64];
uint64_t zob_side;
uint64_t zob_castle[16];
uint64_t zob_ep[9];

static uint64_t rng_state = 0x2545F4914F6CDD1DULL;
static uint64_t next_rand(void) {
    uint64_t x = rng_state;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    rng_state = x;
    return x;
}

void hash_init(void) {
    static int done = 0;
    if (done) return;
    for (int i = 0; i < 16; i++)
        for (int s = 0; s < 64; s++) zob_piece[i][s] = next_rand();
    zob_side = next_rand();
    for (int i = 0; i < 16; i++) zob_castle[i] = next_rand();
    for (int i = 0; i < 9; i++) zob_ep[i] = next_rand();
    done = 1;
}

uint64_t pos_key(const Position *p) {
    uint64_t k = 0;
    for (int sq = 0; sq < 64; sq++)
        if (p->board[sq]) k ^= zob_piece[p->board[sq]][sq];
    if (p->side == BLACK) k ^= zob_side;
    k ^= zob_castle[p->castling];
    if (p->ep >= 0) k ^= zob_ep[p->ep & 7];
    return k;
}
