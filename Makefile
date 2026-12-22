# SPDX-License-Identifier: Apache-2.0

# Seider build system
#
# Portable C build for Linux, macOS and Windows (MinGW-w64), with GCC or
# Clang. Windows builds use cmd.exe; Linux and macOS use the system shell.
#
# Quick start:
#   make                 release build
#   make debug           debug build
#   make run             build and run
#   make TYPE=static     static library
#   make help            all targets and variables
#
# Layout:
#   build/<build>/obj/<type>/...   object files and dependency files
#   build/<build>/bin/...          executables
#   build/<build>/lib/...          static and shared libraries

PROGRAM        ?= seider
SRCDIRS        ?= src
BUILD_ROOT     ?= build
TYPE           ?= auto

SRCEXTS        ?= .c
HDREXTS        ?= .h
EXCLUDE_PATTERNS ?= $(BUILD_ROOT)/% build/% bin/% .git/% .idea/% .specs/% vendor/% third_party/% node_modules/% tools/%
EXE_LDFLAGS    ?=

SEIDER_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
include $(SEIDER_DIR)/Makefile.config

$(eval $(call validate_build_root,BUILD_ROOT))

ifeq ($(strip $(SRCDIRS)),)
  SRC_ROOTS := .
else
  SRC_ROOTS := $(patsubst %/,%,$(SRCDIRS))
endif
SCAN_DIRS := $(addsuffix /,$(SRC_ROOTS))

ALL_EXTS := $(addprefix *,$(SRCEXTS) $(HDREXTS))
RAW := $(sort $(foreach d,$(SCAN_DIRS),$(call rwildcard,$(d),$(ALL_EXTS))))
RAW := $(subst \,/,$(RAW))
RAW := $(patsubst ./%,%,$(RAW))
RAW := $(sort $(filter-out $(EXCLUDE_PATTERNS) tools/%,$(RAW)))

SOURCES := $(sort $(foreach ext,$(SRCEXTS),$(filter %$(ext),$(RAW))))
HEADERS := $(sort $(foreach ext,$(HDREXTS),$(filter %$(ext),$(RAW))))

TOP_DIRS := $(sort $(foreach f,$(SOURCES) $(HEADERS),$(firstword $(subst /, ,$(f)))))
TOP_DIRS := $(foreach d,$(TOP_DIRS),$(if $(wildcard $(d)/.),$(d)))
INCLUDE_DIRS := $(sort $(SRC_ROOTS) $(TOP_DIRS) $(dir $(HEADERS)) $(wildcard include))
override CPPFLAGS += $(addprefix -I,$(INCLUDE_DIRS))

DEFAULT_MAIN := $(firstword $(wildcard $(addsuffix /main.c,$(SRC_ROOTS))))

