# Host UI simulation (SIMULATED touch/ADC/LCD). Usage: make -C tests/sim
# MESHBOY_LANG=uk runs the Ukrainian screens (screenshots in out-uk).
CC ?= cc
SRC = ../../src
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
          -fsanitize=address,undefined
MESHBOY_LANG ?= en
ifeq ($(MESHBOY_LANG),uk)
LANGDEF = -DMB_LANG_UK=1
OUT ?= out-uk
else ifeq ($(MESHBOY_LANG),en)
LANGDEF =
OUT ?= out
else
$(error MESHBOY_LANG=$(MESHBOY_LANG): use en or uk)
endif
# sim_audit.h watches every text drawn and every snprintf (see there)
SIMFLAGS = $(LANGDEF) -DGFX_AUDIT -include sim_audit.h -Iinclude -I. -I$(SRC) -I$(SRC)/hal -I$(SRC)/ui
BIN ?= ui_sim-$(MESHBOY_LANG)
UI = $(SRC)/ui/ui.c $(SRC)/ui/touch_input.c $(SRC)/ui/app.c $(SRC)/ui/page_menu.c \
     $(SRC)/ui/splash.c $(SRC)/ui/screensaver.c \
     $(SRC)/ui/page_status.c $(SRC)/ui/page_display.c $(SRC)/ui/page_touch.c \
     $(SRC)/ui/page_keyboard.c $(SRC)/ui/page_sd.c $(SRC)/ui/page_buttons.c \
     $(SRC)/ui/page_adkey.c $(SRC)/ui/page_soak.c $(SRC)/ui/page_results.c \
     $(SRC)/ui/page_game.c $(SRC)/report.c
CORE = $(wildcard $(SRC)/core/*.c) $(wildcard $(SRC)/gfx/*.c)
HDR = $(wildcard $(SRC)/*.h $(SRC)/*/*.h) sim_audit.h

all: run

$(BIN): sim_main.c sim_hal.c sim_audit.c $(UI) $(CORE) $(HDR)
	$(CC) $(CFLAGS) $(SIMFLAGS) -o $@ sim_main.c sim_hal.c sim_audit.c $(UI) $(CORE) -lm

run: $(BIN)
	rm -rf $(OUT) && mkdir -p $(OUT)
	$(abspath $(BIN)) $(OUT)
	python3 -I ppm2png.py $(OUT)

clean:
	rm -rf ui_sim ui_sim.dSYM ui_sim-* out out-uk
.PHONY: all run clean
