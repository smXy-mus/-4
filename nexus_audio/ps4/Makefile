SHELL := /bin/bash
TITLE := NEXUS AUDIO
VERSION := 0.1.0
TITLE_ID := NXAU00001
CONTENT_ID := IV0000-NXAU00001_00-0000000000000001

TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
ifeq ($(strip $(TOOLCHAIN)),)
$(error Set OO_PS4_TOOLCHAIN to the extracted OpenOrbis toolchain root)
endif

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
CC := clang-18
CXX := clang++-18
LD := ld.lld-18
PKG_DIR := linux
else ifeq ($(UNAME_S),Darwin)
CC := clang
CXX := clang++
LD := ld.lld
PKG_DIR := macos
else
$(error OpenOrbis build supports Linux and macOS hosts)
endif

PKGTOOL := $(TOOLCHAIN)/bin/$(PKG_DIR)/PkgTool.Core
CREATE_FSELF := $(TOOLCHAIN)/bin/$(PKG_DIR)/create-fself
CREATE_GP4 := $(TOOLCHAIN)/bin/$(PKG_DIR)/create-gp4
BUILD_DIR := build
SOURCE := audio_probe.cpp
OBJECT := $(BUILD_DIR)/audio_probe.o
CORE_OBJECT := $(BUILD_DIR)/audio_engine.o
ELF := $(BUILD_DIR)/nexus_audio.elf
OELF := $(BUILD_DIR)/nexus_audio.oelf
EBOOT := eboot.bin
PKG := $(CONTENT_ID).pkg

CXXFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -g -c \
            -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include \
            -isystem $(TOOLCHAIN)/include/SDL2 -I../include \
            -isystem $(TOOLCHAIN)/include/c++/v1 -std=gnu++17
LIBS := -lc -lkernel -lc++ -lSceUserService -lSceVideoOut -lScePad \
        -lSceSysmodule -lSceFreeType -lSceAudioOut -lSDL2
LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr \
           -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o
PKG_FILES := eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png \
             sce_module/libc.prx sce_module/libSceFios2.prx \
             sce_sys/factory_kick_hard.wav sce_sys/factory_kick_808.wav sce_sys/factory_snare_crisp.wav \
             sce_sys/factory_clap_wide.wav sce_sys/factory_hat_closed.wav sce_sys/factory_hat_open.wav \
             sce_sys/factory_tom_low.wav sce_sys/factory_rim_short.wav sce_sys/factory_riser_synth.wav sce_sys/factory_zap_fx.wav

.PHONY: all clean check-toolchain
all: $(PKG)

check-toolchain:
	@test -x "$(CREATE_FSELF)" || (echo "Missing create-fself"; exit 1)
	@test -x "$(PKGTOOL)" || (echo "Missing PkgTool.Core"; exit 1)
	@test -x "$(CREATE_GP4)" || (echo "Missing create-gp4"; exit 1)
	@test -f "$(TOOLCHAIN)/include/SDL2/SDL.h" || (echo "Missing SDL2 headers"; exit 1)
	@test -f "$(TOOLCHAIN)/lib/libSDL2.a" || (echo "Missing libSDL2.a"; exit 1)

$(OBJECT): $(SOURCE) | check-toolchain
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

$(CORE_OBJECT): ../src/audio_engine.cpp | check-toolchain
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

$(ELF): $(OBJECT) $(CORE_OBJECT)
	$(LD) $(OBJECT) $(CORE_OBJECT) -o $@ $(LDFLAGS)

# OpenOrbis create-fself writes the launchable eboot.bin itself.
# The OELF is only an intermediate artifact and must never overwrite eboot.bin.
$(EBOOT): $(ELF)
	$(CREATE_FSELF) -in=$(ELF) -out=$(OELF) --eboot "$(EBOOT)" --paid 0x3800000000000011
	@test -s "$(EBOOT)" && test -s "$(OELF)"

sce_sys/icon0.png: icon0.png.base64
	@mkdir -p sce_sys
	base64 --decode $< > $@.tmp
	mv $@.tmp $@

sce_sys/about/right.sprx:
	@mkdir -p sce_sys/about
	@test -f "$(TOOLCHAIN)/samples/piglet/sce_sys/about/right.sprx"
	cp "$(TOOLCHAIN)/samples/piglet/sce_sys/about/right.sprx" $@

sce_module/libc.prx:
	@mkdir -p sce_module
	@test -f "$(TOOLCHAIN)/samples/piglet/sce_module/libc.prx"
	cp "$(TOOLCHAIN)/samples/piglet/sce_module/libc.prx" $@

sce_module/libSceFios2.prx:
	@mkdir -p sce_module
	@test -f "$(TOOLCHAIN)/samples/piglet/sce_module/libSceFios2.prx"
	cp "$(TOOLCHAIN)/samples/piglet/sce_module/libSceFios2.prx" $@

sce_sys/param.sfo: Makefile
	@mkdir -p sce_sys
	$(PKGTOOL) sfo_new $@
	$(PKGTOOL) sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(PKGTOOL) sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(PKGTOOL) sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(PKGTOOL) sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(PKGTOOL) sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(PKGTOOL) sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(PKGTOOL) sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

sce_sys/factory_%.wav: factory/%.wav sce_sys/param.sfo
	cp "$<" "$@"


pkg.gp4: $(EBOOT) sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png sce_module/libc.prx sce_module/libSceFios2.prx sce_sys/factory_kick_hard.wav sce_sys/factory_kick_808.wav sce_sys/factory_snare_crisp.wav sce_sys/factory_clap_wide.wav sce_sys/factory_hat_closed.wav sce_sys/factory_hat_open.wav sce_sys/factory_tom_low.wav sce_sys/factory_rim_short.wav sce_sys/factory_riser_synth.wav sce_sys/factory_zap_fx.wav
	$(CREATE_GP4) -out $@ --content-id=$(CONTENT_ID) --files "$(PKG_FILES)"

$(PKG): pkg.gp4
	$(PKGTOOL) pkg_build $< .

clean:
	rm -rf $(BUILD_DIR) eboot.bin pkg.gp4 "$(PKG)" sce_sys/param.sfo \
	       sce_sys/icon0.png sce_sys/about/right.sprx sce_module/libc.prx sce_module/libSceFios2.prx
