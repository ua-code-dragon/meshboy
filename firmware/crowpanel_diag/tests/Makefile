# Host unit tests for the hardware-independent layer (src/core).
# Usage: make -C tests        (uses the system C compiler)
CC ?= cc
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I../src
CORE = ../src/core/crc32.c ../src/core/utf8.c ../src/core/stats.c ../src/core/adkey.c \
       ../src/core/touchcal.c ../src/core/sdcheck.c ../src/core/debounce.c ../src/core/results.c \
       ../src/core/img_rle.c ../src/core/game.c ../src/core/gamekeys.c ../src/gfx/img_mascot_splash.c ../src/gfx/img_mascot_saver.c
TESTS = test_main.c test_crc_utf8.c test_stats.c test_adkey.c test_touchcal.c \
        test_sdcheck.c test_debounce.c test_img.c test_game.c test_gamekeys.c

all: run

host_tests: $(CORE) $(TESTS) testfw.h
	$(CC) $(CFLAGS) -o $@ $(TESTS) $(CORE) -lm

run: host_tests
	./host_tests

clean:
	rm -f host_tests
	rm -rf host_tests.dSYM

.PHONY: all run clean
