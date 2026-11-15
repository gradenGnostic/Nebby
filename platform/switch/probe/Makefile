# Standalone diagnostic, following the libnx recursive switch_rules convention.
.SUFFIXES:
.DEFAULT_GOAL := all
ifeq ($(strip $(DEVKITPRO)),)
$(error Set DEVKITPRO to the devkitPro installation)
endif
ifeq ($(strip $(DEVKITA64)),)
$(error Set DEVKITA64 to the devkitA64 installation)
endif
TOPDIR ?= $(CURDIR)
include $(DEVKITPRO)/libnx/switch_rules

TARGET := nebby_switch_probe
BUILD := build
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS := -g -O2 -Wall -Wextra -std=gnu11 -ffunction-sections $(ARCH) $(INCLUDE) -D__SWITCH__
ASFLAGS := -g $(ARCH)
LDFLAGS = -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS := -ldeko3dd -lnx
LIBDIRS := $(PORTLIBS) $(LIBNX)
UAM ?= $(DEVKITPRO)/tools/bin/uam
export APP_TITLE := Nebby Switch Diagnostic
export APP_AUTHOR := Nebby contributors
export APP_VERSION := 0.1.0

ifneq ($(BUILD),$(notdir $(CURDIR)))
export TOPDIR := $(CURDIR)
export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH := $(CURDIR)/source
export DEPSDIR := $(CURDIR)/$(BUILD)
export LD := $(CC)
export OFILES := main.o
export INCLUDE := $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export ROMFS_DEPS := $(CURDIR)/romfs/shaders/triangle_vsh.dksh $(CURDIR)/romfs/shaders/color_fsh.dksh
export NROFLAGS := --nacp=$(OUTPUT).nacp --romfsdir=$(CURDIR)/romfs

.PHONY: all clean
all: $(ROMFS_DEPS)
	@mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(TOPDIR)/Makefile CURDIR=$(TOPDIR)/$(BUILD)

$(CURDIR)/romfs/shaders/%_vsh.dksh: source/%_vsh.glsl
	@mkdir -p "$(@D)"
	"$(UAM)" -s vert -o "$@" "$<"

$(CURDIR)/romfs/shaders/%_fsh.dksh: source/%_fsh.glsl
	@mkdir -p "$(@D)"
	"$(UAM)" -s frag -o "$@" "$<"

clean:
	rm -rf $(BUILD) romfs/shaders $(TARGET).nro $(TARGET).nacp $(TARGET).elf $(TARGET).map
else
.PHONY: all
all: $(OUTPUT).nro
$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp $(ROMFS_DEPS)
$(OUTPUT).elf: $(OFILES)
-include $(OFILES:.o=.d)
endif
