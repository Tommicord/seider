# ===========================================================================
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
# ===========================================================================

# ---------------------------------------------------------------------------
# User configuration
# ---------------------------------------------------------------------------
PROGRAM        ?= seider
SRCDIRS        ?= src
BUILD          ?= release
BUILD_ROOT     ?= build
TYPE           ?= auto
INCLUDE        ?=
CROSS_COMPILE  ?=

SRCEXTS        ?= .c
HDREXTS        ?= .h
DEPTH_LIMIT    ?= 16
EXCLUDE_PATTERNS ?= $(BUILD_ROOT)/% build/% bin/% .git/% .idea/% .specs/% vendor/% third_party/% node_modules/%

EXTRA_CFLAGS   ?= -fdata-sections -ffunction-sections -ffreestanding -fno-builtin -fno-stack-protector
EXTRA_LDFLAGS  ?=
EXTRA_LIBS     ?=
EXE_LDFLAGS    ?=

NODEP          ?=
V              ?=
WERROR         ?=
SANITIZE       ?=
LTO            ?=

ETAGS          ?= etags
ETAGSFLAGS     ?=
CTAGS          ?= ctags
CTAGSFLAGS     ?=
CLANG_FORMAT   ?= clang-format
CLANG_TIDY     ?= clang-tidy

# ---------------------------------------------------------------------------
# Platform detection
# ---------------------------------------------------------------------------
ifeq ($(OS),Windows_NT)
  PLATFORM      := Windows
  EXE_SUFFIX    := .exe
  SHARED_PREFIX :=
  SHARED_SUFFIX := .dll
else
  UNAME_S := $(shell uname -s 2>/dev/null)
  ifeq ($(UNAME_S),Darwin)
    PLATFORM      := Darwin
    EXE_SUFFIX    :=
    SHARED_PREFIX := lib
    SHARED_SUFFIX := .dylib
  else
    PLATFORM      := Linux
    EXE_SUFFIX    :=
    SHARED_PREFIX := lib
    SHARED_SUFFIX := .so
  endif
endif

# Use cmd.exe on Windows and the system shell everywhere else. Forcing cmd.exe
# keeps behavior identical whether or not Git/MSYS sh.exe happens to be on
# PATH (GNU make would otherwise choose sh.exe and skip the shell for simple
# recipe lines, which breaks built-ins such as echo).
ifeq ($(PLATFORM),Windows)
  SHELL      := cmd.exe
  SHELL_KIND := cmd
else
  SHELL_KIND := posix
endif

# ---------------------------------------------------------------------------
# Shell helpers
# ---------------------------------------------------------------------------
ifeq ($(SHELL_KIND),cmd)
  WINPATH = $(subst /,\,$(1))
  MKDIR_P = mkdir "$(call WINPATH,$(patsubst %/,%,$(1)))" 2>NUL & exit /b 0
  RMDIR   = if exist "$(call WINPATH,$(1))" rmdir /S /Q "$(call WINPATH,$(1))"
  RM_FILES = del /Q /F $(foreach f,$(1),"$(call WINPATH,$(f))") 2>NUL & exit /b 0
  RUN_CMD = "$(call WINPATH,$(BIN))"
  HAVE_CLANG_FORMAT := $(shell where clang-format >NUL 2>NUL && echo yes)
  HAVE_CLANG_TIDY   := $(shell where clang-tidy >NUL 2>NUL && echo yes)
  HAVE_ETAGS        := $(shell where etags >NUL 2>NUL && echo yes)
  HAVE_CTAGS        := $(shell where ctags >NUL 2>NUL && echo yes)
  BLANK_LINE         = @echo.
  ECHO_OPEN          =
  ECHO_CLOSE         =
else
  MKDIR_P = mkdir -p "$(1)"
  RMDIR   = rm -rf "$(1)"
  RM_FILES = rm -f $(1)
  RUN_CMD = ./$(BIN)
  HAVE_CLANG_FORMAT := $(shell command -v clang-format >/dev/null 2>&1 && echo yes)
  HAVE_CLANG_TIDY   := $(shell command -v clang-tidy >/dev/null 2>&1 && echo yes)
  HAVE_ETAGS        := $(shell command -v etags >/dev/null 2>&1 && echo yes)
  HAVE_CTAGS        := $(shell command -v ctags >/dev/null 2>&1 && echo yes)
  BLANK_LINE         = @echo
  ECHO_OPEN          = "
  ECHO_CLOSE         = "
endif

# ---------------------------------------------------------------------------
# Compiler defaults
# ---------------------------------------------------------------------------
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

# ---------------------------------------------------------------------------
# Build mode and warning flags
# ---------------------------------------------------------------------------
BUILD_ROOT := $(patsubst %/,%,$(BUILD_ROOT))

ifeq ($(strip $(BUILD_ROOT)),)
  $(error BUILD_ROOT must not be empty)
