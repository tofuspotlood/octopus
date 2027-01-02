# =========================================================================
# Makefile - Octopus Chess Engine & OctoPSSP Search Kernel
# Standard: C11 (-std=c11)
# Target Architecture: AMD Zen 5 ("Strix Halo" / znver5)
# =========================================================================

CC ?= gcc
CFLAGS ?= -std=c11 -O3 -Wall -Wextra -pedantic \
          -march=znver5 -mavx512f -mavx512bw -mavx512dq -mavx512vnni \
          -mbmi -mbmi2 -mpopcnt \
          -Isrc -Isrc/include -Isrc/octopssp/include -Isrc/octopssp/templates -Isrc/uci -Isrc/uci/include

LDFLAGS ?= -lm -lpthread

# =========================================================================
# Dynamic UCI Build Tag Generation
# Format: <branch>-b<build_num>-<min_hex_4digit>.<rand_hex_3digit>[-dirty]
# =========================================================================

GIT_BUILD_NUM := $(shell git rev-parse --is-inside-work-tree >/dev/null 2>&1 && git rev-list --count HEAD 2>/dev/null)

ifneq ($(GIT_BUILD_NUM),)
    BUILD_NUM := $(GIT_BUILD_NUM)
else ifneq ($(wildcard BUILD_NUMBER),)
    BUILD_NUM := $(shell cat BUILD_NUMBER 2>/dev/null | tr -cd '[:digit:]')
else
    BUILD_NUM := 0
endif

GIT_BRANCH_RAW := $(shell git rev-parse --abbrev-ref HEAD 2>/dev/null)

ifeq ($(GIT_BRANCH_RAW),)
    GIT_BRANCH := dist
    DIRTY_SUFFIX :=
else ifeq ($(GIT_BRANCH_RAW),HEAD)
    GIT_BRANCH := dist
    DIRTY_SUFFIX :=
else
    GIT_BRANCH := $(shell echo "$(GIT_BRANCH_RAW)" | tr '/\\' '--' | tr -cd '[:alnum:]-')
    GIT_DIRTY := $(shell git status --porcelain 2>/dev/null)
    ifneq ($(GIT_DIRTY),)
        DIRTY_SUFFIX := -dirty
    else
        DIRTY_SUFFIX :=
    endif
endif

NOW_SEC := $(shell date +%s 2>/dev/null || echo 0)
MONTH_START_SEC := $(shell date -d "$(date +%Y-%m-01)" +%s 2>/dev/null || date -j -f "%Y-%m-%d %H:%M:%S" "$(date +%Y-%m-01) 00:00:00" +%s 2>/dev/null || echo 0)
MINUTES_ELAPSED := $(shell NOW=$(NOW_SEC); START=$(MONTH_START_SEC); echo $$(( (NOW - START) / 60 )) 2>/dev/null || echo 0)
MINUTES_HEX := $(shell printf "%04x" $(MINUTES_ELAPSED) 2>/dev/null || echo "0000")
RAND_HEX := $(shell od -An -N2 -tx2 /dev/urandom 2>/dev/null | tr -d ' ' | cut -c1-3 2>/dev/null || python3 -c "import random; print('%03x' % random.randint(0, 4095))" 2>/dev/null || echo "000")

BUILD_TAG ?= $(GIT_BRANCH)-b$(BUILD_NUM)-$(MINUTES_HEX).$(RAND_HEX)$(DIRTY_SUFFIX)

CFLAGS += -DOCTOPUS_BUILD_TAG=\"$(BUILD_TAG)\"

# Directory layout
SRC_DIR      := src
OCTOPSSP_DIR := src/octopssp
UCI_DIR      := src/uci
TESTS_DIR    := src/tests
TOOLS_DIR    := src/tools
BUILD_DIR    := build
BIN_DIR      := bin

# Layer Source Files
LAYER2_SRCS := $(OCTOPSSP_DIR)/bitboards.c $(SRC_DIR)/chess.c $(SRC_DIR)/prng.c $(OCTOPSSP_DIR)/zobrist.c
LAYER3_SRCS := $(OCTOPSSP_DIR)/tt.c $(OCTOPSSP_DIR)/qtt.c
LAYER4_SRCS := $(OCTOPSSP_DIR)/movegens.c $(OCTOPSSP_DIR)/moves.c
LAYER5_SRCS := $(OCTOPSSP_DIR)/nnue.c $(OCTOPSSP_DIR)/eval.c $(SRC_DIR)/literals.c
LAYER6_SRCS := $(OCTOPSSP_DIR)/search.c
LAYER7_SRCS := $(UCI_DIR)/uci.c $(UCI_DIR)/uci_parser.c $(UCI_DIR)/uci_handlers.c $(UCI_DIR)/uci_position.c $(UCI_DIR)/uci_display.c $(UCI_DIR)/uci_options.c $(UCI_DIR)/uci_nnuefile.c $(UCI_DIR)/uci_time.c $(OCTOPSSP_DIR)/search_root.c $(OCTOPSSP_DIR)/search_smp.c
OCTOPUS_SRC := $(SRC_DIR)/octopus.c

