CC ?= cc
CFLAGS ?= -std=gnu11 -O2 -Wall -Wextra -pthread
LDFLAGS ?= -pthread -lm
ARGS ?=

SRC := $(wildcard src/*.c)
OBJ := $(SRC:.c=.o)
BIN := restaurant

.PHONY: build run clean

build: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

run: build
	./bootstrap.sh $(ARGS)

clean:
	rm -f $(OBJ) $(BIN)
	rm -f /tmp/restaurant.pid
