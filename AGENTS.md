# AGENTS.md

## Overview

Seider is a free, open-source, local-first security gate for AI-written code. It detects security flaws and weakened guardrails, then signs a
diff-scoped receipt of what was checked and skipped. It ships as a single static C17 executable with no runtime dependencies and is exposed through
CLI, CI, and MCP surfaces, with optional adapters that invoke external scanners when configured.

One rule sits underneath the product and therefore underneath this file: the author of the code cannot be the auditor. It is why analysis stays
deterministic, why an unavailable check is reported as `skipped` rather than `clean`, and why nothing may quietly weaken a guardrail to make a change
pass.

## How to work in this repository

Read the relevant code and documentation before changing anything, and prefer extending an existing logical component over adding a new file. Make the
smallest coherent change that fully solves the task: keep the tree buildable, and leave speculative features, drive-by refactors, unrelated cleanup,
reformatted untouched files, debug logging, and commented-out code out of the diff. Preserve any changes already present in the working tree, and
match the conventions around you rather than importing habits from other projects. Do not assume tooling, test frameworks, or workflows that the
repository does not visibly use.

Stop and ask before proceeding when any of these is true:

1. The requirement is ambiguous, or the requested work conflicts with the rules in this file.
2. The change would add a dependency or alter a public contract.
3. The change would weaken a test, a lint rule, a compiler warning, or a CI or security check.

Guessing is worse than pausing here. A wrong guess in this codebase produces a plausible-looking gate that certifies nothing.

## Non-negotiables

These constraints are what make the product what it is. They are not style preferences, and none of them bends to make a task pass.

| Constraint             | What it means in practice                                                                                                                                                    |
| ---------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Freestanding C17       | Builds under `-ffreestanding` and `-fnostdlib`: no libc, hosted runtime, or system library, and no hosted functions like `memcpy`, `memset`, `strlen`, `printf`, or `qsort`. |
| No heap                | No `malloc`, `calloc`, `realloc`, `free`, `strdup`, or any wrapper, and no hand-written allocator. Work from stack storage and streaming passes over the input buffer.       |
| Deterministic analysis | Same inputs yield identical results, ordering, and fingerprints. An unavailable input or adapter is `skipped`, never `clean` or passed; nothing emits a `safe` verdict.      |
| Local-first and static | The core does not execute repository code, access the network by default, or upload source. Adapters stay external binaries, invoked only when configured, never bundled.    |

Guardrails stay intact. Tests, baselines, suppressions, scanner configuration, lint rules, compiler warnings, and CI or security checks are never
deleted, weakened, disabled, or bypassed to make a change appear to pass; fix the root cause instead.

Secrets deserve their own paragraph because they leak through fixtures and help text as often as through source. Never commit or hardcode a
credential, API key, token, private key, or real customer data, and never print or paste a secret value into chat, logs, error messages, test output,
commits, or documentation. Use obvious placeholders in examples and fixtures, redact sensitive-looking values when sharing command output, and when a
required secret is missing, ask for it instead of inventing one that looks real.

## Build, format, and checks

Build with GNU Make from the repository root. The Makefile supports GCC and Clang and targets Linux, macOS, and Windows (MinGW-w64). Use the Makefile
instead of adding another build system or invoking the compiler directly for normal builds. Run `make help` for all targets and variables, and
`make show` to inspect the detected platform, sources, and effective flags.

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

Compiler flags belong to the Makefile, not to a local invocation: C17 with `-Wall -Wextra -Wpedantic`, plus
`-ffreestanding -fno-builtin -fno-stack-protector -fdata-sections -ffunction-sections`, `-O2 -DNDEBUG` in release, and
`-O0 -g3 -DDEBUG -fno-omit-frame-pointer` in debug. If a build needs different flags, change the Makefile rather than passing them by hand.

| Variable                        | Effect                                                      |
| ------------------------------- | ----------------------------------------------------------- |
| `WERROR=1`                      | Treat compiler warnings as errors.                          |
| `SANITIZE=1`                    | Enable ASan and UBSan on Linux and macOS; ignored on MinGW. |
| `LTO=1`                         | Enable link-time optimization.                              |
| `TYPE=static`, `TYPE=shared`    | Build a library instead of the executable.                  |
| `MAIN_SRCS=path/to/main.c`      | Select the executable entry point.                          |
| `V=1`                           | Print full commands.                                        |
| `CC=clang`, `CROSS_COMPILE=...` | Select the toolchain.                                       |

