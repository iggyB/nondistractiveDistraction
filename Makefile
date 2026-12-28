CC      ?= cc
CFLAGS  ?= -O2
PREFIX  ?= $(HOME)/.local

BIN     := ndd
SRC     := $(wildcard src/*.c)
OBJ     := $(SRC:src/%.c=build/%.o)
DBGOBJ  := $(SRC:src/%.c=build/debug/%.o)
WARN    := -std=c11 -D_GNU_SOURCE -Wall -Wextra -Wshadow -MMD -MP
SAN     := -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -s $(LDFLAGS) -o $@ $^ -lm

build/%.o: src/%.c | build
	$(CC) $(WARN) $(CFLAGS) -c -o $@ $<

debug: $(BIN)-debug

$(BIN)-debug: $(DBGOBJ)
	$(CC) $(SAN) -o $@ $^ -lm

build/debug/%.o: src/%.c | build/debug
	$(CC) $(WARN) $(SAN) -c -o $@ $<

# Three kinds of test, each of which can be run on its own; `make -j check` is faster.
#   still:    nothing on screen may stay still for too long
#   stress:   all window sizes, loads and theme changes, with the sanitizers
#   terminal: the real program: keys, focus, resizing, restoring the terminal
#   idle:     contrib/idle.bash in a real shell (skipped without tmux)
THEMES  := city mountains shooter plasma kart aquarium world dungeon dream station earth volcano desktop dna
check: $(THEMES:%=still-%) still-help $(THEMES:%=stress-%) check-terminal check-idle

$(THEMES:%=still-%) still-help: still-%: build/still
	./build/still $*

$(THEMES:%=stress-%): stress-%: build/stress
	./build/stress $*

check-terminal: build/terminal $(BIN)-debug
	./build/terminal ./$(BIN)-debug

check-idle: $(BIN)
	./tests/idle.sh

build/still: tests/still.c $(filter-out build/main.o,$(OBJ))
	$(CC) $(WARN) $(CFLAGS) -o $@ $^ -lm

build/stress: tests/stress.c $(filter-out build/debug/main.o,$(DBGOBJ))
	$(CC) $(WARN) $(SAN) -o $@ $^ -lm

build/terminal: tests/terminal.c | build
	$(CC) $(WARN) $(CFLAGS) -o $@ $< -lutil

build build/debug:
	mkdir -p $@

install: $(BIN)
	install -Dm755 $(BIN) $(DESTDIR)$(PREFIX)/bin/$(BIN)
	install -Dm644 contrib/idle.bash $(DESTDIR)$(PREFIX)/share/$(BIN)/idle.bash

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(BIN) $(DESTDIR)$(PREFIX)/share/$(BIN)/idle.bash

# The website, in site/public. Needs emcc: see site/README.md.
site:
	./site/build.py

clean:
	rm -rf build site/public $(BIN) $(BIN)-debug

-include $(OBJ:.o=.d) $(DBGOBJ:.o=.d)

.PHONY: all debug check $(THEMES:%=still-%) still-help $(THEMES:%=stress-%) \
        check-terminal check-idle install uninstall site clean
