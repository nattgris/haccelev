# Target and build variables
OBJ = accelev
GIT_REV := $(shell git describe --always --dirty --match=v[0-9]*)

ELF = $(OBJ)-$(GIT_REV).elf

GCC_PREFIX = arm-none-eabi-

OPTIMIZE = -Os -g3 -flto=auto
CFLAGS = $(OPTIMIZE) -Wall -Wextra -Werror -Wno-unused-parameter -std=gnu99 -fwrapv -fmessage-length=0
LDFLAGS = $(OPTIMIZE)
CPPFLAGS = -DNDEBUG -I../release

CLANG_TIDY ?= run-clang-tidy
CLANG_TIDY_OPTIONS ?= -checks=-clang-diagnostic-unknown-attributes,cert-* src
#CLANG_TIDY_OPTIONS ?= -header-filter=.* -checks=-clang-diagnostic-unknown-attributes,cert-*

MAIN = main

# Include the top-level project makefile
include ../project.mk

release: $(ELF)

%.bin: %.elf
%.bin: %
	$(OBJCOPY) -Obinary $< $@

.PHONY: release

$(ELF): $(MAIN)
	cp $< $@

check: compile_commands.json #config.h
	$(CLANG_TIDY) -extra-arg=--target=arm-none-eabi $(CLANG_TIDY_OPTIONS)

.PHONY: check

.DELETE_ON_ERROR:
