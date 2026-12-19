.SUFFIXES:

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO")
endif

ROOTDIR     := $(CURDIR)
TOPDIR      ?= $(ROOTDIR)
include $(DEVKITPRO)/libnx/switch_rules

TARGET      := XPlayer
OUTDIR      := out
BUILD       := build

SOURCES     := $(shell find $(ROOTDIR)/source -type d 2>/dev/null)
DATA        :=
INCLUDES    := $(shell find $(ROOTDIR)/include -type d 2>/dev/null)
ROMFS       := romfs

APP_TITLE   := XPlayer
APP_AUTHOR  := keyn
APP_VERSION := 0.3
ICON        := $(ROOTDIR)/romfs/resources/icon.jpg

ARCH := -march=armv8-a -mtune=cortex-a57 -mtp=soft -fPIE -ftls-model=local-exec

LIBDIRS := $(PORTLIBS) $(LIBNX)

INCLUDE := $(foreach dir,$(INCLUDES),-I$(dir)) \
           -I$(ROOTDIR)/libs/libusbhsfs/include \
           $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
           -I$(ROOTDIR)/$(BUILD)

CFLAGS := -g -Wall -O2 -ffunction-sections $(ARCH) $(INCLUDE) -D__SWITCH__
CXXFLAGS := $(CFLAGS) -std=gnu++17
ASFLAGS := -g $(ARCH)

LDFLAGS := -specs=$(DEVKITPRO)/libnx/switch.specs \
           -g $(ARCH) \
           -Wl,--gc-sections \
           -Wl,-Map,$(notdir $(TARGET).map)

LIBS := -lusbhsfs -lntfs-3g -llwext4 \
        -lsmb2 -lmpv -lplacebo -larchive \
        -lass -lfribidi \
        -lavfilter -lpostproc -lavformat -lavcodec -lswscale -lswresample -lavutil -ldav1d \
        -lSDL2_ttf -lSDL2 -lfreetype -lpng -lharfbuzz \
        -lEGL -lGLESv2 -lglad -lglapi -ldrm_nouveau \
        -ljpeg -lzstd -lz -lbz2 -llzma -lm \
        -pthread -lnx

ifneq ($(BUILD),$(notdir $(CURDIR)))

$(info CURDIR=$(ROOTDIR))
$(info ICON=$(ICON))
$(info APP_ICON=$(ICON))

export OUTPUT := $(ROOTDIR)/$(OUTDIR)/$(TARGET)
export TOPDIR := $(ROOTDIR)

export VPATH := $(SOURCES) $(foreach dir,$(DATA),$(ROOTDIR)/$(dir))
export DEPSDIR := $(ROOTDIR)/$(BUILD)

CFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))

export OFILES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export INCLUDE
export LIBPATHS := -L$(ROOTDIR)/libs/libusbhsfs/lib \
                   $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

ifeq ($(strip $(CPPFILES)),)
export LD := $(CC)
else
export LD := $(CXX)
endif

export BUILD_EXEFS_SRC := $(TOPDIR)/exefs_src

export APP_ICON := $(ICON)
export NROFLAGS += --icon=$(APP_ICON)
export NROFLAGS += --nacp=$(ROOTDIR)/$(OUTDIR)/$(TARGET).nacp

ifneq ($(ROMFS),)
export NROFLAGS += --romfsdir=$(ROOTDIR)/$(ROMFS)
endif

.PHONY: all clean $(BUILD)

all: $(BUILD)

$(BUILD):
	@mkdir -p $(BUILD) $(OUTDIR)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(ROOTDIR)/Makefile CFLAGS="$(CFLAGS)" CXXFLAGS="$(CXXFLAGS)"

clean:
	@rm -rf $(BUILD) $(OUTDIR) $(TARGET).elf $(TARGET).map $(TARGET).nro $(TARGET).nso $(TARGET).nacp

else

DEPENDS := $(OFILES:.o=.d)

.PHONY: all

all: $(OUTPUT).nro

$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp

$(OUTPUT).elf: $(OFILES)
	@echo linking $(notdir $@)
	@$(LD) $(LDFLAGS) $(LIBPATHS) $(OFILES) -Wl,--start-group $(LIBS) -Wl,--end-group -o $@

-include $(DEPENDS)

endif