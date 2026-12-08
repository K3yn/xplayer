.SUFFIXES:

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITPRO)/libnx/switch_rules

$(info CURDIR=$(CURDIR))
$(info ICON=$(ICON))
$(info APP_ICON=$(APP_ICON))
TARGET      := aXPlayer
OUTDIR      := out
BUILD       := build
SOURCES     := source
DATA        :=
INCLUDES    := include
ROMFS       := romfs

APP_TITLE   := aXPlayer
APP_AUTHOR  := keyn
APP_VERSION := 0.1
ICON        := $(CURDIR)/romfs/resources/icon.jpg

ARCH := -march=armv8-a -mtune=cortex-a57 -mtp=soft -fPIE -ftls-model=local-exec

CFLAGS := -g -Wall -O2 -ffunction-sections $(ARCH)
CFLAGS += $(INCLUDE) -D__SWITCH__

CXXFLAGS := $(CFLAGS) -std=gnu++17
ASFLAGS := -g $(ARCH)

LDFLAGS := -specs=$(DEVKITPRO)/libnx/switch.specs \
           -g $(ARCH) \
           -Wl,-Map,$(notdir $(TARGET).map)

LIBS	:=	-lmpv -lplacebo -larchive \
		-lass -lfribidi \
		-lavfilter -lpostproc -lavformat -lavcodec -lswscale -lswresample -lavutil -ldav1d \
		-lSDL2_ttf -lSDL2 -lfreetype -lpng -lharfbuzz \
		-lEGL -lGLESv2 -lglad -lglapi -ldrm_nouveau \
		-ljpeg -lzstd -lz -lbz2 -llzma -lm \
		-pthread -lnx

LIBDIRS := $(PORTLIBS) $(LIBNX)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT := $(CURDIR)/$(OUTDIR)/$(TARGET)
export TOPDIR := $(CURDIR)

export VPATH := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                $(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR := $(CURDIR)/$(BUILD)

CFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))

export OFILES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export INCLUDE := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                  $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                  -I$(CURDIR)/$(BUILD)

export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

ifeq ($(strip $(CPPFILES)),)
export LD := $(CC)
else
export LD := $(CXX)
endif

export BUILD_EXEFS_SRC := $(TOPDIR)/exefs_src

export APP_ICON := $(ICON)
export NROFLAGS += --icon=$(APP_ICON)
export NROFLAGS += --nacp=$(CURDIR)/$(OUTDIR)/$(TARGET).nacp

ifneq ($(ROMFS),)
export NROFLAGS += --romfsdir=$(CURDIR)/$(ROMFS)
endif

.PHONY: all clean $(BUILD)

all: $(BUILD)

$(BUILD):
	@mkdir -p $(BUILD) $(OUTDIR)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@rm -rf $(BUILD) $(OUTDIR) $(TARGET).elf $(TARGET).map $(TARGET).nro $(TARGET).nso $(TARGET).nacp

else

DEPENDS := $(OFILES:.o=.d)

.PHONY: all

all: $(OUTPUT).nro

$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp

$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif