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

SETEST_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
include $(abspath $(SETEST_DIR)/../../Makefile.config)

TOP_DIR ?= $(SEIDER_ROOT)
SETEST_BUILD_ROOT ?= $(SETEST_DIR)/build

$(eval $(call validate_build_root,SETEST_BUILD_ROOT))

SETEST_BUILD_DIR  := $(SETEST_BUILD_ROOT)/$(BUILD)
SETEST_BIN_DIR    := $(SETEST_BUILD_DIR)/bin
SETEST_OBJ_DIR    := $(SETEST_BUILD_DIR)/obj

SUITES := $(sort $(patsubst %/Makefile,%,$(wildcard */Makefile)))

export TOP_DIR SETEST_DIR SETEST_BUILD_ROOT SETEST_BUILD_DIR SETEST_BIN_DIR SETEST_OBJ_DIR
export CC AR CROSS_COMPILE PLATFORM SHELL_KIND BUILD EXE_SUFFIX WERROR SANITIZE LTO V
export CFLAGS CPPFLAGS LDFLAGS LDLIBS EXTRA_CFLAGS EXTRA_LDFLAGS EXTRA_LIBS SAN_FLAGS LTO_FLAGS PLATFORM_LDFLAGS

.PHONY: all test clean help

ifeq ($(strip $(SUITES)),)
ifneq ($(filter-out clean help,$(or $(MAKECMDGOALS),all)),)
$(error No test suites found under $(SETEST_DIR); add a suite directory with a Makefile)
endif
endif

all:
	$(call run_subdirs,all,$(SUITES))

test: all
	$(call run_subdirs,test,$(SUITES))

clean:
	@echo $(ECHO_OPEN)Cleaning $(SETEST_BUILD_ROOT)$(ECHO_CLOSE)
	$(call run_subdirs,clean,$(SUITES))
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
