# SPDX-License-Identifier: Apache-2.0

# Seider setest library build
#
# Compiles .c files directly in this directory into a static archive at
# build/<build>/lib/libseider-setest.a. Subdirectories are not scanned.
# Headers directly in this directory are tracked through Makefile.build.

SETEST_LIB_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
include $(abspath $(SETEST_LIB_DIR)/../../Makefile.config)

TOP_DIR := $(SEIDER_ROOT)
SETEST_LIB_BUILD_ROOT ?= $(SETEST_LIB_DIR)/build

$(eval $(call validate_build_root,SETEST_LIB_BUILD_ROOT))

SOURCES := $(sort $(wildcard *.c))
HEADERS := $(sort $(wildcard *.h))
ALL_SOURCES := $(SOURCES) $(HEADERS)
SOURCE_LOCATION := in $(SETEST_LIB_DIR)

override CPPFLAGS += -I. -I$(SEIDER_ROOT)/include -I$(abspath ..)

SETEST_LIB_BUILD_DIR := $(SETEST_LIB_BUILD_ROOT)/$(BUILD)
OBJ_DIR              := $(SETEST_LIB_BUILD_DIR)/obj
OUT_DIR              := $(SETEST_LIB_BUILD_DIR)/lib
LIB                  := $(OUT_DIR)/libseider-setest.a

OBJS := $(addprefix $(OBJ_DIR)/,$(SOURCES:.c=.o))
TARGETS := $(if $(strip $(SOURCES)),$(LIB),)
STATIC_LIB := $(LIB)
STATIC_LIB_OBJS := $(OBJS)

include $(SEIDER_ROOT)/Makefile.build

ifeq ($(strip $(SOURCES)),)
all: no-c-sources
objs: no-c-sources
endif

clean:
	@echo $(ECHO_OPEN)Cleaning $(SETEST_LIB_BUILD_ROOT)$(ECHO_CLOSE)
	@$(call RMDIR,$(SETEST_LIB_BUILD_ROOT))

distclean: clean

help:
	@echo $(ECHO_OPEN)Seider setest library build$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)Usage: make TARGET VAR=value$(ECHO_CLOSE)
	$(BLANK_LINE)
	@echo $(ECHO_OPEN)Targets:$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  all            Build libseider-setest.a (default)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  objs           Compile only$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  clean          Remove build output$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  fmt            Format sources with clang-format$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  fmt-check      Verify formatting without editing$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  lint           Run clang-tidy$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  tags           Generate etags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  ctags          Generate ctags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  help           This message$(ECHO_CLOSE)
	$(BLANK_LINE)
	@echo $(ECHO_OPEN)Variables:$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  BUILD=release        release or debug$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CC=clang             Select a compiler$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CROSS_COMPILE=...    Cross-compiler prefix$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CFLAGS=...           Compiler flags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CPPFLAGS=...         Preprocessor flags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  WERROR=1             Treat warnings as errors$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  SANITIZE=1           Enable ASan and UBSan on Linux and macOS$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  LTO=1                Enable link-time optimization$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  V=1                  Print full commands$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  NODEP=yes            Disable dependency generation$(ECHO_CLOSE)

.PHONY: clean distclean help
