# FireRed / LeafGreen on the 3DS: the pokefirered tree (tools/bootstrap.py
# --game firered|leafgreen) built for the ARM11 with the port's native backend.
#
#   make -C 3ds_port -f frlg.mk -j4                      # frlg3ds.3dsx, FireRed
#   make -C 3ds_port -f frlg.mk GAME_VERSION=LEAFGREEN   # LeafGreen
#
# This is the first stage of the FireRed/LeafGreen port: the game boots and
# plays on the top screen with its sound and its save. What it leaves out of
# the Emerald build (full.mk), for later stages:
#   - the GBA geometry is kept for every screen (DISPLAY_WIDTH 240): each
#     screen is shown as one stage, scaled to the top screen, except the plain
#     field, which the game lays out 400x240 and the stage shows 1:1
#     (CtrVideo_SetStageWide); the menus are not centred on the wider screen;
#   - the game's graphics are linked into its read-only data (INCBIN expanded
#     by preproc), so there is no asset index, and no map payloads: the data
#     bundle (romfs/gamedata) carries them all;
#   - not the Emerald build's bottom-screen interface (src/frlg/ has its own
#     touch panel and Pokedex, which shows the Emerald build's Pokedex device
#     on the top screen), voxel world, local wireless, Nuzlocke tracker,
#     randomizer or day/night: src/frlg/ stands in for the hooks those need.
# The script and song bundles and the game data bundle are the Emerald build's
# own mechanism (scripts/ctr_bundle.py).

.SUFFIXES:
SHELL := bash
.SHELLFLAGS := -o pipefail -c
.DEFAULT_GOAL := all

GAME_VERSION ?= FIRERED
GAME_REVISION ?= 0
GAME_LANGUAGE ?= ENGLISH
ifeq ($(GAME_VERSION),FIRERED)
TARGET := firered3ds
APP_ICON := assets/artwork/frlg/icon_firered.png
APP_TITLE := FireRed 3DS
APP_FILE := FireRed3DS
else ifeq ($(GAME_VERSION),LEAFGREEN)
TARGET := leafgreen3ds
APP_ICON := assets/artwork/frlg/icon_leafgreen.png
APP_TITLE := LeafGreen 3DS
APP_FILE := LeafGreen3DS
else
$(error GAME_VERSION must be FIRERED or LEAFGREEN)
endif

DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CTRULIB := $(DEVKITPRO)/libctru
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
AS := $(DEVKITARM)/bin/arm-none-eabi-as
CPPTOOL := $(DEVKITARM)/bin/arm-none-eabi-cpp
OBJCOPY := $(DEVKITARM)/bin/arm-none-eabi-objcopy
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
APP_DESCRIPTION := Dual-screen port for Nintendo 3DS
APP_AUTHOR := Emerald 3DS contributors
APP_VERSION := 0.1.0-frlg
PYTHON ?= python3
HOSTCC ?= gcc
ROOT := ..
SCRIPTS := ../tools/port_common
BUILD := build/frlg/$(TARGET)
EXESUFFIX := $(if $(filter Windows_NT,$(OS)),.exe,)

# The game's version, as pokefirered's own Makefile passes it.
VERSION_DEFINES := -D$(GAME_VERSION) -DREVISION=$(GAME_REVISION) -D$(GAME_LANGUAGE)
VERSION_SYMS := --defsym $(GAME_VERSION)=1 --defsym REVISION=$(GAME_REVISION) --defsym $(GAME_LANGUAGE)=1

# ── Native translation units: libctru, no game headers ──────────────────────
CPPFLAGS := -DPORTABLE -DPLATFORM_3DS -D__3DS__ -DCTR_FRLG -Iinclude -Isrc/frlg -I$(CTRULIB)/include
CPPFLAGS += -DCTR_VOXEL_LIGHTING=0 -DCTR_SHOW_FPS=1 -DCTR_LANG_PT_BR=0 -DCTR_DATA_BACKEND=1
CFLAGS := $(ARCH) -O2 -g -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections
LDFLAGS := $(ARCH) -L$(CTRULIB)/lib
LDFLAGS += -Wl,--wrap=GX_BindQueue
LDFLAGS += -Wl,--wrap=GX_ProcessCommandList -Wl,--wrap=GX_TextureCopy -Wl,--wrap=GX_DisplayTransfer -Wl,--wrap=GX_RequestDma
LDFLAGS += -Wl,--wrap=GSPGPU_FlushDataCache
GPUMEM_WRAPPED := vramAlloc vramMemAlign vramAllocAt vramMemAlignAt vramRealloc vramFree \
	linearAlloc linearMemAlign linearRealloc linearFree C3D_TexInitWithParams C3D_RenderTargetCreate C3D_RenderTargetCreateFromTex
