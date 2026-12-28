# Wire compatibility with the official Meshtastic protobufs.
# Needs a Python with the "meshtastic" package: set BRIDGE_PYTHON, or it is
# taken from the installed meshtastic command.
CC ?= cc
DIAG = ../../../crowpanel_diag
CORE = $(filter-out %/ckai.c %/bricks.c,$(wildcard ../../src/core/*.c)) $(DIAG)/src/core/utf8.c
BRIDGE_PYTHON ?= $(shell for p in "$$(head -1 "$$(command -v meshtastic 2>/dev/null)" 2>/dev/null | sed -n 's/^\#!//p')" python3; do \
    [ -n "$$p" ] && $$p -c 'import meshtastic.protobuf.mesh_pb2' 2>/dev/null && echo $$p && break; done)

all: run

bridge.so: bridge.c $(CORE) $(wildcard ../../src/core/*.h)
	$(CC) -std=c11 -O1 -g -Wall -Wextra -shared -fPIC -I../../src -I$(DIAG)/src -o $@ bridge.c $(CORE)

run: bridge.so
	@if [ -z "$(BRIDGE_PYTHON)" ]; then echo "SKIPPED: no Python with the meshtastic package (make tools-optional)"; \
	else $(BRIDGE_PYTHON) test_protobuf.py ./bridge.so; fi

clean:
	rm -rf bridge.so bridge.so.dSYM __pycache__
.PHONY: all run clean