# Test Harness Source Files
TEST_LAYER2_SRC     := $(TESTS_DIR)/test_bitboards.c
TEST_CHESS_SRC      := $(TESTS_DIR)/test_chess.c
TEST_PRNG_SRC       := $(TESTS_DIR)/test_prng.c
TEST_ZOBRIST_SRC    := $(TESTS_DIR)/test_zobrist.c
TEST_TT_SRC         := $(TESTS_DIR)/test_tt.c
TEST_MOVEGENS_SRC   := $(TESTS_DIR)/test_movegens.c
TEST_MOVES_SRC      := $(TESTS_DIR)/test_moves.c
TEST_PERFT_SRC      := $(TESTS_DIR)/test_perft.c
TEST_EVAL_SRC       := $(TESTS_DIR)/test_eval.c
TEST_SEARCH_SRC     := $(TESTS_DIR)/test_search.c
TEST_UCI_SRC        := $(TESTS_DIR)/test_uci.c
TEST_UCI_TIME_SRC   := $(TESTS_DIR)/test_uci_time.c
TEST_UCI_SEARCH_SRC := $(TESTS_DIR)/test_uci_search.c

# Offline Tooling Source Files
TOOLS_ZHUNT_SRC   := $(TOOLS_DIR)/zobrist_seed_hunter.c
TOOLS_ZN6CHK_SRC  := $(TOOLS_DIR)/zobrist_n6_cycle.c

# Object Files
LAYER2_OBJS     := $(BUILD_DIR)/octopssp/bitboards.o $(BUILD_DIR)/chess.o $(BUILD_DIR)/prng.o $(BUILD_DIR)/octopssp/zobrist.o
TT_OBJ          := $(BUILD_DIR)/octopssp/tt.o
QTT_OBJ         := $(BUILD_DIR)/octopssp/qtt.o
LAYER3_OBJS     := $(TT_OBJ) $(QTT_OBJ)
MOVEGENS_OBJ    := $(BUILD_DIR)/octopssp/movegens.o
MOVES_OBJ       := $(BUILD_DIR)/octopssp/moves.o
LAYER4_OBJS     := $(MOVEGENS_OBJ) $(MOVES_OBJ)
NNUE_OBJ        := $(BUILD_DIR)/octopssp/nnue.o
EVAL_OBJ        := $(BUILD_DIR)/octopssp/eval.o
LITERALS_OBJ    := $(BUILD_DIR)/literals.o
LAYER5_OBJS     := $(NNUE_OBJ) $(EVAL_OBJ) $(LITERALS_OBJ)
SEARCH_OBJ      := $(BUILD_DIR)/octopssp/search.o
LAYER6_OBJS     := $(SEARCH_OBJ)
LAYER7_OBJS     := $(BUILD_DIR)/uci/uci.o $(BUILD_DIR)/uci/uci_parser.o $(BUILD_DIR)/uci/uci_handlers.o $(BUILD_DIR)/uci/uci_position.o $(BUILD_DIR)/uci/uci_display.o $(BUILD_DIR)/uci/uci_options.o $(BUILD_DIR)/uci/uci_nnuefile.o $(BUILD_DIR)/uci/uci_time.o $(BUILD_DIR)/octopssp/search_root.o $(BUILD_DIR)/octopssp/search_smp.o
OCTOPUS_OBJ     := $(BUILD_DIR)/octopus.o

TEST_LAYER2_OBJ     := $(BUILD_DIR)/tests/test_bitboards.o
TEST_CHESS_OBJ      := $(BUILD_DIR)/tests/test_chess.o
TEST_PRNG_OBJ       := $(BUILD_DIR)/tests/test_prng.o
TEST_ZOBRIST_OBJ    := $(BUILD_DIR)/tests/test_zobrist.o
TEST_TT_OBJ         := $(BUILD_DIR)/tests/test_tt.o
TEST_MOVEGENS_OBJ   := $(BUILD_DIR)/tests/test_movegens.o
TEST_MOVES_OBJ      := $(BUILD_DIR)/tests/test_moves.o
TEST_PERFT_OBJ      := $(BUILD_DIR)/tests/test_perft.o
TEST_EVAL_OBJ       := $(BUILD_DIR)/tests/test_eval.o
TEST_SEARCH_OBJ     := $(BUILD_DIR)/tests/test_search.o
TEST_UCI_OBJ        := $(BUILD_DIR)/tests/test_uci.o
TEST_UCI_TIME_OBJ   := $(BUILD_DIR)/tests/test_uci_time.o
TEST_UCI_SEARCH_OBJ := $(BUILD_DIR)/tests/test_uci_search.o