LDFLAGS += $(foreach f,$(GPUMEM_WRAPPED),-Wl,--wrap=$(f))
LIBS := -lcitro2d -lcitro3d -lctru -lm

NATIVE_SRCS := src/main_3ds.c src/3ds_log.c src/3ds_platform.c src/3ds_input.c src/3ds_input_decode.c \
	src/3ds_fs.c src/3ds_audio.c src/3ds_data.c src/3ds_pak.c src/3ds_settings.c src/3ds_prof.c \
	src/3ds_gpumem.c src/3ds_scenario.c src/3ds_video.c src/3ds_video_decode.c \
	src/3ds_bottom_screen.c src/3ds_dex_top.c src/frlg/3ds_frlg_native.c src/frlg/3ds_frlg_cable_net.c
NATIVE_OBJS := $(patsubst src/%.c,$(BUILD)/native/%.o,$(NATIVE_SRCS))

# ── Game translation units: pokefirered, compiled for the ARM11 ─────────────
PREPROC := $(abspath $(ROOT)/tools/preproc/preproc$(EXESUFFIX))
SCANINC := $(abspath $(ROOT)/tools/scaninc/scaninc$(EXESUFFIX))
ASM_PSEUDO_OP_CONV := sed -e 's/\.4byte/\.int/g;s/\.2byte/\.short/g'
ASFLAGS := -mcpu=mpcore --defsym MODERN=1 --defsym PORTABLE=1 --defsym UBFIX=1 $(VERSION_SYMS) -I$(ROOT)
# No __INTELLISENSE__ here, unlike full.mk: INCBIN is left to preproc, which
# writes the converted graphics into the object as initialisers.
GAMEFLAGS := -DPORTABLE -DPLATFORM_3DS -D__3DS__ -DMODERN=1 -DUBFIX -DCTR_FRLG -DPORT_BRIDGE $(VERSION_DEFINES)
GAMEFLAGS += -DCTR_VOXEL_LIGHTING=0 -DCTR_SHOW_FPS=1 -DCTR_LANG_PT_BR=0
GAMEFLAGS += -iquote $(abspath src/frlg) -iquote $(abspath compat) -iquote $(abspath include)
GAMEFLAGS += -iquote $(abspath $(ROOT)/include) -iquote $(abspath $(ROOT)/include/constants) -iquote $(abspath $(ROOT))
GAMECFLAGS := $(ARCH) -O2 -g -std=gnu99 -Wall -Wextra -ffunction-sections -fdata-sections
GAMECFLAGS += -fsigned-char -fno-strict-aliasing -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers
GAMECFLAGS += -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -Wno-error=implicit-function-declaration

GAME_C_SRCS := $(wildcard $(ROOT)/src/*.c $(ROOT)/src/*/*.c)
# GBA-only programs; src/frlg provides their entry points.
# isagbprn.c: the GBA debugger's print channel, inline Thumb assembly.
GAME_C_SRCS := $(filter-out $(ROOT)/src/berry_fix_program.c $(ROOT)/src/isagbprn.c,$(GAME_C_SRCS))
GAME_C_OBJS := $(patsubst $(ROOT)/%.c,$(BUILD)/root/%.o,$(GAME_C_SRCS))

