# HOME Menu forwarder: a small CIA that starts sdmc:/3ds/emerald3ds/Emerald3DS.3dsx
# through Luma3DS's hb:ldr, so updates only replace the 3DSX.
#
#   make -C 3ds_port/forwarder                 -> dist/Emerald3DS-Forwarder.cia
#   make -C 3ds_port/forwarder GAME=firered    -> dist/FireRed3DS-Forwarder.cia
#   make -C 3ds_port/forwarder GAME=leafgreen  -> dist/LeafGreen3DS-Forwarder.cia
#
# FireRed and LeafGreen start sdmc:/3ds/firered3ds.3dsx and
# sdmc:/3ds/leafgreen3ds.3dsx (where 3dslink and the Homebrew Launcher keep
# them), each its own title with its own icon and banner
# (assets/artwork/frlg, from scripts/gen_frlg_artwork.py).
#
# Needs devkitARM + libctru, makerom and bannertool (on PATH, in ../tools-bin,
# or given as MAKEROM= / BANNERTOOL=).
.SUFFIXES:
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CTRULIB := $(DEVKITPRO)/libctru
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := $(ARCH) -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -D__3DS__ -I$(CTRULIB)/include
LDFLAGS := $(ARCH) -specs=3dsx.specs -Wl,--gc-sections -L$(CTRULIB)/lib
LIBS := -lctru -lm

TOOLS_BIN := $(abspath ../tools-bin)
EXE := $(if $(filter Windows_NT,$(OS)),.exe,)
MAKEROM ?= $(firstword $(wildcard $(TOOLS_BIN)/makerom$(EXE)) makerom)
BANNERTOOL ?= $(firstword $(wildcard $(TOOLS_BIN)/bannertool$(EXE)) bannertool)

GAME ?= emerald
ifeq ($(GAME),firered)
ART := ../assets/artwork/frlg
ICON := $(ART)/icon_firered.png
BANNER := $(ART)/banner_firered.png
APP_TITLE := FireRed 3DS
APP_FILE := FireRed3DS
APP_AUTHOR := FRLG 3DS contributors
RSF_TITLE := FireRed3DS
RSF_CODE := CTR-H-FR3D
RSF_ID := 0xF3D52
TARGET_PATH := /3ds/firered3ds.3dsx
else ifeq ($(GAME),leafgreen)
ART := ../assets/artwork/frlg
ICON := $(ART)/icon_leafgreen.png
BANNER := $(ART)/banner_leafgreen.png
APP_TITLE := LeafGreen 3DS
APP_FILE := LeafGreen3DS
APP_AUTHOR := FRLG 3DS contributors
RSF_TITLE := LeafGreen3DS
RSF_CODE := CTR-H-LG3D
RSF_ID := 0xF3D53
TARGET_PATH := /3ds/leafgreen3ds.3dsx
else
ART := ../assets/artwork
ICON := $(ART)/icon.png
BANNER := $(ART)/banner.png
APP_TITLE := Emerald 3DS
APP_FILE := Emerald3DS
APP_AUTHOR := Zallax
RSF_TITLE := Emerald3DS
RSF_CODE := CTR-H-EM3D
RSF_ID := 0xE3D52
TARGET_PATH :=
endif
APP_SHORT := $(APP_TITLE)
SOUND := ../assets/artwork/banner-sound.wav
# The title id is the UniqueId's: 00040000 0<id>00.
CFLAGS += $(if $(TARGET_PATH),-DTARGET_SD_PATH='"$(TARGET_PATH)"' -DFORWARDER_TID=0x000400000$(patsubst 0x%,%,$(RSF_ID))00ULL)
# Shown by FBI and the HOME Menu; bump with the forwarder, not with the game.
APP_VERSION ?= 1.1.0
CIA := dist/$(APP_FILE)-Forwarder.cia
B := build/$(GAME)

all: $(CIA)

$(B)/forwarder.elf: source/main.c Makefile
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(LDFLAGS) $< $(LIBS) -o $@

$(B)/banner.bnr: $(BANNER) $(SOUND)
	@mkdir -p $(B)
	$(BANNERTOOL) makebanner -i $(BANNER) -a $(SOUND) -o $@

$(B)/icon.smdh: $(ICON) Makefile
	@mkdir -p $(B)
	$(BANNERTOOL) makesmdh -s "$(APP_SHORT)" -l "$(APP_TITLE)" -p "$(APP_AUTHOR)" -i $(ICON) -o $@

$(B)/forwarder.rsf: forwarder.rsf Makefile
	@mkdir -p $(B)
	sed -e 's/"Emerald3DS"/"$(RSF_TITLE)"/' -e 's/CTR-H-EM3D/$(RSF_CODE)/' -e 's/0xE3D52/$(RSF_ID)/' $< > $@

$(CIA): $(B)/forwarder.elf $(B)/banner.bnr $(B)/icon.smdh $(B)/forwarder.rsf
	@mkdir -p dist
	$(MAKEROM) -f cia -o $@ -target t -exefslogo -rsf $(B)/forwarder.rsf -elf $(B)/forwarder.elf \
		-banner $(B)/banner.bnr -icon $(B)/icon.smdh \
		-major $(word 1,$(subst ., ,$(APP_VERSION))) -minor $(word 2,$(subst ., ,$(APP_VERSION))) \
		-micro $(word 3,$(subst ., ,$(APP_VERSION)))

clean:
	rm -rf build dist

.PHONY: all clean
