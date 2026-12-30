TARGET := grand-theft-fire-truck
BUILD_DIR := build
N64_INST ?= /opt/n64
ARES ?= /Applications/ares.app
SC64DEPLOYER ?= sc64deployer
TV ?= pal


sources     := $(wildcard src/*.c)
assets_glb  := $(filter-out assets/ground.glb,$(wildcard assets/*.glb))
assets_png  := $(shell find assets -name '*.png')
assets_conv := $(assets_glb:assets/%.glb=filesystem/%.t3dm) \
               $(assets_png:assets/%.png=filesystem/%.sprite)

sprite_formats = i4 i8 ia4 ia8 ia16 ci4 ci8 rgba16 rgba32

.PHONY: all run clean deploy debug
all: $(TARGET).z64

$(foreach f,$(sprite_formats),$(eval filesystem/%_$(f).sprite: MKSPRITE_FLAGS = --format $(shell echo $(f) | tr a-z A-Z)))

filesystem/%.sprite: assets/%.png
	@mkdir -p $(dir $@)
	$(N64_MKSPRITE) $(MKSPRITE_FLAGS) -o $(dir $@) "$<"

filesystem/%.t3dm: assets/%.glb
	@mkdir -p $(dir $@)
	$(T3D_GLTF_TO_3D) "$<" $@
	$(N64_BINDIR)/mkasset -c 1 -w 256 -o $(dir $@) $@

$(BUILD_DIR)/$(TARGET).dfs: $(assets_conv) # Get all the stuff from assets/
$(BUILD_DIR)/$(TARGET).elf: $(sources:%.c=$(BUILD_DIR)/%.o)
$(TARGET).z64: $(BUILD_DIR)/$(TARGET).dfs
-include $(wildcard $(BUILD_DIR)/src/*.d)

$(BUILD_DIR)/waypoints.h: assets/city.glb tools/gen_waypoints_h.py
	@mkdir -p $(dir $@)
	python3 tools/gen_waypoints_h.py $< $@

$(BUILD_DIR)/src/car.o: $(BUILD_DIR)/waypoints.h
$(BUILD_DIR)/src/firetruck.o: $(BUILD_DIR)/waypoints.h
$(BUILD_DIR)/src/roadblock.o: $(BUILD_DIR)/waypoints.h
$(BUILD_DIR)/src/hydropump.o: $(BUILD_DIR)/waypoints.h
$(BUILD_DIR)/src/fire.o: $(BUILD_DIR)/waypoints.h

include $(N64_INST)/include/n64.mk
include $(N64_INST)/include/t3d.mk

$(BUILD_DIR)/$(TARGET).elf: $(sources:%.c=$(BUILD_DIR)/%.o)

N64_CFLAGS += -std=gnu2x -Wextra -Werror -Isrc -I$(BUILD_DIR)
N64_ROM_TITLE := "GTFiretruck"
N64_ROM_EXPANSIONPAK := unused
N64_ROM_SAVETYPE := eeprom4k

run: $(TARGET).z64
	open -a "$(ARES)" --args "$(abspath $<)"

clean:
	rm -rf $(BUILD_DIR) filesystem $(TARGET).z64
	rm -f src/waypoints.h

deploy: $(TARGET).z64
	@if $(SC64DEPLOYER) info >/dev/null 2>&1; then \
		$(SC64DEPLOYER) upload $(if $(TV),--tv $(TV)) $<; \
	else \
		echo "    [DEPLOY] no SC64 found, skipped"; \
	fi

debug: deploy
	$(SC64DEPLOYER) debug