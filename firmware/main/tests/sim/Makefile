# Host UI simulation of the main firmware. Usage: make -C tests/sim
# MESHBOY_LANG=uk runs the Ukrainian screens (screenshots in out-uk).
# `make docs` writes the pictures of the documentation instead (docs_screens.c).
CC ?= cc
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
SRC = ../../src
DIAG = ../../../crowpanel_diag
D = $(DIAG)/src
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
          -fsanitize=address,undefined
# sim_audit.h watches every text drawn and every snprintf (see there)
AUDIT = $(LANGDEF) -DGFX_AUDIT -include $(DIAG)/tests/sim/sim_audit.h
INC = $(AUDIT) -I. -Iinclude -I.. -I$(SRC) -I$(SRC)/ui -I$(DIAG)/tests/sim/include -I$(D) -I$(D)/hal
MAIN = $(wildcard $(SRC)/core/*.c) $(wildcard $(SRC)/ui/*.c) $(SRC)/hal/buttons.c
SHARED = $(D)/report.c $(wildcard $(D)/core/*.c) $(wildcard $(D)/gfx/*.c) \
         $(addprefix $(D)/ui/,ui.c touch_input.c splash.c screensaver.c page_status.c page_display.c \
         page_touch.c page_keyboard.c page_sd.c page_adkey.c page_soak.c page_results.c)
# the simulated HAL of the diagnostic firmware, without its flash records
RENAME = $(foreach f,load save erase status_name slot_offset,-Dpersist_$(f)=diag_persist_$(f))

JOBS ?= $(shell sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
ALL = sim_main.c sim_link.c ../fakeradio.c $(DIAG)/tests/sim/sim_audit.c $(MAIN) $(SHARED)
# a file name may exist in both firmwares: the path goes into the object name
O ?= obj/$(MESHBOY_LANG)
BIN ?= ui_sim-$(MESHBOY_LANG)
OBJ = $(foreach f,$(ALL),$(O)/$(subst /,_,$(subst ../,,$(f:.c=.o))))
HDR = sim.h gif.h $(wildcard $(SRC)/*.h) $(wildcard $(SRC)/*/*.h) $(wildcard $(D)/*/*.h) $(wildcard include/*/*.h) \
      $(DIAG)/tests/sim/sim_audit.h

all:
	@$(MAKE) --no-print-directory -j$(JOBS) $(BIN)
	@$(MAKE) --no-print-directory run

define rule
$(O)/$(subst /,_,$(subst ../,,$(1:.c=.o))): $(1) $(HDR)
	@mkdir -p $(O)
	$(CC) $(CFLAGS) $(INC) -c $(1) -o $$@
endef
$(foreach f,$(ALL),$(eval $(call rule,$(f))))

$(O)/sim_hal.o: $(DIAG)/tests/sim/sim_hal.c $(HDR)
	@mkdir -p $(O)
	$(CC) $(CFLAGS) $(INC) $(RENAME) -c $< -o $@

$(BIN): $(OBJ) $(O)/sim_hal.o
	$(CC) $(CFLAGS) -o $@ $^ -lm

run: $(BIN)
	rm -rf $(OUT) && mkdir -p $(OUT)
	$(abspath $(BIN)) $(OUT)
	python3 -I $(DIAG)/tests/sim/ppm2png.py $(OUT)

# the same program with another main(), into docs/sim-screens/<language>
DOCS ?= ../../docs/sim-screens/$(MESHBOY_LANG)
docs: $(BIN)-docs
	mkdir -p $(DOCS)
	$(abspath $(BIN)-docs) $(DOCS)
	python3 -I $(DIAG)/tests/sim/ppm2png.py $(DOCS)

$(O)/docs_screens.o: docs_screens.c sim_main.c $(HDR)
	@mkdir -p $(O)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BIN)-docs: $(filter-out $(O)/sim_main.o,$(OBJ)) $(O)/docs_screens.o $(O)/sim_hal.o
	$(CC) $(CFLAGS) -o $@ $^ -lm

clean:
	rm -rf ui_sim ui_sim.dSYM ui_sim-* sim_hal.o obj out out-uk
.PHONY: all run docs clean
