# AGENTS.md

The guidance for AI agents when working with the codebase in the Seider repository.

## Overview

Seider is a free, open-source, local-first security gate for AI-written code that detects security flaws and weakened guardrails, then signs a diff-scoped receipt of what was checked and skipped.
It is a single static C17 executable exposed through CLI, CI, and MCP surfaces, with optional external scanner adapters and no runtime dependencies.

## Build System and Commands

Build with GNU Make from the repository root. The Makefile supports GCC and Clang and targets Linux, macOS, and Windows (MinGW-w64). Use the Makefile instead of adding another build system or invoking the compiler directly for normal builds.

```sh
make                    # release build (default)
make debug              # debug build with symbols
make run                # build and run the executable
make clean              # remove build artifacts
make distclean          # clean plus editor tags
make fmt                # format sources with clang-format
make fmt-check          # verify formatting without editing
make lint               # run clang-tidy
make size               # show executable section sizes
make show               # print the effective build configuration
make help               # list all targets and variables
```

Useful build variables:

- `WERROR=1` treats compiler warnings as errors.
- `SANITIZE=1` enables ASan and UBSan on Linux and macOS (unsupported on MinGW, where it is ignored).
- `LTO=1` enables link-time optimization.
- `TYPE=static` or `TYPE=shared` builds a library; `MAIN_SRCS=path/to/main.c` selects the executable entry point.
- `V=1` prints full commands; `CC=clang` and `CROSS_COMPILE=...` select the toolchain.

## Code Guidelines

### Language, memory, and runtime

- Write C17 (`-std=c17`) that compiles cleanly with `-Wall -Wextra -Wpedantic` and the project's flags: `-ffreestanding`, `-fno-builtin`, `-fno-stack-protector`, `-fdata-sections`, `-ffunction-sections` (plus `-O2 -DNDEBUG` in release and `-O0 -g3 -DDEBUG -fno-omit-frame-pointer` in debug).
- The code must remain valid under `-ffreestanding` and `-fnostdlib`; do not depend on libc, the hosted C runtime, or any system library.
- Never allocate on the heap. Do not call `malloc`, `calloc`, `realloc`, `free`, `strdup`, or any wrapper/equivalent, and do not implement a heap allocator.
- Use only stack allocations and streaming/preprocessing passes over input buffers instead of dynamic memory. Do not build dynamically growing collections or other heap-backed data structures.
- Do not implement constructor/destructor lifecycle patterns using functions (for example, paired `*_init`/`*_destroy` or `*_create`/`*_free` functions). Do not use an `initialized` boolean flag (or equivalent) to gate behavior or encode lifecycle state.
- Prefer explicit, buffer-oriented functions: accept an input buffer and its length, write to a caller-provided output buffer with a capacity, and report failure through a returned status. When bytes are produced, return the count through a bytes-written out-parameter. Do not allocate output internally or hide state in globals.
- Keep analysis deterministic: identical inputs must produce identical results, ordering, and fingerprints. An unavailable input or adapter is reported as `skipped`, never `clean` or passed; never emit a `safe` verdict.
- Keep the core local-first and static: do not execute repository code, access the network by default, or upload source. Optional adapters are external binaries, not bundled code.

### Headers and includes

- Project header files (`.h`) must not include compiler or standard headers (`stdint.h`, `stddef.h`, `stdbool.h`, and others).
- All `#include` directives, whether for compiler headers or other headers, belong in `.c` source files only. Keep headers free of include dependencies.
- Use compiler-provided headers in `.c` files only when needed for freestanding types and macros; do not include or call hosted libc APIs.

### Style and changes

- Follow the repository's `.clang-format` configuration (LLVM-based, 4-space indentation, 120-column limit) and `.clang-tidy` configuration. Run `make fmt` before finishing; `make fmt-check` and `make lint` should pass when the tools are installed.
- Match surrounding naming and conventions. Keep functions and control flow simple and explicit; prefer early returns and avoid unnecessary abstraction or single-use helpers.
- Comments should explain why a decision or constraint exists, not restate what the code does. Do not mention the agent conversation or iteration history in comments, commits, or documentation.
- Keep changes focused. Do not refactor unrelated code, add unrelated dependencies, or alter generated or unrelated files. Preserve existing user changes in the working tree.
- Do not weaken, delete, disable, or suppress tests, lint rules, compiler warnings, or CI/security checks to make a change pass. Fix the root cause instead.

## Documentation

- Write project and module documentation under `doc/<module-name>/`. If a module has submodules, mirror the hierarchy with `doc/<module-name>/<submodule-name>/`.
- Use reStructuredText (`.rst`) for documentation files.
- Do not let a single `.rst` file exceed 80 lines. Split longer documentation into additional `.rst` files and link them together.
- Update documentation together with the behavior it describes.

## Validation

- Before finishing, run the relevant build and checks:
  - `make WERROR=1`
  - `make fmt-check`
  - `make lint` (when `clang-tidy` is available)
  - `make SANITIZE=1` on Linux or macOS when changing low-level parsing, buffer, or memory-handling code
- Report the commands you ran and their results. If a check could not run, state which one and why.
