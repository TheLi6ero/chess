# Training record: control and depth-5 nets, full 1,599,986 positions

Kernel `theli6ero/chess-train-full-d5` version 2, Kaggle, four cores, no GPU.
Started 04:13:25 local, last training line 08:38:20 local (6 h 25 m).

## Inputs, verified inside the kernel before training

- control labels `ctl_train.txt` sha256 ee5c7d7a5396c0543339339be9145a4d64fd1c261e7f5a329103d207145efb3c OK
- depth-5 labels `d5_fixed_1_6m.txt` sha256 3b38bbc2fce45c203dfdaeced1d399de9cf74097c8e3243750b1a5723cc740a2 OK
- held-out FENs 20,000; train rows 1,579,986 per label set; mate rate 1.945 percent

## Budget, identical to the depth-13 run

768-256-16-1, one bucket, 5 epochs, lr 0.003 with warmup, same seed,
7,899,930 optimisation steps for each net. The control net is byte-identical to
the one used in the decided depth-13 match (md5 28ed0bf19e3237d6cfa633b043d749a4),
so the control arm is the same object in both matches and only the candidate
differs.

## Fit, which is not the measurement

- control: final running mse 0.11729, HELDOUT n=20000 corr 0.961 MAE 105.5 cp
- depth-5: final running mse 0.55285, HELDOUT n=20000 corr 0.891 MAE 190.0 cp
- depth-13, for comparison: final running mse 0.76939, HELDOUT corr 0.907 MAE 226.6 cp

The depth-5 labels fit better than the depth-13 labels on the same budget.
Fit is not strength: the preview had depth 13 fitting best of the three and
losing, and the full file had it fitting worst and losing.

## Nets

- `net_ctl.txt` md5 28ed0bf19e3237d6cfa633b043d749a4
- `net_d5.txt` md5 874a713d95eceb3dacd93e69637635ca