endif
ifneq ($(filter-out . .. /,$(BUILD_ROOT)),$(BUILD_ROOT))
  $(error BUILD_ROOT must be a dedicated directory, not $(BUILD_ROOT))
endif
ifneq ($(findstring ..,$(BUILD_ROOT)),)
  $(error BUILD_ROOT must not contain ..)
endif
ifeq ($(abspath $(BUILD_ROOT)),$(CURDIR))
  $(error BUILD_ROOT must not be the project root)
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

ifeq ($(SANITIZE),1)
  ifeq ($(PLATFORM),Windows)
    $(warning SANITIZE=1 is not supported on MinGW; ignoring)
  else
    SAN_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
  endif
endif
ifeq ($(LTO),1)
  LTO_FLAGS := -flto
endif

ifeq ($(PLATFORM),Darwin)
  PLATFORM_LDFLAGS := -Wl,-dead_strip
else
  PLATFORM_LDFLAGS := -Wl,--gc-sections
endif

# ---------------------------------------------------------------------------
# Recursive source discovery
# ---------------------------------------------------------------------------
# rwildcard(root, pattern) returns matching files at any depth. The depth
# limit prevents pathological trees or symlink loops from hanging make.
rwildcard = $(call rwildcard_d,$(1),$(2),)
rwildcard_d = $(foreach d,$(wildcard $(1)*),\
  $(if $(wildcard $(d)/.),\
    $(if $(filter $(DEPTH_LIMIT),$(words $(3))),,$(call rwildcard_d,$(d)/,$(2),$(3) x)),)\
  $(filter $(subst *,%,$(2)),$(d)))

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
RAW := $(sort $(filter-out $(EXCLUDE_PATTERNS),$(RAW)))

SOURCES := $(sort $(foreach ext,$(SRCEXTS),$(filter %$(ext),$(RAW))))
HEADERS := $(sort $(foreach ext,$(HDREXTS),$(filter %$(ext),$(RAW))))

TOP_DIRS := $(sort $(foreach f,$(SOURCES) $(HEADERS),$(firstword $(subst /, ,$(f)))))
TOP_DIRS := $(foreach d,$(TOP_DIRS),$(if $(wildcard $(d)/.),$(d)))
INCLUDE_DIRS := $(sort $(SRC_ROOTS) $(TOP_DIRS) $(dir $(HEADERS)) $(wildcard include))
override CPPFLAGS += $(addprefix -I,$(INCLUDE_DIRS))
ifneq ($(strip $(INCLUDE)),)
  override CPPFLAGS += $(addprefix -I,$(INCLUDE))
endif

# ---------------------------------------------------------------------------
# Entry point detection
# ---------------------------------------------------------------------------
DEFAULT_MAIN := $(firstword $(wildcard $(addsuffix /main.c,$(SRC_ROOTS))))

