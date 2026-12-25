# OpenOrbis PS4 build for the SDL2 homebrew shell.
# Based on the official OpenOrbis samples/SDL2 Makefile (v0.5.4).
SHELL := /bin/bash

TITLE       := PS4 Game Hub
VERSION     := 0.1.0
TITLE_ID    := HUBS00001
CONTENT_ID  := IV0000-HUBS00001_00-PS4GAMEHUB000001

TOOLCHAIN   := $(OO_PS4_TOOLCHAIN)
SDL2_INCLUDE_DIR ?= $(TOOLCHAIN)/include
ifeq ($(strip $(TOOLCHAIN)),)
$(error Set OO_PS4_TOOLCHAIN to the extracted OpenOrbis v0.5.4 toolchain root)
endif

UNAME_S     := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
PS4_CXX     ?= clang++-18
PS4_LD      ?= ld.lld-18
PKG_DIR     := linux
else ifeq ($(UNAME_S),Darwin)
PS4_CXX     ?= clang++
PS4_LD      ?= ld.lld
PKG_DIR     := macos
else
$(error OpenOrbis Makefile currently supports Linux and macOS hosts)
endif

PKGTOOL     := $(TOOLCHAIN)/bin/$(PKG_DIR)/PkgTool.Core
CREATE_FSELF:= $(TOOLCHAIN)/bin/$(PKG_DIR)/create-fself
CREATE_GP4  := $(TOOLCHAIN)/bin/$(PKG_DIR)/create-gp4

BUILD_DIR   := build/ps4
# Keep the PS4 target aligned with the host-tested resume/recheck core.
PS4_SOURCES := src/app/sdl_main.cpp src/core/download.cpp src/core/catalog.cpp src/core/catalog_json.cpp src/core/catalog_source.cpp src/core/torrent_metainfo.cpp src/core/torrent_metainfo_file.cpp src/core/torrent_queue.cpp src/core/torrent_inbox.cpp src/core/torrent_peer_wire.cpp src/core/verified_piece_file.cpp src/core/torrent_resume.cpp src/core/torrent_storage_session.cpp src/core/torrent_piece_map.cpp src/core/multi_file_torrent_storage.cpp src/core/torrent_tracker.cpp src/core/torrent_peer_session.cpp src/core/queue_store.cpp src/core/queue_file.cpp src/platform/ps4_catalog_http.cpp src/platform/ps4_torrent_tcp.cpp src/platform/ps4_torrent_peer.cpp src/platform/ps4_torrent_download.cpp src/platform/ps4_torrent_engine.cpp
PS4_OBJECTS := $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(PS4_SOURCES))

PS4_CFLAGS  := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -g -c \
               -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include \
               -I$(SDL2_INCLUDE_DIR) -D_POSIX_C_SOURCE=200809L -DPS4=1 \
               -Isrc/app -Isrc/core -Isrc/platform
PS4_CXXFLAGS:= $(PS4_CFLAGS) -std=gnu++17 -isystem $(TOOLCHAIN)/include/c++/v1
PS4_LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr \
               -L$(TOOLCHAIN)/lib -lc -lkernel -lc++ -lSceUserService \
               -lSceVideoOut -lSceAudioOut -lScePad -lSceSysmodule \
               -lSceNet -lSceSsl -lSceHttp -lSDL2 \
               $(TOOLCHAIN)/lib/crt1.o

PKG_FILES   := eboot.bin sce_sys/param.sfo sce_sys/icon0.png \
               sce_sys/about/right.sprx sce_module/libc.prx sce_module/libSceFios2.prx

.PHONY: all ps4 clean check-toolchain
all: ps4
ps4: $(CONTENT_ID).pkg

check-toolchain:
	@test -x "$(TOOLCHAIN)/bin/$(PKG_DIR)/create-fself" || (echo "Missing OpenOrbis create-fself tool"; exit 1)
	@test -x "$(PKGTOOL)" || (echo "Missing OpenOrbis PkgTool.Core"; exit 1)
	@test -x "$(CREATE_GP4)" || (echo "Missing OpenOrbis create-gp4 tool"; exit 1)
	@test -f "$(SDL2_INCLUDE_DIR)/SDL.h" || (echo "Missing SDL2 headers; set SDL2_INCLUDE_DIR to the OpenOrbis SDL-PS4 include directory"; exit 1)
	@test -f "$(TOOLCHAIN)/lib/crt1.o" || (echo "Missing OpenOrbis crt1.o"; exit 1)
	@test -f "$(TOOLCHAIN)/lib/libSDL2.a" -o -f "$(TOOLCHAIN)/lib/libSDL2.so" || (echo "Missing OpenOrbis SDL2 library in toolchain/lib"; exit 1)

$(BUILD_DIR)/%.o: %.cpp | check-toolchain
	@mkdir -p $(@D)
	$(PS4_CXX) $(PS4_CXXFLAGS) -o $@ $<

$(BUILD_DIR)/hub.elf: $(PS4_OBJECTS)
	$(PS4_LD) $(PS4_OBJECTS) -o $@ $(PS4_LDFLAGS)

eboot.bin: $(BUILD_DIR)/hub.elf
	$(CREATE_FSELF) -in=$< -out=$(BUILD_DIR)/hub.oelf --eboot "eboot.bin" --paid 0x3800000000000011

sce_sys/icon0.png: assets/icon0.png.base64
	@mkdir -p sce_sys
	base64 --decode $< > $@.tmp
	mv $@.tmp $@

sce_sys/about/right.sprx:
	@mkdir -p sce_sys/about
	@test -f "$(TOOLCHAIN)/samples/piglet/sce_sys/about/right.sprx" || (echo "Missing official right.sprx in toolchain sample"; exit 1)
	cp "$(TOOLCHAIN)/samples/piglet/sce_sys/about/right.sprx" $@

sce_module/libc.prx:
	@mkdir -p sce_module
	@test -f "$(TOOLCHAIN)/samples/piglet/sce_module/libc.prx" || (echo "Missing libc.prx in toolchain sample"; exit 1)
	cp "$(TOOLCHAIN)/samples/piglet/sce_module/libc.prx" $@

sce_module/libSceFios2.prx:
	@mkdir -p sce_module
	@test -f "$(TOOLCHAIN)/samples/piglet/sce_module/libSceFios2.prx" || (echo "Missing libSceFios2.prx in toolchain sample"; exit 1)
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

pkg.gp4: eboot.bin sce_sys/param.sfo sce_sys/icon0.png sce_sys/about/right.sprx sce_module/libc.prx sce_module/libSceFios2.prx
	$(CREATE_GP4) -out $@ --content-id=$(CONTENT_ID) --files "$(PKG_FILES)"

$(CONTENT_ID).pkg: pkg.gp4
	$(PKGTOOL) pkg_build $< .

clean:
	rm -rf $(BUILD_DIR) eboot.bin pkg.gp4 "$(CONTENT_ID).pkg" \
	       sce_sys/param.sfo sce_sys/icon0.png sce_sys/about/right.sprx \
	       sce_module/libc.prx sce_module/libSceFios2.prx