MAIN_RE_WIN   := \<main[ (]
MAIN_RE_POSIX := (^|[[:space:]])(int|void)[[:space:]]+main[[:space:]]*[(]

DETECTED_MAINS :=
ifneq ($(strip $(SOURCES)),)
  ifeq ($(SHELL_KIND),cmd)
    DETECTED_MAINS := $(shell findstr /M /R /C:"$(MAIN_RE_WIN)" $(foreach f,$(SOURCES),"$(call WINPATH,$(f))") 2>NUL)
  else
    DETECTED_MAINS := $(shell grep -lE '$(MAIN_RE_POSIX)' $(SOURCES) 2>/dev/null)
  endif
endif
DETECTED_MAINS := $(sort $(call normalize_paths,$(DETECTED_MAINS)) $(call normalize_paths,$(DEFAULT_MAIN)))

ifeq ($(strip $(MAIN_SRCS)),)
  MAIN_SRCS := $(DETECTED_MAINS)
endif
MAIN_SRCS := $(call normalize_paths,$(MAIN_SRCS))
MAIN_INVALID := $(if $(strip $(MAIN_SRCS)),$(if $(filter-out $(DETECTED_MAINS),$(MAIN_SRCS)),1),)

TYPE := $(strip $(TYPE))
ifeq ($(filter $(TYPE),auto exe static shared),)
  $(error TYPE must be auto, exe, static or shared)
endif
ifeq ($(TYPE),auto)
  ifneq ($(strip $(MAIN_SRCS)),)
    TYPE := exe
  else ifneq ($(strip $(SOURCES)),)
    TYPE := shared
  else
    TYPE := exe
  endif
endif

OBJ_DIR := $(BUILD_ROOT)/$(BUILD)/obj/$(TYPE)
BINDIR := $(BUILD_ROOT)/$(BUILD)/bin
LIBDIR := $(BUILD_ROOT)/$(BUILD)/lib
BIN    := $(BINDIR)/$(PROGRAM)$(EXE_SUFFIX)

ifeq ($(TYPE),static)
  LIB := $(LIBDIR)/lib$(PROGRAM).a
else ifeq ($(TYPE),shared)
  LIB := $(LIBDIR)/$(SHARED_PREFIX)$(PROGRAM)$(SHARED_SUFFIX)
else
  LIB :=
endif

ifeq ($(TYPE),shared)
  ifeq ($(PLATFORM),Windows)
    IMPLIB          := $(LIBDIR)/lib$(PROGRAM).dll.a
    SHARED_LDFLAGS  := -shared -Wl,--export-all-symbols -Wl,--out-implib,$(IMPLIB)
  else ifeq ($(PLATFORM),Darwin)
    IMPLIB          :=
    SHARED_LDFLAGS  := -dynamiclib
    TYPE_CFLAGS     := -fPIC
  else
    IMPLIB          :=
    SHARED_LDFLAGS  := -shared
    TYPE_CFLAGS     := -fPIC
  endif
else
  IMPLIB         :=
  SHARED_LDFLAGS :=
  TYPE_CFLAGS    :=
endif

OBJS          := $(addprefix $(OBJ_DIR)/,$(SOURCES:.c=.o))
MAIN_OBJS     := $(addprefix $(OBJ_DIR)/,$(MAIN_SRCS:.c=.o))
MAIN_ALL_SRCS := $(sort $(DETECTED_MAINS) $(MAIN_SRCS))
MAIN_ALL_OBJS := $(addprefix $(OBJ_DIR)/,$(MAIN_ALL_SRCS:.c=.o))
COMMON_OBJS   := $(filter-out $(MAIN_ALL_OBJS),$(OBJS))

ifeq ($(strip $(SOURCES)),)
  TARGETS :=
else ifeq ($(TYPE),exe)
  ifeq ($(words $(MAIN_SRCS)),1)
    ifeq ($(strip $(MAIN_INVALID)),1)
      TARGETS := check-main
    else
      TARGETS := $(BIN)
    endif
  else
    TARGETS := check-main
  endif
else
  ifeq ($(strip $(COMMON_OBJS)),)
    TARGETS := check-lib
  else
    TARGETS := $(LIB)
  endif
endif

LINK_FLAGS    = $(CFLAGS) $(EXTRA_CFLAGS) $(SAN_FLAGS) $(LTO_FLAGS) $(LDFLAGS) $(PLATFORM_LDFLAGS) $(EXTRA_LDFLAGS)
LINK_LIBS     = $(EXTRA_LIBS) $(LDLIBS)
ALL_SOURCES   := $(SOURCES) $(HEADERS)
SOURCE_LOCATION := under $(SRCDIRS)

ifeq ($(TYPE),static)
  STATIC_LIB := $(LIB)
  STATIC_LIB_OBJS := $(COMMON_OBJS)
endif

SETEST_DIR := tools/setest
LIBS_DIR := lib
TOOLS_DIRS := $(sort $(patsubst tools/%/Makefile,%,$(wildcard tools/*/Makefile)))

include $(SEIDER_ROOT)/Makefile.build

.PHONY: all objs run clean distclean help show tags ctags fmt fmt-check lint \
        debug release size check-main check-lib test libs tools

$(BIN): $(MAIN_OBJS) $(COMMON_OBJS)
	@-$(call MKDIR_P,$(dir $@))
	$(Q)$(CC) $(LINK_FLAGS) $^ -o $@ $(EXE_LDFLAGS) $(LINK_LIBS)
	@echo $(ECHO_OPEN)Built $@$(ECHO_CLOSE)

ifeq ($(TYPE),shared)
$(LIB): $(COMMON_OBJS)
	@-$(call MKDIR_P,$(dir $@))
	$(Q)$(CC) $(SHARED_LDFLAGS) $(LINK_FLAGS) $^ -o $@ $(LINK_LIBS)
	@echo $(ECHO_OPEN)Built $@$(ECHO_CLOSE)
endif

ifeq ($(strip $(SOURCES)),)
all: no-c-sources
objs: no-c-sources
endif

run: all
ifeq ($(strip $(SOURCES)),)
	@echo $(ECHO_OPEN)Nothing to run.$(ECHO_CLOSE)
else ifeq ($(TYPE),exe)
	@echo $(ECHO_OPEN)Running $(BIN)$(ECHO_CLOSE)
	@$(RUN_CMD)
else
	@echo $(ECHO_OPEN)TYPE=$(TYPE) does not produce an executable.$(ECHO_CLOSE)
endif

clean:
	@echo $(ECHO_OPEN)Cleaning $(BUILD_ROOT)$(ECHO_CLOSE)
	@$(call RMDIR,$(BUILD_ROOT))
ifneq ($(wildcard $(SETEST_DIR)/Makefile),)
	@$(MAKE) --no-print-directory -C $(SETEST_DIR) clean
endif
ifneq ($(wildcard $(LIBS_DIR)/Makefile),)
	@$(MAKE) --no-print-directory -C $(LIBS_DIR) clean
endif

test:
	@$(MAKE) --no-print-directory -C $(SETEST_DIR) test

libs:
ifneq ($(wildcard $(LIBS_DIR)/Makefile),)
	@$(MAKE) --no-print-directory -C $(LIBS_DIR) all
else
	@echo $(ECHO_OPEN)ERROR: $(LIBS_DIR)/Makefile not found.$(ECHO_CLOSE)
	@exit 1
endif

tools:
ifeq ($(strip $(TOOLS_DIRS)),)
	@echo $(ECHO_OPEN)ERROR: no tool subdirectories with a Makefile found under tools/.$(ECHO_CLOSE)
	@exit 1
else
	$(foreach dir,$(TOOLS_DIRS),$(Q)$(MAKE) --no-print-directory -C tools/$(dir)$(NL))
endif

distclean: clean
	@-$(call RM_FILES,TAGS tags)

debug:
	@$(MAKE) --no-print-directory BUILD=debug

release:
	@$(MAKE) --no-print-directory BUILD=release

size: all
ifeq ($(strip $(SOURCES)),)
	@echo $(ECHO_OPEN)Nothing to size.$(ECHO_CLOSE)
else ifeq ($(TYPE),exe)
	@size $(BIN)
else
	@echo $(ECHO_OPEN)TYPE=$(TYPE) does not produce an executable.$(ECHO_CLOSE)
endif

check-main:
ifeq ($(strip $(MAIN_SRCS)),)
	@echo $(ECHO_OPEN)ERROR: no main function found under $(SRCDIRS).$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)Set MAIN_SRCS=path/to/main.c or use TYPE=static or TYPE=shared.$(ECHO_CLOSE)
	@exit 1
else ifeq ($(strip $(MAIN_INVALID)),1)
	@echo $(ECHO_OPEN)ERROR: MAIN_SRCS=$(MAIN_SRCS) does not define a main function.$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)Check the path and signature, or use TYPE=static or TYPE=shared.$(ECHO_CLOSE)
	@exit 1
else ifeq ($(words $(MAIN_SRCS)),1)
	@echo $(ECHO_OPEN)MAIN_SRCS=$(MAIN_SRCS) is a valid entry point.$(ECHO_CLOSE)
else
	@echo $(ECHO_OPEN)ERROR: multiple main functions found: $(MAIN_SRCS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)Set MAIN_SRCS=path/to/main.c to choose one.$(ECHO_CLOSE)
	@exit 1
endif

check-lib:
	@echo $(ECHO_OPEN)ERROR: no library objects to archive.$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)Add non-main sources or use TYPE=exe.$(ECHO_CLOSE)
	@exit 1

help:
	@echo $(ECHO_OPEN)Seider build system$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)Usage: make TARGET VAR=value$(ECHO_CLOSE)
	$(BLANK_LINE)
	@echo $(ECHO_OPEN)Targets:$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  all            Build release binaries (default)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  debug          Build with debug symbols$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  release        Build optimized binaries$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  objs           Compile only$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  run            Build and run the executable$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  size           Show executable section sizes$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  test           Build and run all test suites$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  libs           Build libraries under lib/$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  tools          Run every tool subdirectory Makefile$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  clean          Remove build artifacts$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  distclean      clean plus editor tags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  fmt            Format sources with clang-format$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  fmt-check      Verify formatting without editing$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  lint           Run clang-tidy$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  tags           Generate etags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  ctags          Generate ctags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  show           Print effective configuration$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  help           This message$(ECHO_CLOSE)
	$(BLANK_LINE)
	@echo $(ECHO_OPEN)Variables:$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  PROGRAM=name         Output name, default seider$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  SRCDIRS=src lib      Source roots, default src$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  BUILD=release        release or debug$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  TYPE=auto            auto, exe, static or shared$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  MAIN_SRCS=path       Choose the entry point$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CC=clang             Select a compiler$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CFLAGS=...           Compiler flags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CPPFLAGS=...         Preprocessor flags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  LDFLAGS=...          Linker flags$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  LDLIBS=...           Libraries to link$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  CROSS_COMPILE=...    Cross-compiler prefix$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  V=1                  Print full commands$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  NODEP=yes            Disable dependency generation$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  WERROR=1             Treat warnings as errors$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  SANITIZE=1           Enable ASan and UBSan on Linux and macOS$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  LTO=1                Enable link-time optimization$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)  EXE_LDFLAGS=-s       Strip the executable$(ECHO_CLOSE)
	$(BLANK_LINE)
	@echo $(ECHO_OPEN)Windows note: builds use cmd.exe and need no POSIX shell.$(ECHO_CLOSE)

show:
	@echo $(ECHO_OPEN)PROGRAM: $(PROGRAM)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)PLATFORM: $(PLATFORM)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)SHELL: $(SHELL_KIND)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)BUILD: $(BUILD)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)TYPE: $(TYPE)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)SRCDIRS: $(SRC_ROOTS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)SOURCES: $(SOURCES)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)HEADERS: $(HEADERS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)MAIN_SRCS: $(MAIN_SRCS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)OBJS: $(OBJS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)BIN: $(BIN)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)LIB: $(LIB)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)CC: $(CC)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)AR: $(AR)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)CFLAGS: $(CFLAGS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)CPPFLAGS: $(CPPFLAGS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)LDFLAGS: $(LDFLAGS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)EXTRA_CFLAGS: $(EXTRA_CFLAGS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)EXTRA_LDFLAGS: $(EXTRA_LDFLAGS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)LDLIBS: $(LDLIBS)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)CLANG_FORMAT: $(if $(HAVE_CLANG_FORMAT),yes,no)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)CLANG_TIDY: $(if $(HAVE_CLANG_TIDY),yes,no)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)ETAGS: $(if $(HAVE_ETAGS),yes,no)$(ECHO_CLOSE)
	@echo $(ECHO_OPEN)CTAGS: $(if $(HAVE_CTAGS),yes,no)$(ECHO_CLOSE)