MAIN_RE_WIN   := \<main[ (]
MAIN_RE_POSIX := (^|[[:space:]])(int|void)[[:space:]]+main[[:space:]]*[(]
normalize_paths = $(patsubst ./%,%,$(strip $(subst ",,$(subst \,/,$(1)))))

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

# ---------------------------------------------------------------------------
# Target type
# ---------------------------------------------------------------------------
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

# ---------------------------------------------------------------------------
# Output paths
# ---------------------------------------------------------------------------
OBJDIR := $(BUILD_ROOT)/$(BUILD)/obj/$(TYPE)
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

OBJS          := $(addprefix $(OBJDIR)/,$(SOURCES:.c=.o))
MAIN_OBJS     := $(addprefix $(OBJDIR)/,$(MAIN_SRCS:.c=.o))
MAIN_ALL_SRCS := $(sort $(DETECTED_MAINS) $(MAIN_SRCS))
MAIN_ALL_OBJS := $(addprefix $(OBJDIR)/,$(MAIN_ALL_SRCS:.c=.o))
COMMON_OBJS   := $(filter-out $(MAIN_ALL_OBJS),$(OBJS))

# ---------------------------------------------------------------------------
# Dependency generation
# ---------------------------------------------------------------------------
ifeq ($(NODEP),yes)
  DEPFLAGS :=
  DEPS     :=
else
  DEPFLAGS = -MMD -MP -MF $(@:.o=.d) -MT $@
  DEPS     := $(OBJS:.o=.d)
endif

# ---------------------------------------------------------------------------
# Targets to build
# ---------------------------------------------------------------------------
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

# ---------------------------------------------------------------------------
# Compile and link flags
# ---------------------------------------------------------------------------
COMPILE_FLAGS = $(CFLAGS) $(EXTRA_CFLAGS) $(TYPE_CFLAGS) $(SAN_FLAGS) $(LTO_FLAGS) $(CPPFLAGS)
LINK_FLAGS    = $(CFLAGS) $(EXTRA_CFLAGS) $(SAN_FLAGS) $(LTO_FLAGS) $(LDFLAGS) $(PLATFORM_LDFLAGS) $(EXTRA_LDFLAGS)
LINK_LIBS     = $(EXTRA_LIBS) $(LDLIBS)
ALL_SOURCES   := $(SOURCES) $(HEADERS)

Q := $(if $(strip $(V)),,@)

# ---------------------------------------------------------------------------
# Rules
# ---------------------------------------------------------------------------
.DEFAULT_GOAL := all
.SUFFIXES:
.DELETE_ON_ERROR:

.PHONY: all objs run clean distclean help show tags ctags fmt fmt-check lint \
        debug release size check-main check-lib

$(OBJDIR)/%.o: %.c
	@-$(call MKDIR_P,$(dir $@))
	$(Q)$(CC) $(COMPILE_FLAGS) $(DEPFLAGS) -c $< -o $@

$(BIN): $(MAIN_OBJS) $(COMMON_OBJS)
	@-$(call MKDIR_P,$(dir $@))
	$(Q)$(CC) $(LINK_FLAGS) $^ -o $@ $(EXE_LDFLAGS) $(LINK_LIBS)
	@echo $(ECHO_OPEN)Built $@$(ECHO_CLOSE)

ifneq ($(strip $(LIB)),)
$(LIB): $(COMMON_OBJS)
	@-$(call MKDIR_P,$(dir $@))
ifeq ($(TYPE),static)
	$(Q)$(AR) rcs $@ $^
else
	$(Q)$(CC) $(SHARED_LDFLAGS) $(LINK_FLAGS) $^ -o $@ $(LINK_LIBS)
endif
	@echo $(ECHO_OPEN)Built $@$(ECHO_CLOSE)
endif

all: $(TARGETS)
ifeq ($(strip $(SOURCES)),)
	@echo $(ECHO_OPEN)No .c sources found under $(SRCDIRS).$(ECHO_CLOSE)
endif

objs: $(OBJS)
ifeq ($(strip $(SOURCES)),)
	@echo $(ECHO_OPEN)No .c sources found under $(SRCDIRS).$(ECHO_CLOSE)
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

distclean: clean
	@-$(call RM_FILES,TAGS tags)

tags:
ifeq ($(strip $(ALL_SOURCES)),)
	@echo $(ECHO_OPEN)No sources or headers found.$(ECHO_CLOSE)
else ifeq ($(strip $(HAVE_ETAGS)),)
	@echo $(ECHO_OPEN)etags not found. Install Emacs or add etags to PATH.$(ECHO_CLOSE)
	@exit 1
else
	$(Q)$(ETAGS) $(ETAGSFLAGS) $(ALL_SOURCES)
endif

ctags:
ifeq ($(strip $(ALL_SOURCES)),)
	@echo $(ECHO_OPEN)No sources or headers found.$(ECHO_CLOSE)
else ifeq ($(strip $(HAVE_CTAGS)),)
	@echo $(ECHO_OPEN)ctags not found. Install Universal Ctags or add ctags to PATH.$(ECHO_CLOSE)
	@exit 1
else
	$(Q)$(CTAGS) $(CTAGSFLAGS) $(ALL_SOURCES)
endif

fmt:
ifeq ($(strip $(SOURCES)$(HEADERS)),)
	@echo $(ECHO_OPEN)No sources or headers found.$(ECHO_CLOSE)
else ifeq ($(strip $(HAVE_CLANG_FORMAT)),)
	@echo $(ECHO_OPEN)clang-format not found. Install LLVM and add it to PATH.$(ECHO_CLOSE)
	@exit 1
else
	$(Q)$(CLANG_FORMAT) -i $(SOURCES) $(HEADERS)
endif

fmt-check:
ifeq ($(strip $(SOURCES)$(HEADERS)),)
	@echo $(ECHO_OPEN)No sources or headers found.$(ECHO_CLOSE)
else ifeq ($(strip $(HAVE_CLANG_FORMAT)),)
	@echo $(ECHO_OPEN)clang-format not found. Install LLVM and add it to PATH.$(ECHO_CLOSE)
	@exit 1
else
	$(Q)$(CLANG_FORMAT) --dry-run --Werror $(SOURCES) $(HEADERS)
endif

lint:
ifeq ($(strip $(SOURCES)),)
	@echo $(ECHO_OPEN)No sources found.$(ECHO_CLOSE)
else ifeq ($(strip $(HAVE_CLANG_TIDY)),)
	@echo $(ECHO_OPEN)clang-tidy not found. Install LLVM and add it to PATH.$(ECHO_CLOSE)
	@exit 1
else
	$(Q)$(CLANG_TIDY) $(SOURCES) -- $(COMPILE_FLAGS)
endif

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

# ---------------------------------------------------------------------------
# Generated dependencies
# ---------------------------------------------------------------------------
ifneq ($(strip $(DEPS)),)
-include $(DEPS)
endif
