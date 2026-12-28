# Host tests of the hardware-independent code (src/core). Usage: make -C tests
# Files are compiled in parallel and the suites run side by side.
CC ?= cc
JOBS ?= $(shell sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
DIAG = ../../crowpanel_diag
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
          -I../src -I$(DIAG)/src -I.
SUITES = wire keys chat checkers link comm pair dots bricks
SRC = $(wildcard test_*.c) fakeradio.c unit.c $(wildcard ../src/core/*.c) $(DIAG)/src/core/utf8.c
OBJ = $(addprefix obj/,$(notdir $(SRC:.c=.o)))
VPATH = .:../src/core:$(DIAG)/src/core

all:
	@$(MAKE) --no-print-directory -j$(JOBS) host_tests
	@$(MAKE) --no-print-directory -j$(JOBS) $(addprefix run-,$(SUITES))

obj/%.o: %.c $(wildcard ../src/core/*.h) $(wildcard *.h)
	@mkdir -p obj
	$(CC) $(CFLAGS) -c $< -o $@

host_tests: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) -lm

run-%: host_tests
	@./host_tests $* > obj/$*.log 2>&1; rc=$$?; cat obj/$*.log; exit $$rc

clean:
	rm -rf host_tests host_tests.dSYM obj

.PHONY: all clean
