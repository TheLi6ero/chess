CC = gcc
CFLAGS = -O2 -std=gnu11 -Wall -Wextra
SRC = src/board.c src/movegen.c src/main.c
engine: $(SRC) src/chess.h
	$(CC) $(CFLAGS) -o engine $(SRC)
clean:
	rm -f engine
.PHONY: clean
