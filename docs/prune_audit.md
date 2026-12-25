# Pruning audit: no rule is responsible

26 December. Ablation on the 481 collapse positions: five builds of the same
source differing only in which pruning rule is compiled in, each asked for its
move at depth 10. A collapse counts as "avoided" when the engine no longer plays
the move it played in the game. The reference build is futility + SEE pruning +
delta pruning + coarse late move reductions.

| variant | avoided | of 481 | share | median drop of avoided | 25th | 75th |
|---|---|---|---|---|---|---|
| ref | 288 | 481 | 59.9% | 274 | 193 | 722 |
| nofut | 277 | 481 | 57.6% | 268 | 191 | 623 |
| nosee | 285 | 481 | 59.3% | 268 | 192 | 634 |
| nodelta | 277 | 481 | 57.6% | 264 | 189 | 624 |
| nolmr | 270 | 481 | 56.1% | 257 | 186 | 648 |
| variant | avoided that the reference also avoids | avoided that the reference does not |
|---|---|---|
| ref | 288 | 0 |
| nofut | 250 | 27 |
| nosee | 275 | 10 |
| nodelta | 265 | 12 |
| nolmr | 238 | 32 |

## What it says

The reference build already plays a different move in 288 of the 481 positions
(59.9 percent) - so the audit's floor is high, and "avoided" here means "changed
its move", not "found a better one". Against that floor, switching any rule off
makes the engine avoid *fewer* collapses: futility off 277, SEE pruning off 285,
delta pruning off 277, late move reductions off 270. The unique contributions -
positions a variant avoids that the reference does not - are 27, 10, 12 and 32
respectively, 2 to 7 percent of the set.

So the refutations are spread across every rule with no dominant one, and no
rule is mis-tuned: each is doing net good. That is the honest negative the audit
was built to detect, and it means the search is not cutting the refutation with
one over-eager rule; it is structurally not looking at the reply.

Two limits worth keeping with the number: "avoided" counts a changed move, not a
better one, and the horizon test already showed that most changed moves are still
collapses (only 19.3 percent of collapses are actually avoided by four more
plies). So the true improvement from disabling a rule is smaller than the
"avoided that the reference does not" column suggests.
