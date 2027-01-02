#ifndef CHESS_H
#define CHESS_H

#include <stdint.h>

/* Slider attack detection over occupancy bitboards is the default path.
   -DOCC_BB_OFF restores the mailbox ray walks. -DOCC_VERIFY rebuilds the
   bitboards from the mailbox after every make and unmake and aborts on a
   mismatch; -DOCC_NO_BMI2 forces the portable table index on a CPU that has
   BMI2, so the fallback can be tested rather than assumed. */
#if !defined(OCC_BB_OFF) && !defined(OCC_BB)
#define OCC_BB
#endif

/* Legality pre-test: the side to move's pins and a king-destination check decide
   most moves without making them, and a move the pre-test proves legal skips the
   post-make in_check test. -DLEGAL_PRETEST_OFF restores the make-then-test path;
   -DLEGAL_PRETEST_VERIFY runs the old path beside the new one and aborts on the
   first disagreement. */
#if !defined(LEGAL_PRETEST_OFF) && !defined(LEGAL_PRETEST)
#define LEGAL_PRETEST
#endif

/* Evasion generation: in check, only king moves, captures of the checking piece
   and blocks of its line are kept, so the make-and-test loop at an in-check node
   stops paying for moves that could never be legal. -DEVASION_GEN_OFF restores
   the full list. */
#if !defined(EVASION_GEN_OFF) && !defined(EVASION_GEN)
#define EVASION_GEN
#endif

/* Move generation over the piece bitboards instead of the 64-square mailbox scan.
   -DMB_BITBOARDS_OFF restores the mailbox generators. */
#if !defined(MB_BITBOARDS_OFF) && !defined(MB_BITBOARDS)
#define MB_BITBOARDS
#endif

#define WHITE 0
#define BLACK 1

enum { EMPTY = 0, PAWN = 1, KNIGHT = 2, BISHOP = 3, ROOK = 4, QUEEN = 5, KING = 6 };

#define PC(t, c) ((t) | ((c) << 3))
#define PT(p) ((p) & 7)
#define PCCOL(p) ((p) >> 3)

#define FLAG_NONE 0
#define FLAG_CAP 1
#define FLAG_EP 2
#define FLAG_CASTLE 4
#define FLAG_DOUBLE 8

#define MAX_MOVES 256
#define MAX_PLY 128

typedef struct {
    int from, to, promo, flags;
} Move;

typedef struct {
    int board[64];
    int side;
    int castling; /* 1 WK, 2 WQ, 4 BK, 8 BQ */
    int ep;       /* -1 or target square */
    int halfmove;
    int fullmove;
    int king[2];
    uint64_t key;
#ifdef OCC_BB
    /* Occupancy and piece bitboards, kept in step with board[] by make_move and
       unmake_move. The mailbox stays the source of truth: -DOCC_VERIFY rebuilds
       these from board[] after every make and unmake and aborts on the first
       disagreement, because a wrong occupancy is a silent tree change. */
    uint64_t occ;
    uint64_t bb[2][7];
#endif
} Position;

typedef struct {
    int captured;
    int moved;      /* piece that left its square, before any promotion */
    int castling;
    int ep;
    int halfmove;
    int king[2];
    uint64_t key;
} Undo;

void pos_init(Position *p);
int pos_set_fen(Position *p, const char *fen);
void pos_print(const Position *p);
int square_attacked(const Position *p, int sq, int by);
int in_check(const Position *p, int color);

#ifdef LEGAL_PRETEST
/* One node's pin information for the side to move: the pinned pieces, and for
   each of them the line through the king and the pinner that its move must stay
   on. Computed once per node, before the move loop. */
typedef struct {
    uint64_t pinned;
    uint64_t ray[64];
} Pretest;

#define PRETEST_ILLEGAL   0
#define PRETEST_LEGAL     1
#define PRETEST_UNDECIDED 2

void pretest_init(const Position *p, Pretest *pt);
/* perft through the pre-test instead of make-and-test: a full-tree legality
   differential, since the two must count the same nodes. */
uint64_t perft_pre(Position *p, int depth);
int pretest_move(const Position *p, const Move *m, int in_check_now, const Pretest *pt);
#endif
/* Counters that sit inside the per-move and per-node path are compiled out of a
   release build; `make instrument` and profc read them. */
#ifdef INSTRUMENT
#define PINC(x) ((x)++)
#else
#define PINC(x) ((void)0)
#endif
extern unsigned long long g_c_pre_legal, g_c_pre_illegal, g_c_pre_undec, g_c_inchk_node;

