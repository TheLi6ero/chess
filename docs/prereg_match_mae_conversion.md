# Pre-registration: what 8.3 centipawns of held-out MAE is worth in play

Written before the run. Nothing below changes after a result is seen.

## The question

Two nets, same architecture, same teacher, same quantisation, differing only in
how much static-labelled data they saw, score 8.3 centipawns apart on one shared
held-out split. What is that difference worth in Elo at 0.1 s a move?

This is the conversion test the whole data axis rests on. The ladder says data
still helps and is decelerating; whether that is worth buying depends on what a
centipawn of MAE buys in play, and there is exactly one measured conversion
point in the record.

## The two sides

    side A   8.4M net: 8.4M static-labelled positions, about 40 million steps
             held-out MAE 95.4 cp on the ladder's 20,000 rows
    side B   ladder top rung: 1,579,986 static-labelled positions, 7,899,930
             steps, held-out MAE 103.9 cp on the same rows

Both from the same engine source at the same commit with the same flags; the
only difference is the net header compiled in. Net files by md5:
`net_84m_static.txt` f7639a1c1a8a309e57a547d92a79632c and
`net_ladder16m_static.txt` c321dbe24c6178fedf0163148aa9b024, in the dataset
`theli6ero/chess-net-pair-static`.

Both sides: two threads, hash 128, NNUE, futility, no book, no tablebase,
standard protocol.

**Why this pair and not the shipped net.** The shipped net trains on corpus
labels and the 8.4M net on static labels, so a match between them would mix
data, budget and teacher, and the 8.3 cp figure was never measured for the
shipped net at all. This pair holds the teacher and the architecture fixed and
isolates the one variable the ladder measured.

## The sample

2,000 games, fixed, no early stopping. Five shards of 400 games, 200 openings a
shard from slice 2 of `2moves_v1.epd` (indices 2500 to 3500), each played twice
with colours swapped, 0.1 s a move. Same openings as the thread matches and the
four search re-tests, so the samples are comparable.

## The decision rule, fixed by the user before the run

Read on the 95 percent interval of the modelled Elo for side A:

    at or above +15     the MAE-to-Elo conversion is established and a corpus
                        ladder is justified
    +5 to +15           ambiguous; discuss a bigger sample before acting
    below +5            the conversion does not hold and MAE chasing stops

## The expected figure, and how weak it is

The one measured conversion point is the bucketing run: a 3.7 percent MAE
improvement bought +9.6 modelled Elo, with a 95 percent interval of -24.5 to
+43.7. Its interval straddles zero, so it is a point estimate and not a
conversion rate.

Taken at face value it implies about 2.6 Elo per percent of MAE, and 8.3 cp on a
103.9 cp base is 8.0 percent, so the point estimate for side A is about +21 Elo.
That is the expected figure and it should be read as a guess with a wide band,
not as a prediction the run is checking against.

## Secondary readings, not the decision

Nodes per move and depth per move for both sides, as the signature check. Both
nets are the same size and shape, so no speed difference is expected; if one
appears, it belongs to the net's own arithmetic and should be reported.
