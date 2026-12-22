# SPDX-License-Identifier: Apache-2.0

# Seider library build and orchestrator
#
# Compiles .c files directly in lib/ into a static archive at
# build/<build>/lib/libseider.a, then invokes every immediate subdirectory
# that contains a Makefile (such as lib/setest). Subdirectories are not
# scanned for the libseider.a archive itself.

LIB_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
include $(abspath $(LIB_DIR)/../Makefile.config)

TOP_DIR := $(SEIDER_ROOT)
LIB_BUILD_ROOT ?= $(LIB_DIR)/build

$(eval $(call validate_build_root,LIB_BUILD_ROOT))

SOURCES := $(sort $(wildcard *.c))
HEADERS := $(sort $(wildcard *.h))
ALL_SOURCES := $(SOURCES) $(HEADERS)
SOURCE_LOCATION := in $(LIB_DIR)

override CPPFLAGS += -I. -I$(SEIDER_ROOT)/include

LIB_BUILD_DIR := $(LIB_BUILD_ROOT)/$(BUILD)
OBJ_DIR       := $(LIB_BUILD_DIR)/obj
OUT_DIR       := $(LIB_BUILD_DIR)/lib
LIB           := $(OUT_DIR)/libseider.a

OBJS := $(addprefix $(OBJ_DIR)/,$(SOURCES:.c=.o))
TARGETS := $(if $(strip $(SOURCES)),$(LIB),)
STATIC_LIB := $(LIB)
STATIC_LIB_OBJS := $(OBJS)

LIB_SUBDIRS := $(sort $(patsubst %/Makefile,%,$(wildcard */Makefile)))

include $(SEIDER_ROOT)/Makefile.build

ifeq ($(strip $(SOURCES)),)
all: no-c-sources
objs: no-c-sources
else
all: subdirs-all
objs: subdirs-objs
endif

fmt: subdirs-fmt
fmt-check: subdirs-fmt-check
lint: subdirs-lint
tags: subdirs-tags
ctags: subdirs-ctags

define delegate_subdirs
.PHONY: subdirs-$(1)
subdirs-$(1):
	$$(call run_subdirs,$(1),$$(LIB_SUBDIRS))
endef

$(foreach target,all objs fmt fmt-check lint tags ctags,$(eval $(call delegate_subdirs,$(target))))

clean:
	@echo $(ECHO_OPEN)Cleaning $(LIB_BUILD_ROOT)$(ECHO_CLOSE)
	@$(call RMDIR,$(LIB_BUILD_ROOT))
	$(call run_subdirs,clean,$(LIB_SUBDIRS))

distclean: clean

help:
	@echo $(ECHO_OPEN)Seider library build$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)Usage: make TARGET VAR=value$(ECHO_CLOSE)
	$(BLANK_LINE)
	@echo $(ECHO_OPEN)Targets:$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  all            Build libseider.a and every library subdirectory (default)$(ECHO_CLOSE)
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
