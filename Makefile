# Meshboy - tools, downloadable libraries and everyday commands.
#
# This file is the single list of everything the project downloads. None of it
# is committed: libraries go to deps/ (git-ignored) or next to the code that
# needs them, pinned by commit or SHA-256.
#
#   make help          list the targets
#   make tools         install the required host tools (macOS, Homebrew)
#   make deps          download the pinned libraries
#   make main          build the main firmware: chat, games, settings (UF2)
#   make test-main     its tests on the computer, no board needed
#   make screens       its screenshots and animations for the documentation
#   make radio-setup   prepare a ThinkNode M2 for the CrowPanel, once per radio
#   make firmware      build the diagnostic firmware (UF2)
#   make test          its unit tests + UI simulation, no board needed
#
# On-screen language: English by default. MESHBOY_LANG=uk builds the Ukrainian
# screens, for example  MESHBOY_LANG=uk make main  (or make main MESHBOY_LANG=uk).
#
# Works with the GNU Make 3.81 that ships with macOS.

.DEFAULT_GOAL := help
SHELL := /bin/bash

ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
DEPS := $(ROOT)/deps
FW   := $(ROOT)/firmware/crowpanel_diag
BUILD := $(FW)/build
UF2  := $(BUILD)/meshboy_diag.uf2
MAIN := $(ROOT)/firmware/main
MAIN_BUILD := $(MAIN)/build
MAIN_UF2 := $(MAIN_BUILD)/meshboy.uf2
JOBS ?= $(shell sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
LANGS := en uk
MESHBOY_LANG ?= en
ifeq ($(filter $(MESHBOY_LANG),$(LANGS)),)
$(error MESHBOY_LANG=$(MESHBOY_LANG): use one of: $(LANGS))
endif

# =============================================================================
# 1. Host tools
#
# Required to build and test:
#   git, curl, make, C compiler   Xcode Command Line Tools (xcode-select --install)
#   cmake                         3.13 or newer, tested with 4.5.1
#   Arm GNU Toolchain             15.3.Rel2 (arm-none-eabi-gcc 15.3.1). Another
#                                 version works too, but gives a different UF2.
#   python3                       used by the Pico SDK and the tests, tested with 3.15
#
# Optional:
#   ImageMagick 7                 only to change the mascot images (make art-svg, art-png)
#   pipx + meshtastic             Meshtastic command line, to set up the ThinkNode M2
#
# picotool 2.3.1 is needed as well; the Pico SDK downloads and builds it during
# "make firmware" (kept in deps/picotool) unless picotool 2.3.x is installed.
# =============================================================================
BREW_FORMULAE          := cmake python
BREW_CASKS             := gcc-arm-embedded
BREW_FORMULAE_OPTIONAL := imagemagick pipx
PIPX_OPTIONAL          := meshtastic
ARM_GCC_VERSION        := 15.3.1

# =============================================================================
# 2. Libraries
#
# Raspberry Pi Pico SDK, BSD-3-Clause. Only the TinyUSB submodule (MIT) is used.
# An existing copy is used when PICO_SDK_PATH is set or ../pico-sdk exists.
# =============================================================================
PICO_SDK_URL     := https://github.com/raspberrypi/pico-sdk.git
PICO_SDK_VERSION := 2.3.1
PICO_SDK_COMMIT  := 079c6f39023649b154152db30f1d781e884879bc
PICO_SDK_PATH ?= $(abspath $(firstword \
    $(patsubst %/pico_sdk_init.cmake,%,$(wildcard $(DEPS)/pico-sdk/pico_sdk_init.cmake $(ROOT)/../pico-sdk/pico_sdk_init.cmake)) \
    $(DEPS)/pico-sdk))

# FatFs R0.15 by ChaN (BSD-style licence), in the edition shipped with
# arduino-pico 6.4.0. The project's own configuration, ffconf.h, is committed.
FATFS_COMMIT := 4a79653be0417bdd74d483db3bf03118fc3c4107
FATFS_URL    := https://raw.githubusercontent.com/earlephilhower/arduino-pico/$(FATFS_COMMIT)/libraries/FatFS/src
FATFS_DIR    := $(FW)/third_party/fatfs
FATFS_FILES  := ff.cpp ff.h ffunicode.cpp diskio.h
FATFS_SHA256_ff.cpp        := b34adbfafb78eefdb8ebf63f1b8a1bcf59079b459df38d07580511285685430b
FATFS_SHA256_ff.h          := 4858149b7ef2d0953f8bf0eaa8b711a7a3336dc57e47c4f4c7c4904ceff6bd46
FATFS_SHA256_ffunicode.cpp := 6396bfb51d4d19b81f6a8d0284a814d5f3ddbf421fd7e6228539ae90a5401ab8
FATFS_SHA256_diskio.h      := 5789bd2d97b3be923f2482ec5b0314a229f74070f17b5e8a26b2e6269f197241

# CrowPanel vendor repository: schematic, datasheets, demo code (about 330 MB).
# Optional. Needed only as a reference and to regenerate the font (make font).
VENDOR_URL    := https://github.com/Elecrow-RD/CrowPanel-Pico-Display-3.5-inch-480320.git
VENDOR_COMMIT := d6c529b6b0ca12a16d2b7ee520c59cf6d689e1c8
VENDOR_PATH ?= $(abspath $(firstword \
    $(wildcard $(DEPS)/crowpanel-vendor $(ROOT)/../CrowPanel-Pico-Display-3.5-inch-480320) \
    $(DEPS)/crowpanel-vendor))
UNIFONT_H := $(VENDOR_PATH)/example/Arduino/LibrariesPico3.5/GFX_Library_for_Arduino/src/font/u8g2_font_unifont_h_utf8.h

.PHONY: help tools tools-optional check-tools deps sdk fatfs vendor \
        firmware flash test test-unit test-sim art art-svg art-png font clean distclean \
        main flash-main test-main test-main-unit test-main-bridge test-main-sim \
        radio-setup radio-backup check-port test-lang

help: ## Show this list
	@awk -F ':.*## ' '/^[a-z-]+:.*## /{printf "  make %-15s %s\n", $$1, $$2}' $(firstword $(MAKEFILE_LIST))

# ----------------------------------------------------------------- host tools
tools: ## Install the required host tools with Homebrew
	@command -v brew >/dev/null || { echo "Homebrew not found: see https://brew.sh, or install the tools listed in this Makefile by hand."; exit 1; }
	brew install $(BREW_FORMULAE)
	brew install --cask $(BREW_CASKS)

tools-optional: ## Install ImageMagick, pipx and the Meshtastic CLI
	@command -v brew >/dev/null || { echo "Homebrew not found: see https://brew.sh"; exit 1; }
	brew install $(BREW_FORMULAE_OPTIONAL)
	pipx install $(PIPX_OPTIONAL)

check-tools: ## Show which tools are installed
	@missing=0; \
	for t in git curl cc cmake python3 arm-none-eabi-gcc; do \
	  if command -v $$t >/dev/null; then printf "  ok       %-18s %s\n" $$t "$$($$t --version 2>&1 | head -1)"; \
	  else printf "  MISSING  %s\n" $$t; missing=1; fi; done; \
	for t in magick pipx meshtastic; do \
	  if command -v $$t >/dev/null; then printf "  ok       %-18s (optional)\n" $$t; \
	  else printf "  -        %-18s (optional, not installed)\n" $$t; fi; done; \
	v=$$(arm-none-eabi-gcc -dumpfullversion 2>/dev/null); \
	if [ -n "$$v" ] && [ "$$v" != "$(ARM_GCC_VERSION)" ]; then \
	  echo "  note: arm-none-eabi-gcc is $$v, releases are built with $(ARM_GCC_VERSION): the UF2 checksum will differ"; fi; \
	if [ $$missing = 1 ]; then echo "Run: make tools"; exit 1; fi

# ------------------------------------------------------------------ libraries
deps: sdk fatfs ## Download the libraries needed for the build

sdk: ## Download the Pico SDK (or check the copy already present)
	@set -e; \
	if [ ! -f "$(PICO_SDK_PATH)/pico_sdk_init.cmake" ]; then \
	  echo "Downloading pico-sdk $(PICO_SDK_VERSION) to $(PICO_SDK_PATH)"; \
	  git -c advice.detachedHead=false clone --quiet --depth 1 --branch $(PICO_SDK_VERSION) $(PICO_SDK_URL) "$(PICO_SDK_PATH)"; \
	fi; \
	if [ ! -f "$(PICO_SDK_PATH)/lib/tinyusb/src/tusb.h" ]; then \
	  git -C "$(PICO_SDK_PATH)" submodule --quiet update --init --depth 1 lib/tinyusb; \
	fi; \
	have=$$(git -C "$(PICO_SDK_PATH)" rev-parse HEAD 2>/dev/null || echo unknown); \
	if [ "$$have" = "$(PICO_SDK_COMMIT)" ]; then echo "pico-sdk $(PICO_SDK_VERSION) ok: $(PICO_SDK_PATH)"; \
	else echo "warning: pico-sdk in $(PICO_SDK_PATH) is $$have, expected $(PICO_SDK_COMMIT) ($(PICO_SDK_VERSION))"; fi

fatfs: $(addprefix $(FATFS_DIR)/,$(FATFS_FILES)) ## Download the FatFs sources
	@cd "$(FATFS_DIR)" && printf '%s  %s\n' $(foreach f,$(FATFS_FILES),$(FATFS_SHA256_$(f)) $(f)) | shasum -a 256 -c --quiet - \
	  && echo "FatFs R0.15 ok: $(FATFS_DIR)"

$(addprefix $(FATFS_DIR)/,$(FATFS_FILES)):
	@echo "Downloading FatFs $(@F)"
	@curl -fsSL --retry 3 -o "$@.part" "$(FATFS_URL)/$(@F)"
	@echo "$(FATFS_SHA256_$(@F))  $@.part" | shasum -a 256 -c --quiet - || { rm -f "$@.part"; echo "checksum mismatch: $(@F)"; exit 1; }
	@mv "$@.part" "$@"

vendor: ## Download the CrowPanel vendor repository (optional, large)
	@set -e; \
	if [ ! -d "$(VENDOR_PATH)/.git" ]; then \
	  echo "Downloading the CrowPanel vendor repository to $(VENDOR_PATH)"; \
	  git init --quiet "$(VENDOR_PATH)"; \
	  git -C "$(VENDOR_PATH)" fetch --quiet --depth 1 $(VENDOR_URL) $(VENDOR_COMMIT); \
	  git -C "$(VENDOR_PATH)" -c advice.detachedHead=false checkout --quiet FETCH_HEAD; \
	fi; \
	echo "vendor files: $(VENDOR_PATH) @ $$(git -C "$(VENDOR_PATH)" rev-parse --short HEAD)"

# -------------------------------------------------------------- main firmware
main: deps ## Build the main firmware (MESHBOY_LANG=uk: Ukrainian screens)
	cmake -S "$(MAIN)" -B "$(MAIN_BUILD)" -DCMAKE_BUILD_TYPE=Release -DMESHBOY_LANG=$(MESHBOY_LANG) \
	  -DPICO_SDK_PATH="$(PICO_SDK_PATH)" -DPICOTOOL_FETCH_FROM_GIT_PATH="$(DEPS)/picotool"
	cmake --build "$(MAIN_BUILD)" -j$(JOBS)
	@grep 'BUILD_ID\|BUILD_LANG' "$(MAIN_BUILD)/generated/build_info.h"; cat "$(MAIN_UF2).sha256"

flash-main: ## Copy the main firmware to a CrowPanel in BOOTSEL mode (macOS)
	@[ -f "$(MAIN_UF2)" ] || { echo "No firmware yet. Run: make main"; exit 1; }
	@[ -d /Volumes/RPI-RP2 ] || { echo "Drive RPI-RP2 not found. Hold BOOT while plugging in USB-C port J14."; exit 1; }
	cp "$(MAIN_UF2)" /Volumes/RPI-RP2/

test-main: ## Tests of the main firmware: logic, official protobufs, UI simulation
	@$(MAKE) --no-print-directory -j3 test-main-unit test-main-bridge test-main-sim test-lang

test-main-unit:
	$(MAKE) -C "$(MAIN)/tests"
test-main-bridge:
	$(MAKE) -C "$(MAIN)/tests/bridge"
test-main-sim:
	$(foreach l,$(LANGS),$(MAKE) -C "$(MAIN)/tests/sim" MESHBOY_LANG=$(l) &&) true

screens: ## Screenshots and animations of the main firmware, for the documentation
	$(foreach l,$(LANGS),$(MAKE) -C "$(MAIN)/tests/sim" docs MESHBOY_LANG=$(l) &&) true

# ------------------------------------------------------------- ThinkNode M2
# The radio's serial module is off from the factory, so this one step needs the
# radio's own USB port. Everything else is set from the CrowPanel over the UART.
PORT ?=
check-port:
	@command -v meshtastic >/dev/null || { echo "The meshtastic command is missing. Run: make tools-optional"; exit 1; }
	@[ -n "$(PORT)" ] || { echo "Say which port the ThinkNode is on, for example:"; \
	  echo "  make radio-setup PORT=/dev/cu.wchusbserial120"; \
	  echo "Ports now:"; ls /dev/cu.* | grep -v -i bluetooth; exit 1; }

radio-backup: check-port ## Save the settings of a ThinkNode to backup/ (contains keys)
	@mkdir -p "$(ROOT)/backup"
	meshtastic --port "$(PORT)" --export-config "$(ROOT)/backup/radio-$$(date +%Y%m%d-%H%M%S).yaml"

radio-setup: check-port ## Switch on the UART of a ThinkNode, PORT=/dev/cu...
	meshtastic --port "$(PORT)" --set serial.enabled true --set serial.mode PROTO \
	  --set serial.rxd 18 --set serial.txd 8 --set serial.baud BAUD_115200 \
	  --set serial.override_console_serial_port false
	@echo "The radio restarts now. Close every other program that uses it (also the phone"
	@echo "app): it would take the messages meant for Meshboy."

# ------------------------------------------------------------ build and flash
firmware: deps ## Build the diagnostic firmware (MESHBOY_LANG=uk: Ukrainian screens)
	cmake -S "$(FW)" -B "$(BUILD)" -DCMAKE_BUILD_TYPE=Release -DMESHBOY_LANG=$(MESHBOY_LANG) \
	  -DPICO_SDK_PATH="$(PICO_SDK_PATH)" -DPICOTOOL_FETCH_FROM_GIT_PATH="$(DEPS)/picotool"
	cmake --build "$(BUILD)" -j$(JOBS)
	@grep 'BUILD_ID\|BUILD_LANG' "$(BUILD)/generated/build_info.h"; cat "$(UF2).sha256"

flash: ## Copy the UF2 to a CrowPanel in BOOTSEL mode (macOS)
	@[ -f "$(UF2)" ] || { echo "No firmware yet. Run: make firmware"; exit 1; }
	@[ -d /Volumes/RPI-RP2 ] || { echo "Drive RPI-RP2 not found. Hold BOOT while plugging in USB-C port J14."; exit 1; }
	cp "$(UF2)" /Volumes/RPI-RP2/

# ---------------------------------------------------------------------- tests
test: test-unit test-sim test-lang ## Run all tests on the computer

test-unit: ## Unit tests of the hardware-independent code
	$(MAKE) -C "$(FW)/tests"

test-sim: ## UI simulation in every language, screenshots in tests/sim/out*
	$(foreach l,$(LANGS),$(MAKE) -C "$(FW)/tests/sim" MESHBOY_LANG=$(l) &&) true

test-lang: ## Check the on-screen text tables of both firmwares
	python3 -I "$(FW)/tools/check_lang.py"

# ----------------------------------------------- generated sources (committed)
# The mascot can come from an SVG or from a PNG. Both commands write the same two
# C files, so the last one used wins. File names are relative to $(FW).
# Use your own picture, for example:
#   make art-svg ART_SVG=assets/new.svg SPLASH_SIZE=184x162 SAVER_SIZE=128x112
# All options are explained in firmware/crowpanel_diag/assets/README.md.
ART_SVG ?= assets/mascot_kozak.svg
ART_PNG ?= assets/mascot_kozak.png
SPLASH_SIZE ?= 184x191
SAVER_SIZE  ?= 128x133
# Left out of the SVG, if present: its stripes are too fine for the display.
ART_HIDE ?= $(shell cd "$(FW)" && grep -qs 'id="crt-scanline-texture"' "$(ART_SVG)" && echo crt-scanline-texture)
ART_SVG_FLAGS ?= --trim 8
ART_PNG_FLAGS ?= --trim 8 --channel g --auto-level

# $(call gen_art,source,flags)
define gen_art
	cd "$(FW)" && python3 tools/gen_image.py "$(1)" --name mascot_splash --size $(SPLASH_SIZE) $(2) --preview docs/sim-screens/mascot_splash.png
	cd "$(FW)" && python3 tools/gen_image.py "$(1)" --name mascot_saver --size $(SAVER_SIZE) $(2) --preview docs/sim-screens/mascot_saver.png
endef

art: art-svg ## Same as art-svg, the source the firmware uses

art-svg: ## Make the mascot images from the SVG (needs ImageMagick 7)
	$(call gen_art,$(ART_SVG),$(ART_SVG_FLAGS) $(addprefix --hide ,$(ART_HIDE)))

art-png: ## Make the mascot images from the PNG (needs ImageMagick 7)
	$(call gen_art,$(ART_PNG),$(ART_PNG_FLAGS))

font: vendor ## Regenerate the font subset (needs the vendor repository)
	cd "$(FW)" && python3 -I tools/gen_font.py "$(UNIFONT_H)" src/gfx/font_unifont.c

# -------------------------------------------------------------------- cleanup
clean: ## Remove build and test output
	rm -rf "$(BUILD)"
	$(MAKE) -C "$(FW)/tests" clean
	$(MAKE) -C "$(FW)/tests/sim" clean

distclean: clean ## Also remove everything that was downloaded
	rm -rf "$(DEPS)"
	rm -f $(foreach f,$(FATFS_FILES),"$(FATFS_DIR)/$(f)")
