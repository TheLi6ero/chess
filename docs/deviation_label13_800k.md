# Deviation record: an 800k depth-13 labelling run alongside the 1.6M run

**Recorded 24 December 2026, before the 800k run finished, so the reason is on
the record rather than reconstructed afterwards.**

## What the active pre-registration says

`docs/prereg_distill_sf_search13_v2.md` names the positions: the v3 training
split, every fifth row, **1,599,986 positions**, labelled by Stockfish 19 at
depth 13. That is the planned experiment and it has not changed.

## What is running

Two labelling runs on the same teacher, same depth, same binary:

| Run | Where | Positions | File |
| --- | --- | --- | --- |
| planned | Kaggle `theli6ero/chess-distill-label13` (version 3) | 1,599,986 | `d13_train.txt` |
| insurance | Kaggle `theli6ero/chess-distill-label13-800k` (version 1) | 799,993 | `d13_train_800k.txt` |

## Why

The 1.6M run is a single 2 h+ Kaggle session whose progress cannot be read while
it runs, and whose output is not guaranteed to be committed if it is killed at
the 12 hour session limit. The 800k run exists so that a failure of the 1.6M run
does not leave us with no depth-13 labels at all.

## Why it is a strict subset, and how that was checked

The 800k run reads the same private dataset, `theli6ero/chess-distill-positions`,
which holds exactly the 1,599,986 stride-5 rows of the v3 training split. The
kernel keeps every second row of that file (`index % 2 == 0`) before sharding, so
every position it labels is a position of the 1.6M set.

Checked on 24 December before the run was pushed:

- dataset positions file: 1,599,986 rows, equal row for row to the stride-5 rows
  of `/tmp/nnue/v3/train.txt` (exact list equality, not a sample).
- selection: 799,993 rows, 799,993 distinct, **0 rows not present in the 1.6M
  set**.
- the kernel prints the selection count, the first and last FEN and a sha256 of
  the first 2,000 FENs, so the selection is provable from its own log.

## What this does not authorise

The 800k file is **not** the planned experiment. If the 1.6M run produces
nothing and the 800k run is the only depth-13 labelling that exists, then
training the first depth-13 net on 799,993 positions instead of 1,599,986 is a
decision for the user, made explicitly, and it must be recorded here when it is
made. It is not an automatic fallback, and any net trained on it must be
described as trained on 799,993 positions, with the pre-registered match read as
a deviation from `prereg_distill_sf_search13_v2.md` rather than as that
pre-registration's result.
