TARGET := grand-theft-fire-truck
BUILD_DIR := build
N64_INST ?= /opt/n64
ARES ?= /Applications/ares.app

# Source files
sources := src/main.c 

.PHONY: all run clean

all: $(TARGET).z64

include $(N64_INST)/include/n64.mk
include $(N64_INST)/include/t3d.mk

$(BUILD_DIR)/$(TARGET).elf: $(sources:%.c=$(BUILD_DIR)/%.o)

-include $(wildcard $(BUILD_DIR)/*.d $(BUILD_DIR)/src/*.d)

N64_CFLAGS += -std=gnu2x -Wextra
N64_ROM_TITLE := "grand-theft-fire-truck"
N64_ROM_EXPANSIONPAK := unused
N64_ROM_SAVETYPE := eeprom4k

run: $(TARGET).z64
	open -a "$(ARES)" --args "$(abspath $<)"

clean:
	rm -rf $(BUILD_DIR) filesystem $(TARGET).z64
