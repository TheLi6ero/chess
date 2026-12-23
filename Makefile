CC = gcc
CFLAGS = -O3 -std=gnu11 -Wall -Wextra
SRC = src/book.c src/board.c src/movegen.c src/hash.c src/tt.c src/eval.c src/see.c src/search.c src/mcts.c src/nnue.c src/main.c
engine: $(SRC) src/chess.h src/nnue_weights.h
	$(CC) $(CFLAGS) -o engine $(SRC) -lm
instrument: $(SRC) src/chess.h src/nnue_weights.h
	$(CC) $(CFLAGS) -DINSTRUMENT -o engine_instr $(SRC) -lm

clean:
	rm -f engine engine_instr
.PHONY: clean