## Writing C

The code must stay valid under `-ffreestanding` and portable across GCC and Clang on Linux, macOS, and Windows (MinGW-w64). Write standard C17 only:
no compiler extensions, no POSIX-only behavior, no typedef struct/enum/union, and no undefined behavior. Header files guards must start and end with double underscore
for preventing collisions.

### Memory and buffers

Use stack storage only, and bound it deliberately: no unbounded recursion, no large stack objects, and no variable-length arrays. Rather than
accumulate a growing collection, make streaming or preprocessing passes over the input buffer. Do not implement constructor/destructor pairs such as
`*_init`/`*_destroy` or `*_create`/`*_free`, and do not gate behavior on an `initialized` flag or any equivalent lifecycle state.

Prefer explicit, buffer-oriented functions: take an input buffer and its length, write into a caller-provided output buffer with a capacity, and
report failure through a returned status. When a function produces bytes, return the count through a bytes-written out-parameter. Do not allocate
output internally, and do not hide state in globals.

### Errors and status

Every fallible operation is handled explicitly. Discarding an error, or downgrading it to a warning, destroys the only signal the caller has, so
propagate the status unless this layer can recover meaningfully. Core and library code reports failure through return values: never `abort`, `exit`,
or `assert` on untrusted input, and only the program entry point translates a final status into a process exit code.

Validate at boundaries. Check pointers, lengths, capacities, and indexes, guard size arithmetic against overflow, and reject malformed or truncated
input without reading or writing out of bounds. Never truncate output silently: return an error and document the written-length contract instead.
Avoid undefined behavior of every kind, including uninitialized reads, out-of-bounds access, signed integer overflow, invalid pointer arithmetic, and
strict-aliasing violations.

### Headers

Project headers stay free of include dependencies. A `.h` file must not include compiler or standard headers such as `stdint.h`, `stddef.h`, or
`stdbool.h`, only allowed including project headers, and every `#include` directive belongs in a `.c` file. In a `.c` file, include a compiler-provided header only when the freestanding
types or macros it provides are actually needed, and never include or call a hosted libc API.

### Style and comments

Match the surrounding naming and conventions, use descriptive names and full words rather than cryptic abbreviations, and keep functions and control
flow simple and explicit. Prefer early returns, and skip abstractions or single-use helpers that make the code harder to follow than the code they
replace. Macros in SCREAMING_SNAKE_CASE, everything else (including file names) in snake_case

Comments explain the non-obvious _why_: invariants, ordering constraints, or temporary workarounds. Do not restate what the code does, narrate change
history, or mention the agent conversation or iteration history in comments, commits, or documentation.

Formatting is not a matter of taste here. `.clang-format` (LLVM-based, 4-space indent, 120 columns) and `.clang-tidy` define the result, and
`make fmt` produces it. Run `make fmt` before finishing; `make fmt-check` and `make lint` should pass wherever those tools are installed. Never
hand-edit a generated file: change the source or the generator and regenerate it with the established command.

## Dependencies and licensing

Standard C17 and project-local code come before any third-party library, and a dependency is added only when the task requires it and the user has
explicitly agreed. The shipped binary stays self-contained: no runtime dependencies, no bundled external scanners, and nothing fetched or uploaded at
runtime, with adapters remaining external binaries.

Licensing is a distribution constraint, not a formality. Do not introduce GPL, LGPL, AGPL, or other non-free components into the distributed binary,
do not copy external code without verifying that its license is compatible, and preserve any notices that license requires. Contributions are accepted
under Apache-2.0.

Every C source and header file and every Makefile begins with an SPDX license identifier for the project license. Check `LICENSE` first and use
the license it declares: the project is currently Apache-2.0, so C sources and headers start with `/* SPDX-License-Identifier: Apache-2.0 */` and
Makefiles with `# SPDX-License-Identifier: Apache-2.0`. This includes tests and tools; never add an identifier that disagrees with `LICENSE`.

## Documentation

