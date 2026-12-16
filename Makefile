CC = gcc
CFLAGS = -O2 -std=gnu11 -Wall -Wextra
SRC = src/board.c src/movegen.c src/hash.c src/tt.c src/eval.c src/search.c src/mcts.c src/main.c
engine: $(SRC) src/chess.h
	$(CC) $(CFLAGS) -o engine $(SRC) -lm
clean:
	rm -f engine
.PHONY: clean
