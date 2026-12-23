# Octopus Chess Engine — Build Instructions

This directory contains the build setup for the **Octopus Chess Engine** and its core **OctoPSSP Search Kernel**, optimized for AMD Zen 5 architectures (`-march=znver5`).

---

## Prerequisites

* **Compiler**: `gcc` (version supporting `-std=c11` and AMD Zen 5 targets) or `clang`
* **System Libraries**: standard C library (`libc`), `libm` (math), `libpthread` (POSIX threads)
* **Build Utilities**: GNU Make (`make`), `git` (optional, for automated build tag generation), `python3` (for template verification), `sha256sum` (for `clean` audit)

---

## Quick Start

To perform a complete build (directory initialization, engine binary, layer test suites, offline tools, and template validation), run:

```bash
make
```

Or for parallel execution:

```bash
make -j$(nproc)
```

The compiled binaries will be output to the `bin/` directory.

---

## Primary Build Targets

| Target | Description | Output |
| :--- | :--- | :--- |
| `all` | **(Default)** Initializes directories, compiles engine, tests, tools, and verifies templates. | `bin/*` |
| `engine` | Compiles the primary Octopus UCI engine binary. | `bin/octopus` |
| `test` | Compiles all test binaries and automatically executes the test suite sequence. | Test output logs |
| `test_layer2` | Compiles Layer 2 test suites (`bitboards`, `chess`, `prng`, `zobrist`). | `bin/test_*` |
| `test_layer3` | Compiles Layer 3 transposition test suite (`tt`). | `bin/test_tt` |
| `test_layer4` | Compiles Layer 4 move generation & transition test suites (`movegens`, `moves`, `perft`). | `bin/test_*` |
| `tools` | Compiles offline utility tools (`zobrist_seed_hunter`, `zobrist_n6_cycle`). | `bin/zobrist_*` |
| `check_templates` | Runs a Python check validating 64/64 computed GOTO labels in Layer 4 sub-templates. | Console validation |
| `clean` | Performs a SHA-256 source checksum audit and removes `build/` and `bin/` directories. | Clean workspace |
| `dist-prepare` | Freezes the current repository git revision number into `BUILD_NUMBER` for tarball distribution. | `BUILD_NUMBER` |

---

## Customizing Build Configuration

You can override standard environment flags on the command line:

### Alternative Compiler
```bash
make CC=clang
```

### Overriding CFLAGS
By default, `CFLAGS` targets AMD Zen 5 with AVX-512 extensions:
`-std=c11 -O3 -Wall -Wextra -pedantic -march=znver5 -mavx512f -mavx512bw -mavx512dq -mavx512vnni -mbmi -mbmi2 -mpopcnt`

To pass additional custom compiler flags:
```bash
make CFLAGS="-std=c11 -O2 -g -Isrc -Isrc/include -Isrc/octopssp/include -Isrc/octopssp/templates"
```

---

## Build Tagging Protocol

The build system automatically embeds a dynamic build tag into the binary via `-DOCTOPUS_BUILD_TAG`:
`<branch>-b<build_num>-<min_hex_4digit>.<rand_hex_3digit>[-dirty]`

If building from a standalone source tarball without `.git`, the system checks for a `BUILD_NUMBER` file (generated via `make dist-prepare`) or defaults `BUILD_NUM` to `0`.