Documentation lives under `doc/<module>/`, in reStructuredText, and mirrors submodules with `doc/<module>/<submodule>/`. Each module folder has an
`index.rst` that links every page in it, and each page covers one topic in 80 lines or fewer; when a page outgrows that, split it and link the parts
rather than letting it sprawl. Use valid headings, links, and code blocks.

`doc/` is the only home for project and module documentation, and it describes behavior that exists. Do not add a new top-level Markdown file for a
design note or a guide, and do not document a CLI flag, configuration key, or finding that has not been implemented; the README's status section is
the current contract. Root files (`README.md`, `AGENTS.md`, `CODE_OF_CONDUCT.md`) stay Markdown, so the reStructuredText rule applies to `doc/` only.

Document what a reader cannot infer from the code: public interfaces, input and output contracts, failure modes, and limits. Update the page that
describes a behavior in the same change that alters it. No conversation history and no secrets.

## Testing

Tests live under `tools/setest/`, one suite per immediate subfolder such as `tools/setest/<suite>/`. Each suite owns a `Makefile` that builds
exactly one test executable for that folder, never one per test case or per test file, writes it to
`tools/setest/build/<build>/bin/<suite>$(EXE_SUFFIX)` and provides `all`, `test`, and `clean`; a suite Makefile must also work when run
directly from its folder. The orchestrator `tools/setest/Makefile` discovers every immediate subfolder that has a `Makefile`, invokes each in
sorted order, and fails clearly when no suite exists. From the repository root, `make test` delegates to it, and `make tools` runs every
`tools/*/Makefile`; `tools/` is excluded from core source discovery.

Core objects stay freestanding, while the test harness is ordinary hosted C17 that may use the C library and is not shipped; never add a libc call
to core to make a test pass. Suite binaries register their cases in an explicit table and produce deterministic TAP-style output with file, line,
expected, and actual values on failure; assertions come from the project harness, not `assert()`, and must report and return to the runner instead of
aborting the process. Crash containment for hostile-input parsers is a later runner mode that re-executes the same binary, not a reason to add
per-case executables.

Run unit tests in-process against the core API with buffers the test owns. Fixtures live inside the suite folder under `fixtures/<case>/` as small
synthetic inputs and expected outputs, compared byte for byte; use `.receipt` or `.expected` for goldens, never `*.out`, which `.gitignore`
drops, and never update a golden file automatically. Tests that cross a real process boundary — the CLI, an adapter — are the only ones allowed to
spawn processes and belong behind a dedicated integration target; a fake adapter is a subcommand of a test binary, not a separate executable per case.
Prefer deterministic, fixture-based, or table-driven cases at the closest practical layer, test real behavior rather than restating the
implementation, and use mocks or fakes only at unavoidable process or external-tool boundaries.

Cover product semantics explicitly: identical inputs produce identical receipts, `skipped` is never reported as `clean`, and nothing emits a `safe`
verdict. Every behavior change adds or updates a test, and every bug fix adds a regression fixture that fails before the fix whenever the harness
supports it. Tests must not depend on network access, external binaries, wall-clock timing, random seeds, or host-specific paths unless the test
covers that integration deterministically. Do not update a snapshot blindly: inspect every changed expectation and confirm it reflects the
intended behavior without losing coverage or weakening an assertion.

## Finishing a task

A change is finished when it is tested, formatted, and reported honestly.

Before reporting a task as done, run:

1. `make test`, once at least one test suite exists under `tools/setest/`.
2. `make WERROR=1`.
3. `make fmt-check`.
4. `make lint`, when `clang-tidy` is available.
5. `make SANITIZE=1` on Linux or macOS when the change touches low-level parsing, buffer, or memory handling.

Report the exact commands you ran, their outcomes, and anything you could not run. Never describe a skipped or unrun check as passing.

## Rules hygiene

This file is read at the start of every session, so length is a cost and vagueness is a defect. It works best as a short set of traps that reading the
code would not reveal, not as a map of the repository: layout and data flow go stale, and the agent can read them from the source.

Before adding a rule, confirm all three: it is non-obvious to someone who already knows the codebase, it has come up more than once, and it is
specific enough to act on. Rules that apply to a single area belong in a directory-scoped `AGENTS.md` in that directory rather than here. Prefer
linking to a documentation page over restating it, so the rule has one place to change.