GAME_DATA_SRCS := $(wildcard $(ROOT)/data/*.s)
GAME_DATA_SRCS := $(filter-out $(ROOT)/data/multiboot_berry_glitch_fix.s $(ROOT)/data/multiboot_ereader.s \
	$(ROOT)/data/multiboot_pokemon_colosseum.s,$(GAME_DATA_SRCS))
# Script sections are assembled but not linked: their pointers are unaligned,
# so they move to RomFS and land in a reserved region (gen_script_bundle.py).
SCRIPT_DATA_SRCS := battle_ai_scripts battle_anim_scripts battle_scripts_1 battle_scripts_2 \
	event_scripts field_effect_scripts mystery_event_script_cmd_table
SCRIPT_DATA_OBJS := $(patsubst %,$(BUILD)/root/data/%.o,$(SCRIPT_DATA_SRCS))
GAME_DATA_SRCS := $(filter-out $(patsubst %,$(ROOT)/data/%.s,$(SCRIPT_DATA_SRCS)),$(GAME_DATA_SRCS))
GAME_DATA_OBJS := $(patsubst $(ROOT)/%.s,$(BUILD)/root/%.o,$(GAME_DATA_SRCS))
GAME_DATA_OBJS += $(BUILD)/root/3ds_script_blob.o $(BUILD)/root/3ds_script_keep.o $(BUILD)/root/3ds_song_blob.o

# Songs from other games, for the jukebox: tools/bootstrap.py makes them from
# pokeemerald (scripts/gen_extra_songs.py). Without them the includes they fill
# are written empty here, before the song list is read.
$(shell "$(PYTHON)" scripts/gen_extra_songs.py --tree $(ROOT) --if-missing)
GAME_SONG_SRCS := $(wildcard $(ROOT)/sound/songs/*.s) $(patsubst %.mid,%.s,$(wildcard $(ROOT)/sound/songs/midi/*.mid))
GAME_SONG_OBJS := $(patsubst $(ROOT)/%.s,$(BUILD)/root/%.o,$(GAME_SONG_SRCS))

# The port's game-side bridge: game headers, no libctru.
BRIDGE_SRCS := src/3ds_compat.c src/3ds_script_loader.c src/3ds_sound.c \
	src/frlg/3ds_frlg_game.c src/frlg/3ds_frlg_bridge.c \
	src/frlg/3ds_frlg_bottom.c src/frlg/3ds_frlg_dex_top.c src/frlg/3ds_frlg_cable.c
BRIDGE_OBJS := $(patsubst src/%.c,$(BUILD)/bridge/%.o,$(BRIDGE_SRCS))
SOUND_WRAPPED := m4aSoundVSync m4aSoundMain m4aSoundInit m4aSoundMode m4aSoundVSyncOn m4aSoundVSyncOff \
	m4aSongNumStart m4aSongNumStartOrChange m4aSongNumStartOrContinue m4aSongNumStop m4aSongNumContinue \
	m4aMPlayAllStop m4aMPlayAllContinue m4aMPlayStop m4aMPlayContinue m4aMPlayFadeOut \
	m4aMPlayFadeOutTemporarily m4aMPlayFadeIn m4aMPlayImmInit m4aMPlayTempoControl \
	m4aMPlayVolumeControl m4aMPlayPitchControl m4aMPlayPanpotControl m4aMPlayModDepthSet \
	m4aMPlayLFOSpeedSet MPlayStart MPlayContinue MPlayFadeOut SetPokemonCryVolume \
	SetPokemonCryPanpot SetPokemonCryPitch SetPokemonCryLength SetPokemonCryRelease \
	SetPokemonCryProgress SetPokemonCryChorus SetPokemonCryStereo SetPokemonCryPriority \
	SetPokemonCryTone IsPokemonCryPlaying ClearPokemonCrySongs
LDFLAGS += $(foreach f,$(SOUND_WRAPPED),-Wl,--wrap=$(f))
LDFLAGS += -Wl,--undefined=__ctr_script_keep

OBJECTS := $(NATIVE_OBJS) $(GAME_C_OBJS) $(GAME_DATA_OBJS) $(BRIDGE_OBJS)

# ── Rules ───────────────────────────────────────────────────────────────────
.PHONY: all clean objects
all: $(TARGET).3dsx
objects: $(OBJECTS)

$(BUILD)/native/%.o: src/%.c frlg.mk
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/bridge/%.o: src/%.c frlg.mk
	@mkdir -p $(dir $@)
	$(CC) $(GAMEFLAGS) $(GAMECFLAGS) -MMD -MP -c $< -o $@

# preproc expands INCBIN and the charmap strings, from the repository root.
$(BUILD)/root/%.o: $(ROOT)/%.c frlg.mk
	@mkdir -p $(dir $@)
	cd $(ROOT) && "$(CC)" $(GAMEFLAGS) $(GAMECFLAGS) -MMD -MP -MT $@ -MF $(CURDIR)/$(@:.o=.d) -E -x c $(patsubst $(ROOT)/%,%,$<) \
		| "$(PREPROC)" -i $(patsubst $(ROOT)/%,%,$<) charmap.txt \
		| "$(CC)" $(GAMEFLAGS) $(GAMECFLAGS) -x c -c -o $(CURDIR)/$@ -
	@sed -i 's# src/# $(ROOT)/src/#g; s#^src/#$(ROOT)/src/#' $(@:.o=.d)

# The files a data file includes (scaninc), so that an edited script, table
# or special list rebuilds it: only the assembly ones, and only those there
# already (the generated ones are made before this build).
DATA_DEPS = $(wildcard $(addprefix $(ROOT)/,$(filter %.inc %.s %.h,$(shell cd $(ROOT) && "$(SCANINC)" -I include -I . data/$(1).s 2>/dev/null))))
.SECONDEXPANSION:
$(BUILD)/root/data/%.o: $(ROOT)/data/%.s frlg.mk $$(call DATA_DEPS,$$*)
	@mkdir -p $(dir $@)
	cd $(ROOT) && "$(PREPROC)" data/$*.s charmap.txt | "$(CPPTOOL)" -Iinclude -I. -DPORT_BRIDGE - \
		| "$(PREPROC)" -ie data/$*.s charmap.txt | $(ASM_PSEUDO_OP_CONV) \
		| "$(AS)" $(ASFLAGS) -o $(CURDIR)/$@

$(BUILD)/root/sound/songs/%.o: $(ROOT)/sound/songs/%.s
	@mkdir -p $(dir $@)
	$(ASM_PSEUDO_OP_CONV) $< | "$(AS)" $(ASFLAGS) -I$(ROOT)/sound -o $@

# The script and song bundles: a reserved region in the executable with every
# symbol at its offset, filled from RomFS before AgbMain (3ds_script_loader.c).
$(BUILD)/3ds_script_blob.s $(BUILD)/3ds_script_keep.s &: $(SCRIPT_DATA_OBJS) scripts/gen_script_bundle.py scripts/ctr_bundle.py
	"$(PYTHON)" scripts/gen_script_bundle.py --port-dir . --build-dir $(BUILD)/root --game frlg \
		--blob-dir $(BUILD) --blob

$(BUILD)/3ds_song_blob.s: $(GAME_SONG_OBJS) scripts/gen_sound_bundle.py scripts/ctr_bundle.py
	"$(PYTHON)" scripts/gen_sound_bundle.py --port-dir . --build-dir $(BUILD)/root --blob-dir $(BUILD) --blob

$(BUILD)/root/3ds_%.o: $(BUILD)/3ds_%.s
	@mkdir -p $(dir $@)
	"$(AS)" $(ASFLAGS) -o $@ $<

# Linker script: the Emerald build's, whose .gamedata gathers the game's
# read-only data. Its input patterns name build/root/; this build's game
# objects are under $(BUILD)/root/, so the patterns are rewritten to match.
LDSCRIPT_ROOT := sed 's|build/root/|$(BUILD)/root/|g'
$(BUILD)/image.ld: emerald3ds.ld.in frlg.mk
	@mkdir -p $(@D)
	$(LDSCRIPT_ROOT) $< | sed 's/@GAMEDATA_TYPE@//' > $@
$(BUILD)/release.ld: emerald3ds.ld.in frlg.mk
	@mkdir -p $(@D)
	$(LDSCRIPT_ROOT) $< | sed 's/@GAMEDATA_TYPE@/(NOLOAD)/' > $@
$(BUILD)/%.specs: $(BUILD)/%.ld
	printf '%%include <sync-dmb.specs>\n\n*link:\n+ -T %s -d --emit-relocs --use-blx --gc-sections\n\n*startfile:\n3dsx_crt0%%O%%s crti%%O%%s crtbegin%%O%%s\n' '$<' > $@

$(BUILD)/linkid.o: $(OBJECTS)
	@printf 'const char gCtrLinkId[] = "FRLG-%s";\n' "$$(od -An -N8 -tx1 /dev/urandom | tr -d ' \n')" > $(BUILD)/linkid.c
	$(CC) $(CFLAGS) -c $(BUILD)/linkid.c -o $@

$(BUILD)/buildinfo.o: frlg.mk
	@mkdir -p $(@D)
	@{ printf 'const char gCtrBuildVersion[] = "%s";\n' '$(APP_VERSION)'; \
	  printf 'const char gCtrBuildCommit[] = "%s";\n' "$$(git rev-parse HEAD 2>/dev/null || echo unknown)"; \
	  printf 'const char gCtrBuildBranch[] = "frlg";\n'; \
	  printf 'const unsigned gCtrBuildDirty = 0;\n'; \
	  printf 'const char gCtrBuildDiff[] = "none";\n'; \
	  printf 'const char gCtrBuildLibs[] = "";\n'; \
	  printf 'const char gCtrBuildDefines[] = "%s";\n' '$(GAME_VERSION)'; \
	  printf 'const char gCtrBuildCompiler[] = __VERSION__;\n'; } > $(BUILD)/buildinfo.c
	$(CC) $(CFLAGS) -c $(BUILD)/buildinfo.c -o $@

LINK_OBJS := $(OBJECTS) $(BUILD)/linkid.o $(BUILD)/buildinfo.o

$(TARGET).elf: $(LINK_OBJS) $(BUILD)/release.specs
	$(file >$(BUILD)/link.rsp,$(LINK_OBJS))
	$(CC) $(LDFLAGS) -specs=$(BUILD)/release.specs -Wl,-Map,$(BUILD)/$(TARGET).map @$(BUILD)/link.rsp $(LIBS) -o $@

$(BUILD)/gamedata_image.elf: $(LINK_OBJS) $(BUILD)/image.specs
	$(file >$(BUILD)/link.rsp,$(LINK_OBJS))
	$(CC) $(LDFLAGS) -specs=$(BUILD)/image.specs -Wl,-Map,$(BUILD)/gamedata_image.map @$(BUILD)/link.rsp $(LIBS) -o $@

$(BUILD)/$(TARGET)_3dsx.elf: $(TARGET).elf
	$(OBJCOPY) --remove-section=.rel.gamedata $< $@

# ── RomFS: engine files and the game's data ─────────────────────────────────
FRLG_ROMFS := $(BUILD)/romfs
ROMFS_OUTS := $(FRLG_ROMFS)/scripts/scripts.bin $(FRLG_ROMFS)/sound/songs.bin $(FRLG_ROMFS)/gamedata/gamedata.bin

$(FRLG_ROMFS)/scripts/scripts.bin: $(TARGET).elf $(SCRIPT_DATA_OBJS)
	"$(PYTHON)" scripts/gen_script_bundle.py --port-dir . --build-dir $(BUILD)/root --game frlg \
		--elf $(TARGET).elf --bundle --out-dir $(FRLG_ROMFS)/scripts
	"$(PYTHON)" scripts/verify_scripts.py --elf $(TARGET).elf --out-dir $(FRLG_ROMFS)/scripts

$(FRLG_ROMFS)/sound/songs.bin: $(TARGET).elf $(GAME_SONG_OBJS)
	"$(PYTHON)" scripts/gen_sound_bundle.py --port-dir . --build-dir $(BUILD)/root \
		--elf $(TARGET).elf --bundle --out-dir $(FRLG_ROMFS)/sound
	"$(PYTHON)" scripts/verify_scripts.py --elf $(TARGET).elf --out-dir $(FRLG_ROMFS)/sound \
		--tag verify_songs --magic C3AB --payload songs.bin --reloc songs.rel \
		--blob-symbol __ctr_song_blob --require mus_dummy --require mus_pallet --song-headers

$(FRLG_ROMFS)/gamedata/gamedata.bin: $(BUILD)/gamedata_image.elf $(TARGET).elf
	"$(PYTHON)" scripts/gen_gamedata_bundle.py --image $(BUILD)/gamedata_image.elf --elf $(TARGET).elf \
		--out-dir $(FRLG_ROMFS)/gamedata

$(FRLG_ROMFS)/boot.txt: romfs/boot.txt
	@mkdir -p $(@D)
	cp $< $@
	printf 'embedded\n' > $(FRLG_ROMFS)/data.embedded

$(TARGET).smdh: frlg.mk $(APP_ICON)
	$(DEVKITPRO)/tools/bin/smdhtool --create "$(APP_TITLE)" "$(APP_DESCRIPTION)" "$(APP_AUTHOR)" $(APP_ICON) $@

$(TARGET).3dsx: $(BUILD)/$(TARGET)_3dsx.elf $(TARGET).smdh $(FRLG_ROMFS)/boot.txt $(ROMFS_OUTS)
	$(DEVKITPRO)/tools/bin/3dsxtool $< $@ --smdh=$(TARGET).smdh --romfs=$(FRLG_ROMFS)

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).smdh

-include $(OBJECTS:.o=.d)