#ifdef EVASION_GEN
/* Every enemy piece attacking sq, as a bitboard. */
uint64_t attackers_to(const Position *p, int sq, int by);
/* Squares strictly between two aligned squares, empty when they are not aligned. */
uint64_t between_mask(int a, int b);
/* Compact a generated list down to the evasions of the current check. */
int gen_evasions_filter(const Position *p, Move *list, int n);
extern unsigned long long g_c_evasion_in, g_c_evasion_out, g_c_evasion_drop;
#endif

void make_move(Position *p, const Move *m, Undo *u);
void unmake_move(Position *p, const Move *m, const Undo *u);
void make_null(Position *p, Undo *u);
void unmake_null(Position *p, Undo *u);

#ifdef MB_BITBOARDS
/* Slider attacks and one directional ray from the board's tables. */
uint64_t bb_attacks(int sq, uint64_t occ, int bishop);
uint64_t bb_ray_from(int sq, int d);
#endif

int gen_moves(const Position *p, Move *list);
int gen_tactical(const Position *p, Move *list);
/* profile counters: one increment per call, search and bench alike */
extern unsigned long long g_c_gen, g_c_make, g_c_score, g_c_sort, g_c_store, g_c_see, g_c_check;
extern unsigned long long g_c_gen_full, g_c_gen_tac, g_c_gen_moves;
int see(Position *p, int to);         /* attack tables, every capture legality-tested */
int see_approx(Position *p, int to);  /* attack tables, no legality test at all */
int see_replay(Position *p, int to);  /* replay through the move generator, exact */
int see_slow(const Position *p, int to);
int gen_legal(const Position *p, Move *list);

uint64_t perft(Position *p, int depth);

void move_to_str(const Move *m, char *buf);
int parse_move(const Position *p, const char *s, Move *out);

/* opening book: off unless a BookFile is loaded */
/* incremental NNUE accumulator: a stack of accumulators, one per ply, per side */
void nnue_sync(const Position *p);      /* full recompute at ply 0, from p */
void nnue_push(const Move *m, const Undo *u);   /* apply the delta of a made move */
void nnue_push_null(void);              /* null move: copy, no delta */
void nnue_pop(void);
int nnue_mark(void);
void nnue_release(int m);                    /* unmake: decrement the stack pointer */
int  nnue_gate(const Position *p);
double bench_layer2(int iterations);      /* 1 when the incremental state matches a full recompute */

int book_load(const char *path);
int book_probe(const Position *p, Move *out);
int book_size(void);
int book_enabled(void);
void book_set_enabled(int on);

#define START_FEN "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

/* hashing */
extern uint64_t zob_piece[16][64];
extern uint64_t zob_side;
extern uint64_t zob_castle[16];
extern uint64_t zob_ep[9];
void hash_init(void);
uint64_t pos_key(const Position *p);

/* search */
void search_init(void);
void search_go(Position *p, uint64_t nodes, double movetime, int depth);
void search_stop(void);
void search_probe_report(void);
int search_is_stopped(void);
void search_counters(uint64_t *v);
void search_set_quiet(int q);
void search_set_multipv(int n);
void search_set_threads(int n);
int search_threads(void);
extern double g_thread_cpu[64];
double thread_cpu_now(void);
uint64_t search_last_total_nodes(void);
double search_last_elapsed(void);
int search_last_depth(void);
int search_last_score(void);
int quiesce_score(Position *p);
void eval_init(void);
void tt_init(int mb);
void tt_clear(void);
void tt_new_search(void);
int tt_probe(uint64_t key, int *score, int *depth, int *flag, uint16_t *move);
void tt_prefetch(uint64_t key);
void tt_store(uint64_t key, int score, int depth, int flag, uint16_t move);
uint16_t pack_move(const Move *m);
Move unpack_move(uint16_t v);
int tt_hash_mb(void);
void tt_counters(uint64_t *stores, uint64_t *replaces, uint64_t *skips);
int evaluate(const Position *p);
void eval_features(const Position *p, double *f);
int eval_nfeatures(void);
const char *eval_feature_name(int i);
int eval_load_weights(const char *path);
void eval_terms(const Position *p, double *out);
int evaluate_nnue(const Position *p);
extern unsigned long long nn_eval_calls;
double bench_nnue(const Position *p, int iterations, int which);
double bench_clamp(int iterations);
void bench_prims(const Position *p, int iters, double *gen, double *mu, double *ord, double *tt,
                 double *store, double *see_c, double *chk);
double bench_output(int iterations);
extern int g_use_nnue;
extern double eval_w[];
int mcts_search(Position *root, uint64_t nodeLimit, double timeLimit, int maxdepth, Move *bestOut, uint64_t *nodesOut);
void mcts_use_handcrafted(void);
void mcts_stop(void);
const char *mcts_evaluator_name(void);

#endif
