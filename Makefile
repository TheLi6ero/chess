CC = gcc
CFLAGS = -O3 -std=gnu11 -Wall -Wextra -pthread
SRC = src/book.c src/board.c src/movegen.c src/hash.c src/tt.c src/eval.c src/see.c src/search.c src/mcts.c src/nnue.c src/main.c

# The reference build. `make` used to produce a binary without the taper flags
# and without futility, which is a different engine from the one every recorded
# result was measured on: a silently absent compile-time flag is the same class
# of fault as a bypassed gate. These flags are the reference configuration and
# `make check` enforces them from the binary itself.
REF = -DTAPER_WEIGHTS -DTAPER_PAWNSTRUCT -DTAPER_END_ORIG -DFUTILITY

# The source stamp goes into the binary, so a measurement can prove which source
# it ran and a swapped build cannot pass unnoticed. See tools/build_guard.py.
STAMP := $(shell python3 tools/build_guard.py --stamp)
STAMPFLAG = -DBUILD_STAMP='"$(STAMP)"'

engine: $(SRC) src/chess.h
	$(CC) $(CFLAGS) $(REF) $(STAMPFLAG) -o engine $(SRC) -lm

# the trained net, same configuration plus the network
nnue: $(SRC) src/chess.h src/nnue_weights_v2.h
	$(CC) $(CFLAGS) $(REF) $(STAMPFLAG) -mavx2 -mfma -DNNUE_V2 -DNNUE_AVX2 -o engine_nnue $(SRC) -lm

instrument: $(SRC) src/chess.h
	$(CC) $(CFLAGS) -DINSTRUMENT $(REF) $(STAMPFLAG) -o engine_instr $(SRC) -lm

guard:
	python3 tools/build_guard.py --check

check: engine
	python3 tools/build_guard.py --check --binary ./engine
	python3 tools/check_build.py --binary ./engine --require TAPER_WEIGHTS=1 \
	  --require TAPER_PAWNSTRUCT=1 --require TAPER_END_ORIG=1 --require FUTILITY=1

clean:
	rm -f engine engine_nnue engine_instr
.PHONY: clean check guard
