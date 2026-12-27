SHELL := /bin/bash

TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
ifeq ($(strip $(TOOLCHAIN)),)
$(error Set OO_PS4_TOOLCHAIN to the extracted OpenOrbis toolchain root)
endif

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
PS4_CXX ?= clang++-18
PS4_LD ?= ld.lld-18
PKG_DIR := linux
else ifeq ($(UNAME_S),Darwin)
PS4_CXX ?= clang++
PS4_LD ?= ld.lld
PKG_DIR := macos
else
$(error OpenOrbis probe build currently supports Linux and macOS hosts)
endif

CREATE_FSELF := $(TOOLCHAIN)/bin/$(PKG_DIR)/create-fself
BUILD_DIR := build
SOURCE := audio_probe.cpp
OBJECT := $(BUILD_DIR)/audio_probe.o
ELF := $(BUILD_DIR)/audio_probe.elf
OELF := $(BUILD_DIR)/audio_probe.oelf
EBOOT := $(BUILD_DIR)/eboot.bin

CXXFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -g -c \
            -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include \
            -std=gnu++17 -isystem $(TOOLCHAIN)/include/c++/v1

LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr \
           -L$(TOOLCHAIN)/lib -lc -lkernel -lc++ -lm \
           -lSceAudioOut $(TOOLCHAIN)/lib/crt1.o

.PHONY: all clean check-toolchain
all: $(EBOOT)

check-toolchain:
	@test -x "$(CREATE_FSELF)" || (echo "Missing OpenOrbis create-fself"; exit 1)
	@test -f "$(TOOLCHAIN)/include/orbis/AudioOut.h" || (echo "Missing OpenOrbis AudioOut.h"; exit 1)
	@test -f "$(TOOLCHAIN)/lib/crt1.o" || (echo "Missing OpenOrbis crt1.o"; exit 1)

$(OBJECT): $(SOURCE) | check-toolchain
	@mkdir -p $(BUILD_DIR)
	$(PS4_CXX) $(CXXFLAGS) -o $@ $<

$(ELF): $(OBJECT)
	$(PS4_LD) $< -o $@ $(LDFLAGS)

$(OELF): $(ELF)
	$(CREATE_FSELF) -in=$< -out=$@ --eboot "eboot.bin" --paid 0x3800000000000011

$(EBOOT): $(OELF)
	cp $(OELF) $@

clean:
	rm -rf $(BUILD_DIR)
