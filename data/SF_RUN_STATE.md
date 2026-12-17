# Stockfish-labelled position set - state at stop (17 Dec 2026, 15:00 EET)

Run stopped on request at 15:00. Nothing is running.

## What exists

- `data/sf_labels.txt` - 152,481 positions, Stockfish 19 at 3,000 nodes, strength limiting off (this morning's set, used for the 237 cp net).
- `data/sf_chunks/chunk_000..003.txt.gz` - 1,658,499 further positions, same teacher settings, produced in this run.
- `data/sf_queue_tail.txt.gz` - 200,861 generated positions that were queued but not yet scored.
- Total scored, consistent teacher settings: **1,810,980 positions**.

Label format (frozen): `<fen> <cp>` on one line, cp from Stockfish's point of view (side to move), clipped to +/-1500, mate scores mapped to +/-3000-v*10 before clipping.
Note: the scoring tool wrote whatever FEN text it was given. Positions from the generated queue carry the full 6-field FEN; positions reused from earlier sets were written as bare 4-field FENs (board, side, castling, en passant) because that is what the queue held. Both score identically in Stockfish. The prep scripts accept either.

## Pipeline (data/sf_tools/)

- `gen_fast2.py <queuefile> <nodes/move> <budget_s> <seed>` - self-play FEN generation at 1,500 nodes/move, ~410-430 positions/s, dedupe by a 2^27-bit Bloom filter persisted next to the queue (`<queue>.bloom`).
- `sf_score2.py <nodes> <labelfile> <budget_s> <queuefile>` - Stockfish scoring, ~385-391 positions/s alone on the core. Resumable: it skips as many queue lines as the label file already has. Structural FEN check plus automatic Stockfish restart; anything unscoreable is logged to `bad_fens.txt` and written as `cp 0` so the queue stays aligned.
- `drive.sh` - supervisor: alternates generation and scoring by buffer size, gzips and commits a label chunk every 500k.
- `prep_stream.py` / `prep_b16_stream.py` - stream FENs to packed-bit features (768 inputs) and to the 16-bucket sparse layout, via memmapped .npy files. Not yet run on the full set.
- `train_stream_plain.py` / `train_stream_b16.py` - trainers that read those memmaps in batches. Smoke-tested on 40k rows only.
- `build_pos3.py`, `fix_queue.py` - queue construction and repair.

## If this resumes

1. Score `data/sf_queue_tail.txt.gz` first (~9 minutes), then continue generating; the run reached about 1.47M of 10M.
2. Regenerate `<queue>.bloom` from the queue before generating, or the first chunk will re-emit duplicates.
3. Then train both nets and answer the bucketing question.
