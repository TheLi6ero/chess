# Every Kaggle labelling run logs its own progress (24 December)

The user's instruction, 24 December: when anything new is started on Kaggle, the
log must show where it has got to and what percentage, and the computed values
must come out as they are produced, not just at the end. Change the code, do not
start another run the same way.

## The log contract

Flushed on every line, so it appears live on the notebook page:

- **Per shard, every 30 seconds:** `shard i/n: done/total rows (pct%), rate pos/s,
  eta mm:ss, zeros N`.
- **A sample of real labelled rows** every 5,000 positions: `<fen> -> cp <score>`,
  so the labels are visibly real numbers and a shard producing zeros is caught
  while stopping it is still cheap. Each shard also reports its zero count in
  every progress line and in its summary.
- **Merged line every 2 minutes:** overall `done/total`, overall percentage,
  overall rate and ETA, elapsed minutes.
- **Final summary:** merge count, per-shard counts, and the sha256 of the merged
  output and of each shard.
- **Resume, stated out loud:** how many rows were found in the output file and
  adopted, and how many were skipped, so a restart is visible rather than
  inferred.

## What is not possible from outside

A running Kaggle kernel's log cannot be read through the API: `kaggle kernels
output` returns nothing until the version finishes, and `kaggle kernels status`
gives only the state. The log is visible on the notebook page to anyone signed
into the owning account. On 24 December that was the user, not us: the vault's
Kaggle password is rejected by kaggle.com, and signing in with the Google
account offered to create a new Kaggle account rather than link the existing
one, which was not done. So the progress lines are for the user and the parent
to watch on the page, and our own verification stays with the finished output.

## Applies to

Every future labelling run, including the four-kernel 400k split described in
`DECISIONS.md`, whose kernels must each log this way for their own shard.