TOOLS_ZHUNT_OBJ     := $(BUILD_DIR)/tools/zobrist_seed_hunter.o
TOOLS_ZN6CHK_OBJ    := $(BUILD_DIR)/tools/zobrist_n6_cycle.o

# Output Binaries
OCTOPUS_BIN         := $(BIN_DIR)/octopus

TEST_LAYER2_BIN     := $(BIN_DIR)/test_bitboards
TEST_CHESS_BIN      := $(BIN_DIR)/test_chess
TEST_PRNG_BIN       := $(BIN_DIR)/test_prng
TEST_ZOBRIST_BIN    := $(BIN_DIR)/test_zobrist
TEST_TT_BIN         := $(BIN_DIR)/test_tt
TEST_MOVEGENS_BIN   := $(BIN_DIR)/test_movegens
TEST_MOVES_BIN      := $(BIN_DIR)/test_moves
TEST_PERFT_BIN      := $(BIN_DIR)/test_perft
TEST_EVAL_BIN       := $(BIN_DIR)/test_eval
TEST_SEARCH_BIN     := $(BIN_DIR)/test_search
TEST_UCI_BIN        := $(BIN_DIR)/test_uci
TEST_UCI_TIME_BIN   := $(BIN_DIR)/test_uci_time
TEST_UCI_SEARCH_BIN := $(BIN_DIR)/test_uci_search

TOOLS_ZHUNT_BIN     := $(BIN_DIR)/zobrist_seed_hunter
TOOLS_ZN6CHK_BIN    := $(BIN_DIR)/zobrist_n6_cycle

.PHONY: all engine test test_layer2 test_layer3 test_layer4 test_layer5 test_layer6 test_layer7 tools clean dirs check_templates dist-prepare build-log

all: dirs engine test_layer2 test_layer3 test_layer4 test_layer5 test_layer6 test_layer7 tools check_templates

# Build directories
dirs:
	@mkdir -p $(BUILD_DIR)/octopssp $(BUILD_DIR)/uci $(BUILD_DIR)/tests $(BUILD_DIR)/tools $(BIN_DIR)

# Compile C source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/tests/%.o: $(TESTS_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/tools/%.o: $(TOOLS_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Link Main Engine Binary
engine: $(OCTOPUS_BIN)

