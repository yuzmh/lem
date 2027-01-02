# Builds the compiler where there is none yet, or installs it.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT
#
#   make                        makes out/max/melo, with GNU make
#   make test                   runs all tests
#   make install [PREFIX=DIR]   copies it to DIR, which is /usr/local
#
# The compiler is in Melo. The first one is a file in C, which an older Melo
# wrote: `boot.sum` says which one, and out/boot/melo-SYSTEM.c.gz can be there
# already. MELO names a compiler to use in its place.
#
# CC and CXX name the compilers for C and C++, LLVM_CONFIG that of LLVM 23, and
# LLD the folder with `lib` and `include` of LLD if it is not with LLVM.

PREFIX      ?= /usr/local
LLVM_CONFIG ?= llvm-config
MELO        ?= out/boot/old$(EXE)

# The name that make has for it is not on every system.
ifeq ($(origin CXX),default)
  CXX := c++
endif

export CC CXX LLVM_CONFIG

LIB  := libmelogen.so
LIBS := -lm

ifeq ($(OS),Windows_NT)
  SYSTEM := windows-x86_64-gnu
  EXE    := .exe
  LIB    := libmelogen.dll
else ifeq ($(shell uname -s),Darwin)
  SYSTEM := macos-aarch64
else ifeq ($(shell uname -s),FreeBSD)
  SYSTEM := freebsd-x86_64
  LIBS   += -lpthread
else
  SYSTEM := linux-$(shell uname -m)
endif

FROM    := https://github.com/yuzmh/melo/releases/download/boot
FILE    := melo-$(SYSTEM).c.gz
SHA     := $(if $(shell command -v sha256sum),sha256sum,shasum -a 256)
SOURCES := $(shell find cask std -path '*/src/*' -type f) $(wildcard cask/llvm/cpp/* cask/gen/c/*) \
           $(wildcard cask/*/build.me cask/*/cask.melo std/*/cask.melo) cask.melo

.PHONY: all test install
.DELETE_ON_ERROR:

all: out/max/melo$(EXE) out/max/melsp$(EXE)

# 1. An older compiler.
out/boot/$(FILE): boot.sum
	mkdir -p out/boot
	[ -f $@ ] && grep ' $(FILE)$$' boot.sum | (cd out/boot && $(SHA) -c -) || \
		curl -fsSL $(FROM)/$(FILE) -o $@
	grep ' $(FILE)$$' boot.sum | (cd out/boot && $(SHA) -c -)
	touch $@

out/boot/old.c: out/boot/$(FILE)
	gzip -dc $< > $@

# 2. It writes this one as C, and the program that builds the part for LLVM.
#    The script of `llvm` would need LLVM, so this copy is without it.
out/boot/melo.c: $(MELO) $(SOURCES)
	rm -rf out/boot/all
	mkdir -p out/boot/all
	cp -R cask cask.melo out/boot/all
	rm out/boot/all/cask/llvm/build.me
	cd out/boot/all && $(abspath $(MELO)) build -b c -k melo -p ../melo.c

out/boot/llvm.c: $(MELO) $(SOURCES)
	$(MELO) build -b c -o dev -p $@ cask/llvm/build.me

out/boot/%$(EXE): out/boot/%.c
	$(CC) -O0 -w -ffp-contract=off $< -o $@ $(LIBS)

# 3. That one builds itself, with all checks and without.
out/first/melo$(EXE): out/boot/melo$(EXE) out/boot/llvm$(EXE)
	mkdir -p out/first
	cd cask/llvm && ../../out/boot/llvm$(EXE)
	out/boot/melo$(EXE) build -k melo -o dev -p $@

out/max/melo$(EXE): out/first/melo$(EXE) $(SOURCES)
	out/first/melo$(EXE) build -k melo

out/max/melsp$(EXE): out/max/melo$(EXE)
	out/max/melo$(EXE) build -k lsp

test: all
	out/max/melo$(EXE) test

# A program that runs, such as melsp in an editor, cannot be written over, but it can be removed.
# A file that an older version had would be a part of its cask, so the casks go as a whole.
install:
	mkdir -p $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PREFIX)/lib
	cd $(DESTDIR)$(PREFIX) && rm -f bin/melo$(EXE) bin/melsp$(EXE) lib/$(LIB)
	cp out/max/melo$(EXE) out/max/melsp$(EXE) $(DESTDIR)$(PREFIX)/bin
	cp out/lib/$(LIB) $(DESTDIR)$(PREFIX)/lib
	rm -rf $(DESTDIR)$(PREFIX)/share/melo/std
	for cask in std/*; do \
		mkdir -p $(DESTDIR)$(PREFIX)/share/melo/$$cask; \
		cp -R $$cask/src $$cask/cask.melo $(DESTDIR)$(PREFIX)/share/melo/$$cask; \
	done
