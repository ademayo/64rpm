# SPDX-License-Identifier: MIT
BUILD_DIR = build
ROMNAME = rpm64

N64_ROM_SAVETYPE = eeprom4k

include $(N64_INST)/include/n64.mk

PROJECT ?= ../examples/test-release

HIRES ?= 0
-include generated/build.mk

AUTOPLAY ?= 0
START_MODE ?= -1
FONT_SIZE = $(if $(filter 1,$(HIRES)),32,16)
BUILD_FLAGS := $(BUILD_DIR)/.hires-$(HIRES)

CFLAGS += -Isrc -Iinclude -DRPM64_AUTOPLAY=$(AUTOPLAY) -DRPM64_START_MODE=$(START_MODE) -DRPM64_HIRES=$(HIRES)

C_FILES := $(shell find src -name '*.c')
OBJS := $(addprefix $(BUILD_DIR)/,$(C_FILES:.c=.o))

# Written by tools/pack.py during the prep step below.
-include generated/assets.mk
-include generated/extras.mk

EXTRA_DSOS ?=
EXTRA_FILES ?=

.DEFAULT_GOAL := all

all:
	@if [ -f "$(PROJECT)/generate.py" ]; then python3 $(PROJECT)/generate.py; fi
	python3 ../tools/pack.py $(PROJECT) .
	$(MAKE) rom

rom: $(ROMNAME).z64
.PHONY: all rom

$(BUILD_FLAGS):
	@mkdir -p $(BUILD_DIR)
	@rm -f $(BUILD_DIR)/.hires-*
	@touch $@
$(OBJS): $(BUILD_FLAGS)

$(BUILD_DIR)/$(ROMNAME).elf: $(OBJS) $(GEN_SRC)
$(BUILD_DIR)/$(ROMNAME).dfs: $(FS_FILES) filesystem/font.font64 $(EXTRA_DSOS) $(EXTRA_FILES)

ifneq ($(strip $(EXTRA_DSOS)),)
$(BUILD_DIR)/$(ROMNAME).externs: $(EXTRA_DSOS)
$(BUILD_DIR)/$(ROMNAME).elf: $(BUILD_DIR)/$(ROMNAME).externs
$(BUILD_DIR)/$(ROMNAME).msym: $(BUILD_DIR)/$(ROMNAME).elf $(BUILD_DIR)/$(ROMNAME).externs
$(ROMNAME).z64: $(BUILD_DIR)/$(ROMNAME).msym
endif

$(ROMNAME).z64: N64_ROM_TITLE = "64RPM"
$(ROMNAME).z64: $(BUILD_DIR)/$(ROMNAME).dfs

# Mono 48 kHz Opus is the default: it keeps the cartridge and CPU budget in
# headroom. Remove --wav-mono for stereo releases.
filesystem/%.wav64: assets/%.wav
	@mkdir -p $(dir $@)
	@echo "    [AUDIO] $@"
	@$(N64_AUDIOCONV) --wav-compress 3 --wav-mono --wav-resample 48000 -o filesystem $<

filesystem/%.sprite: assets/%.png
	@mkdir -p $(dir $@)
	@echo "    [SPRITE] $@"
	@$(N64_MKSPRITE) -o filesystem $<

filesystem/%.font64: assets/%.ttf $(BUILD_FLAGS)
	@mkdir -p $(dir $@)
	@echo "    [FONT] $@ (size $(FONT_SIZE))"
	@$(N64_MKFONT) --size $(FONT_SIZE) -o filesystem $<

filesystem/vis/%.vis: assets/vis/%.vis
	@mkdir -p $(dir $@)
	@cp $< $@

clean:
	rm -rf $(BUILD_DIR) $(ROMNAME).z64 filesystem generated extras
	rm -rf assets/cover.png assets/track*.wav assets/track*.png assets/vis assets/extras

-include $(wildcard $(BUILD_DIR)/*.d)
.PHONY: clean
