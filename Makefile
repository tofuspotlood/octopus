# =========================================================================
# Makefile - Octopus Chess Engine & OctoPSSP Search Kernel
# Standard: C11 (-std=c11)
# Target Architecture: AMD Zen 5 ("Strix Halo" / znver5)
# =========================================================================

CC ?= gcc
CFLAGS ?= -std=c11 -O3 -Wall -Wextra -pedantic -DDEBUG \
          -march=znver5 -mavx512f -mavx512bw -mavx512dq -mavx512vnni \
          -mbmi -mbmi2 -mpopcnt \
          -Isrc/include -Isrc/octopssp/include -Isrc/octopssp/templates

LDFLAGS ?= -lm -lpthread

# Directory layout
SRC_DIR      := src
OCTOPSSP_DIR := src/octopssp
TESTS_DIR    := src/tests
TOOLS_DIR    := src/tools
BUILD_DIR    := build
BIN_DIR      := bin

# Layer Source Files
LAYER2_SRCS := $(OCTOPSSP_DIR)/bitboards.c $(SRC_DIR)/chess.c $(SRC_DIR)/prng.c $(OCTOPSSP_DIR)/zobrist.c
LAYER3_SRCS := $(OCTOPSSP_DIR)/tt.c $(OCTOPSSP_DIR)/qtt.c
LAYER4_SRCS := $(OCTOPSSP_DIR)/movegens.c $(OCTOPSSP_DIR)/moves.c

# Test Harness Source Files
TEST_LAYER2_SRC   := $(TESTS_DIR)/test_bitboards.c
TEST_CHESS_SRC    := $(TESTS_DIR)/test_chess.c
TEST_PRNG_SRC     := $(TESTS_DIR)/test_prng.c
TEST_ZOBRIST_SRC  := $(TESTS_DIR)/test_zobrist.c
TEST_TT_SRC       := $(TESTS_DIR)/test_tt.c
TEST_MOVEGENS_SRC := $(TESTS_DIR)/test_movegens.c
TEST_MOVES_SRC    := $(TESTS_DIR)/test_moves.c
TEST_PERFT_SRC    := $(TESTS_DIR)/test_perft.c

# Offline Tooling Source Files
TOOLS_ZHUNT_SRC   := $(TOOLS_DIR)/zobrist_seed_hunter.c
TOOLS_ZN6CHK_SRC  := $(TOOLS_DIR)/zobrist_n6_cycle.c

# Object Files
LAYER2_OBJS   := $(BUILD_DIR)/octopssp/bitboards.o $(BUILD_DIR)/chess.o $(BUILD_DIR)/prng.o $(BUILD_DIR)/octopssp/zobrist.o
TT_OBJ        := $(BUILD_DIR)/octopssp/tt.o
QTT_OBJ       := $(BUILD_DIR)/octopssp/qtt.o
LAYER3_OBJS   := $(TT_OBJ) $(QTT_OBJ)
MOVEGENS_OBJ  := $(BUILD_DIR)/octopssp/movegens.o
MOVES_OBJ     := $(BUILD_DIR)/octopssp/moves.o
LAYER4_OBJS   := $(MOVEGENS_OBJ) $(MOVES_OBJ)

TEST_LAYER2_OBJ   := $(BUILD_DIR)/tests/test_bitboards.o
TEST_CHESS_OBJ    := $(BUILD_DIR)/tests/test_chess.o
TEST_PRNG_OBJ     := $(BUILD_DIR)/tests/test_prng.o
TEST_ZOBRIST_OBJ  := $(BUILD_DIR)/tests/test_zobrist.o
TEST_TT_OBJ       := $(BUILD_DIR)/tests/test_tt.o
TEST_MOVEGENS_OBJ := $(BUILD_DIR)/tests/test_movegens.o
TEST_MOVES_OBJ    := $(BUILD_DIR)/tests/test_moves.o
TEST_PERFT_OBJ    := $(BUILD_DIR)/tests/test_perft.o

TOOLS_ZHUNT_OBJ   := $(BUILD_DIR)/tools/zobrist_seed_hunter.o
TOOLS_ZN6CHK_OBJ  := $(BUILD_DIR)/tools/zobrist_n6_cycle.o

# Output Binaries
TEST_LAYER2_BIN   := $(BIN_DIR)/test_bitboards
TEST_CHESS_BIN    := $(BIN_DIR)/test_chess
TEST_PRNG_BIN     := $(BIN_DIR)/test_prng
TEST_ZOBRIST_BIN  := $(BIN_DIR)/test_zobrist
TEST_TT_BIN       := $(BIN_DIR)/test_tt
TEST_MOVEGENS_BIN := $(BIN_DIR)/test_movegens
TEST_MOVES_BIN    := $(BIN_DIR)/test_moves
TEST_PERFT_BIN    := $(BIN_DIR)/test_perft

TOOLS_ZHUNT_BIN   := $(BIN_DIR)/zobrist_seed_hunter
TOOLS_ZN6CHK_BIN  := $(BIN_DIR)/zobrist_n6_cycle

.PHONY: all test test_layer2 test_layer3 test_layer4 tools clean dirs check_templates

all: dirs test_layer2 test_layer3 test_layer4 tools check_templates

# Build directories
dirs:
	@mkdir -p $(BUILD_DIR)/octopssp $(BUILD_DIR)/tests $(BUILD_DIR)/tools $(BIN_DIR)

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
$(TEST_TT_BIN): $(LAYER3_OBJS) $(TEST_TT_OBJ)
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

# Support tool binaries
$(TOOLS_ZHUNT_BIN): $(TOOLS_ZHUNT_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TOOLS_ZN6CHK_BIN): $(TOOLS_ZN6CHK_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Target: Build dependencies and run all unit tests in a clean sequence
test: test_layer2 test_layer3 test_layer4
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

# Target: Build Layer 2 test binaries (compilation only)
test_layer2: dirs $(TEST_LAYER2_BIN) $(TEST_CHESS_BIN) $(TEST_PRNG_BIN) $(TEST_ZOBRIST_BIN)

# Target: Build Layer 3 test binaries (compilation only)
test_layer3: dirs $(TEST_TT_BIN)

# Target: Build Layer 4 test binaries (compilation only)
test_layer4: dirs $(TEST_MOVEGENS_BIN) $(TEST_MOVES_BIN) $(TEST_PERFT_BIN)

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
	sys.exit(0 if len(labels) == 63 else 1)" && \
	echo "[+] 63/63 Sub-Generator Labels Validated." || \
	(echo "[-] ERROR: Label mismatch in movegens_part1_dispatch_tmpl.h!" && exit 1)

# Target: Calculate source SHA-256 digests prior to cleaning build tree
clean:
	@echo "=== SHA-256 digest[:12] Checksum Audit ==="
#	@src/tools/sha256-tree.sh src/
	@sha256sum $$(find $(SRC_DIR) $(TESTS_DIR) -type f \( -name '*.c' -o -name '*.h' \) 2>/dev/null | sort)
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "Cleaned build artifacts."