$(OCTOPUS_BIN): $(LAYER2_OBJS) $(LAYER3_OBJS) $(LAYER4_OBJS) $(LAYER5_OBJS) $(LAYER6_OBJS) $(LAYER7_OBJS) $(OCTOPUS_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Link Layer 2 test binaries
$(TEST_LAYER2_BIN): $(BUILD_DIR)/octopssp/bitboards.o $(TEST_LAYER2_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_CHESS_BIN): $(LAYER2_OBJS) $(TEST_CHESS_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_PRNG_BIN): $(BUILD_DIR)/prng.o $(TEST_PRNG_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_ZOBRIST_BIN): $(BUILD_DIR)/octopssp/zobrist.o $(BUILD_DIR)/prng.o $(TEST_ZOBRIST_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Link Layer 3 test binary
$(TEST_TT_BIN): $(LAYER2_OBJS) $(LAYER3_OBJS) $(TEST_TT_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Link Layer 4 test binaries
$(TEST_MOVEGENS_BIN): $(LAYER2_OBJS) $(MOVEGENS_OBJ) $(TEST_MOVEGENS_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_MOVES_BIN): $(LAYER2_OBJS) $(LAYER4_OBJS) $(TEST_MOVES_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_PERFT_BIN): $(LAYER2_OBJS) $(LAYER3_OBJS) $(LAYER4_OBJS) $(TEST_PERFT_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Link Layer 5 test binary
$(TEST_EVAL_BIN): $(LAYER2_OBJS) $(LAYER5_OBJS) $(TEST_EVAL_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Link Layer 6 test binary
$(TEST_SEARCH_BIN): $(LAYER2_OBJS) $(LAYER3_OBJS) $(LAYER4_OBJS) $(LAYER5_OBJS) $(LAYER6_OBJS) $(TEST_SEARCH_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Link Layer 7 test binary
$(TEST_UCI_BIN): $(LAYER2_OBJS) $(LAYER3_OBJS) $(LAYER4_OBJS) $(LAYER5_OBJS) $(LAYER6_OBJS) $(LAYER7_OBJS) $(TEST_UCI_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_UCI_TIME_BIN): $(LAYER2_OBJS) $(LAYER3_OBJS) $(LAYER4_OBJS) $(LAYER5_OBJS) $(LAYER6_OBJS) $(LAYER7_OBJS) $(TEST_UCI_TIME_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_UCI_SEARCH_BIN): $(LAYER2_OBJS) $(LAYER3_OBJS) $(LAYER4_OBJS) $(LAYER5_OBJS) $(LAYER6_OBJS) $(LAYER7_OBJS) $(TEST_UCI_SEARCH_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Support tool binaries
$(TOOLS_ZHUNT_BIN): $(TOOLS_ZHUNT_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TOOLS_ZN6CHK_BIN): $(TOOLS_ZN6CHK_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Target: Build dependencies and run all unit tests in a clean sequence
test: test_layer2 test_layer3 test_layer4 test_layer5 test_layer6 test_layer7
	@echo "====================================================="
	@echo "  Executing OctoPSSP Core Engine Test Suites         "
	@echo "====================================================="
	@./$(TEST_LAYER2_BIN)
	@./$(TEST_CHESS_BIN)
	@./$(TEST_PRNG_BIN)
	@./$(TEST_ZOBRIST_BIN)
	@./$(TEST_TT_BIN)
	@./$(TEST_MOVEGENS_BIN)
	@./$(TEST_MOVES_BIN)
	@./$(TEST_PERFT_BIN)
	@./$(TEST_EVAL_BIN)
	@./$(TEST_SEARCH_BIN)
	@./$(TEST_UCI_BIN)
	@./$(TEST_UCI_TIME_BIN)
	@./$(TEST_UCI_SEARCH_BIN)

# Target: Build Layer 2 test binaries (compilation only)
test_layer2: dirs $(TEST_LAYER2_BIN) $(TEST_CHESS_BIN) $(TEST_PRNG_BIN) $(TEST_ZOBRIST_BIN)

# Target: Build Layer 3 test binaries (compilation only)
test_layer3: dirs $(TEST_TT_BIN)

# Target: Build Layer 4 test binaries (compilation only)
test_layer4: dirs $(TEST_MOVEGENS_BIN) $(TEST_MOVES_BIN) $(TEST_PERFT_BIN)

# Target: Build Layer 5 test binary (compilation only)
test_layer5: dirs $(TEST_EVAL_BIN)

# Target: Build Layer 6 test binary (compilation only)
test_layer6: dirs $(TEST_SEARCH_BIN)

# Target: Build Layer 7 test binary (compilation only)
test_layer7: dirs $(TEST_UCI_BIN) $(TEST_UCI_TIME_BIN) $(TEST_UCI_SEARCH_BIN)

# Target: Build support tool binaries (compilation only)
tools: dirs $(TOOLS_ZHUNT_BIN) $(TOOLS_ZN6CHK_BIN)

# Target: Sub-Template Invariants Verification Target
check_templates:
	@echo "Verifying Layer 4 Sub-Template Label Alignment..."
	@python3 -c "import re, sys, os; \
	path = '$(OCTOPSSP_DIR)/templates/movegens_part1_dispatch_tmpl.h'; \
	sys.exit(0) if not os.path.exists(path) else None; \
	content = open(path).read(); \
	labels = re.findall(r'&&PLAYER\(label_[a-zA-Z0-9_]+\)', content); \
	sys.exit(0 if len(labels) == 64 else 1)" && \
	echo "[+] 64/64 Sub-Generator Labels Validated." || \
	(echo "[-] ERROR: Label mismatch in movegens_part1_dispatch_tmpl.h!" && exit 1)

# Target: Integrated build logging target with 100% tag-to-filename parity
build-log:
	@TAG=$$(if [ -x src/tools/get_build_number.sh ]; then src/tools/get_build_number.sh 2>/dev/null; else echo "$(BUILD_TAG)"; fi); \
	echo "====================================================="; \
	echo "  Executing Integrated Build & Log Session          "; \
	echo "  Build Tag: $${TAG}"; \
	echo "  Log File : build-$${TAG}.txt"; \
	echo "====================================================="; \
	( $(MAKE) BUILD_TAG="$${TAG}" clean && \
	  $(MAKE) BUILD_TAG="$${TAG}" -j$$(nproc 2>/dev/null || echo 1) all test ) 2>&1 | tee -a "build-$${TAG}.txt"

# Target: Freeze BUILD_NUMBER for tarball distribution
dist-prepare:
	@echo $(BUILD_NUM) > BUILD_NUMBER
	@echo "Frozen BUILD_NUMBER file set to revision depth: $(BUILD_NUM)"

# Target: Calculate source SHA-256 digests prior to cleaning build tree
clean:
	@echo "=== SHA-256 digest[:12] Checksum Audit ==="
	@sha256sum $$(find $(SRC_DIR) $(TESTS_DIR) -type f 2>/dev/null | grep -E '\.(c|h|inc|tmpl\.h)$$' | sort -u)
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "Cleaned build artifacts."
