# The next labelling run: design, decided 24 December

One place for every decision about the next time we label positions on Kaggle.
Nothing here has been built yet.

## What was wrong with the last one

- One 1.6M-position session with no visible progress and all-or-nothing output.
- Only the latest version of a slug can be retrieved: `kaggle kernels output`
  takes `owner/slug` and has no version argument (the client's request carries
  user_name and kernel_slug only). Replacing a version therefore destroys the
  previous one's output as far as we are concerned.
- About 250 MB of the output was never data: a 103.2 MB copy of the Stockfish
  binary and a 97.7 MB unzipped positions file, both written into
  `/kaggle/working`, which is what gets committed.

## Shape: one kernel per shard, each its own slug

Four kernels of about 400,000 positions each, with **separate slugs**:

    chess-label13-p0   positions 0-399,999
    chess-label13-p1   positions 400,000-799,999
    chess-label13-p2   positions 800,000-1,199,999
    chess-label13-p3   positions 1,200,000-1,599,999

Separate slugs, not four versions of one slug, because a slug keeps only its
latest version's output. Four slugs means four retrievable artifacts. Each
kernel finishes in roughly 35 to 40 minutes at 50 positions per second per
shard, well inside the projection, and each reports COMPLETE on its own, so
progress is visible as kernels land rather than inferred from a status field.

Batch CPU sessions are capped at 5 concurrently, so four run at once and a fifth
slot stays free. CPU sessions carry no weekly quota.

## What each kernel writes, and where

- Stockfish is copied to `/tmp/stockfish`, not `/kaggle/working`: it needs to be
  executable, not committed.
- The positions file is unzipped to `/tmp`, not `/kaggle/working`.
- Only the shard's own labelled rows stay in `/kaggle/working`.

That takes a kernel's committed output from about 250 MB to about 25 MB, with no
change to what is computed. The output is then a file worth downloading.

## Logging contract

As fixed in `docs/kaggle_progress_logging.md`: per-shard progress every 30 s with
done/total, percentage, rate and ETA, sampled real labels with their scores, a
merged line every 2 minutes, a final summary with counts and sha256, and a resume
that states how many rows it adopted.

## Checkpointing inside a run

Enable internet and store the API token as a Kaggle Secret, then push a rolling
directory of finished row ranges to a private dataset with
`kaggle datasets version` every 15 minutes. That survives any kill and makes
progress visible from outside. Today's kernels have `enable_internet: false` and
cannot do it at all; the secret is a prerequisite, and it has to be created in
the Kaggle web UI by the account holder.

## Resume

Each kernel looks for a checkpoint dataset holding its own shard's rows, adopts
it, and says so in the log with the count found and skipped. Row ranges, not
whole files, so a resumed shard starts where it stopped.

## Assembly and verification

The four outputs are merged locally in shard order, then checked the same four
ways every labelling run is checked: four clean shard exits in each log, exactly
1,599,986 rows, distinct FEN count equal to row count with set equality both ways
against the stride-5 rows of `/tmp/nnue/v3/train.txt`, and a 200-FEN spot check
against the local depth-13 labels.

## Cost

Four sessions, no quota, about 40 minutes wall clock, ~100 MB of output to
download in total.
