# SPDX-License-Identifier: Apache-2.0

# Seider test suite orchestrator
#
# Discovers immediate subdirectories that contain a Makefile, sorted by name,
# and invokes each suite's all, test and clean targets in turn.
#
# Suite contract (exported to every suite Makefile):
#   TOP_DIR            repository root (absolute)
#   SETEST_DIR         tools/setest (absolute)
#   SETEST_BUILD_ROOT  tools/setest/build (absolute)
#   SETEST_BUILD_DIR   $(SETEST_BUILD_ROOT)/$(BUILD)
#   SETEST_BIN_DIR     $(SETEST_BUILD_DIR)/bin
#   SETEST_OBJ_DIR     $(SETEST_BUILD_DIR)/obj
#   CC, AR, CROSS_COMPILE, PLATFORM, SHELL_KIND
#   BUILD, EXE_SUFFIX, WERROR, SANITIZE, LTO, V
#   CFLAGS, CPPFLAGS, LDFLAGS, LDLIBS
#   EXTRA_CFLAGS, EXTRA_LDFLAGS, EXTRA_LIBS
#   SAN_FLAGS, LTO_FLAGS, PLATFORM_LDFLAGS
#
# A suite derives SUITE := $(notdir $(CURDIR)) and builds its test binary at
# $(SETEST_BIN_DIR)/$(SUITE)$(EXE_SUFFIX). Suites provide all, test and clean
# and must also work when run directly from their folder. Each suite command
# runs as its own recipe line so make stops at the first failure.

BUILD          ?= release
CROSS_COMPILE  ?=
WERROR         ?=
SANITIZE       ?=
LTO            ?=
V              ?=

SETEST_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
TOP_DIR    ?= $(abspath $(SETEST_DIR)/../..)
SETEST_BUILD_ROOT ?= $(SETEST_DIR)/build

ifeq ($(OS),Windows_NT)
  PLATFORM   := Windows
  EXE_SUFFIX := .exe
else
  UNAME_S := $(shell uname -s 2>/dev/null)
  ifeq ($(UNAME_S),Darwin)
    PLATFORM   := Darwin
    EXE_SUFFIX :=
  else
    PLATFORM   := Linux
    EXE_SUFFIX :=
  endif
endif

ifeq ($(PLATFORM),Windows)
  SHELL      := cmd.exe
  SHELL_KIND := cmd
else
  SHELL_KIND := posix
endif

ifeq ($(SHELL_KIND),cmd)
  WINPATH = $(subst /,\,$(1))
  RMDIR   = if exist "$(call WINPATH,$(1))" rmdir /S /Q "$(call WINPATH,$(1))"
  ECHO_OPEN =
  ECHO_CLOSE =
  BLANK_LINE = @echo.
else
  RMDIR   = rm -rf "$(1)"
  ECHO_OPEN = "
  ECHO_CLOSE = "
  BLANK_LINE = @echo
endif

ifeq ($(origin CC),default)
  ifeq ($(PLATFORM),Darwin)
    CC := $(CROSS_COMPILE)clang
  else
    CC := $(CROSS_COMPILE)gcc
  endif
endif
ifeq ($(origin AR),default)
  AR := $(CROSS_COMPILE)ar
endif

ifeq ($(filter $(BUILD),release debug),)
  $(error BUILD must be release or debug)
endif
ifeq ($(BUILD),debug)
  OPT := -O0 -g3 -DDEBUG -fno-omit-frame-pointer
else
  OPT := -O2 -DNDEBUG
endif

WARNINGS := -Wall -Wextra -Wpedantic
ifeq ($(WERROR),1)
  WARNINGS += -Werror
endif
CFLAGS ?= -std=c17 $(OPT) $(WARNINGS)

EXTRA_CFLAGS   ?= -fdata-sections -ffunction-sections -ffreestanding -fno-builtin -fno-stack-protector
EXTRA_LDFLAGS  ?=
EXTRA_LIBS     ?=
CPPFLAGS       ?=
LDFLAGS        ?=
LDLIBS         ?=

SAN_FLAGS :=
ifeq ($(SANITIZE),1)
  ifeq ($(PLATFORM),Windows)
    $(warning SANITIZE=1 is not supported on MinGW; ignoring)
  else
    SAN_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
  endif
endif
LTO_FLAGS :=
ifeq ($(LTO),1)
  LTO_FLAGS := -flto
endif

ifeq ($(PLATFORM),Darwin)
  PLATFORM_LDFLAGS := -Wl,-dead_strip
else
  PLATFORM_LDFLAGS := -Wl,--gc-sections
endif

SETEST_BUILD_ROOT := $(patsubst %/,%,$(SETEST_BUILD_ROOT))
SETEST_BUILD_DIR  := $(SETEST_BUILD_ROOT)/$(BUILD)
SETEST_BIN_DIR    := $(SETEST_BUILD_DIR)/bin
SETEST_OBJ_DIR    := $(SETEST_BUILD_DIR)/obj

SUITES := $(sort $(patsubst %/Makefile,%,$(wildcard */Makefile)))

define NL


endef

Q := $(if $(strip $(V)),,@)

export TOP_DIR SETEST_DIR SETEST_BUILD_ROOT SETEST_BUILD_DIR SETEST_BIN_DIR SETEST_OBJ_DIR
export CC AR CROSS_COMPILE PLATFORM SHELL_KIND BUILD EXE_SUFFIX WERROR SANITIZE LTO V
export CFLAGS CPPFLAGS LDFLAGS LDLIBS EXTRA_CFLAGS EXTRA_LDFLAGS EXTRA_LIBS SAN_FLAGS LTO_FLAGS PLATFORM_LDFLAGS

.DEFAULT_GOAL := all
.SUFFIXES:

.PHONY: all test clean help

ifeq ($(strip $(SUITES)),)
ifneq ($(filter-out clean help,$(or $(MAKECMDGOALS),all)),)
$(error No test suites found under $(SETEST_DIR); add a suite directory with a Makefile)
endif
endif

all:
	$(foreach suite,$(SUITES),$(Q)$(MAKE) --no-print-directory -C $(suite) all$(NL))

test: all
	$(foreach suite,$(SUITES),$(Q)$(MAKE) --no-print-directory -C $(suite) test$(NL))

clean:
	@echo $(ECHO_OPEN)Cleaning $(SETEST_BUILD_ROOT)$(ECHO_CLOSE)
	$(foreach suite,$(SUITES),$(Q)$(MAKE) --no-print-directory -C $(suite) clean$(NL))
	@$(call RMDIR,$(SETEST_BUILD_ROOT))

help:
	@echo $(ECHO_OPEN)Seider test orchestrator$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)Usage: make TARGET VAR=value$(ECHO_CLOSE)
	$(BLANK_LINE)
	@echo $(ECHO_OPEN)Targets:$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  all            Build every test suite (default)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  test           Build and run every test suite$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  clean          Remove test build output$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  help           This message$(ECHO_CLOSE)
	$(BLANK_LINE)
	@echo $(ECHO_OPEN)Variables:$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  BUILD=release        release or debug$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CC=clang             Select a compiler$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CROSS_COMPILE=...    Cross-compiler prefix$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  WERROR=1             Treat warnings as errors$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  SANITIZE=1           Enable ASan and UBSan on Linux and macOS$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  LTO=1                Enable link-time optimization$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  V=1                  Print full commands$(ECHO_CLOSE)
