# =========================================================================
# Makefile - Octopus Chess Engine & OctoPSSP Search Kernel (v4)
# Standard: C11 (-std=c11)
# Target Architecture: AMD Zen 5 ("Strix Halo" / znver5)
# =========================================================================

CC ?= gcc
CFLAGS ?= -std=c11 -O3 -Wall -Wextra -pedantic \
          -march=znver5 -mavx512f -mavx512bw -mavx512dq -mavx512vnni \
          -mbmi -mbmi2 -mpopcnt \
          -Isrc/include -Isrc/octopssp/include

LDFLAGS ?= -lm -lpthread

# Directory layout
SRC_DIR := src
OCTOPSSP_DIR := src/octopssp
TESTS_DIR := tests
BUILD_DIR := build
BIN_DIR := bin

# Source files
LAYER2_SRCS := $(OCTOPSSP_DIR)/bitboards.c
LAYER3_SRCS := $(SRC_DIR)/prng.c $(OCTOPSSP_DIR)/zobrist.c $(OCTOPSSP_DIR)/tt.c $(OCTOPSSP_DIR)/qtt.c
LAYER4_SRCS := $(OCTOPSSP_DIR)/movegens.c

TEST_LAYER2_SRC   := $(TESTS_DIR)/test_bitboards.c
TEST_PRNG_SRC     := $(TESTS_DIR)/test_prng.c
TEST_ZOBRIST_SRC  := $(TESTS_DIR)/test_zobrist.c
TEST_TT_SRC       := $(TESTS_DIR)/test_tt.c
TEST_MOVEGENS_SRC := $(TESTS_DIR)/test_movegens.c

# Object files
LAYER2_OBJS  := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(LAYER2_SRCS))
PRNG_OBJ     := $(BUILD_DIR)/prng.o
ZOBRIST_OBJ  := $(BUILD_DIR)/octopssp/zobrist.o
TT_OBJ       := $(BUILD_DIR)/octopssp/tt.o
QTT_OBJ      := $(BUILD_DIR)/octopssp/qtt.o
MOVEGENS_OBJ := $(BUILD_DIR)/octopssp/movegens.o

TEST_LAYER2_OBJ   := $(BUILD_DIR)/tests/test_bitboards.o
TEST_PRNG_OBJ     := $(BUILD_DIR)/tests/test_prng.o
TEST_ZOBRIST_OBJ  := $(BUILD_DIR)/tests/test_zobrist.o
TEST_TT_OBJ       := $(BUILD_DIR)/tests/test_tt.o
TEST_MOVEGENS_OBJ := $(BUILD_DIR)/tests/test_movegens.o

# Output Binaries
TEST_LAYER2_BIN   := $(BIN_DIR)/test_bitboards
TEST_PRNG_BIN     := $(BIN_DIR)/test_prng
TEST_ZOBRIST_BIN  := $(BIN_DIR)/test_zobrist
TEST_TT_BIN       := $(BIN_DIR)/test_tt
TEST_MOVEGENS_BIN := $(BIN_DIR)/test_movegens

.PHONY: all test test_layer2 test_layer3 test_layer4 clean dirs

all: dirs test_layer2 test_layer3 test_layer4

# Build directories
dirs:
	@mkdir -p $(BUILD_DIR)/octopssp $(BUILD_DIR)/tests $(BIN_DIR)

# Compile C source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/tests/%.o: $(TESTS_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Link Layer 2 test binary
$(TEST_LAYER2_BIN): $(LAYER2_OBJS) $(TEST_LAYER2_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Link Layer 3 test binaries
$(TEST_PRNG_BIN): $(PRNG_OBJ) $(TEST_PRNG_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_ZOBRIST_BIN): $(ZOBRIST_OBJ) $(PRNG_OBJ) $(TEST_ZOBRIST_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_TT_BIN): $(TT_OBJ) $(QTT_OBJ) $(TEST_TT_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Link Layer 4 test binary
$(TEST_MOVEGENS_BIN): $(LAYER2_OBJS) $(MOVEGENS_OBJ) $(TEST_MOVEGENS_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Target: Build dependencies and run all unit tests in a clean sequence
test: test_layer2 test_layer3 test_layer4
	@echo "====================================================="
	@echo "  Executing OctoPSSP Core Engine Test Suites         "
	@echo "====================================================="
	@./$(TEST_LAYER2_BIN)
	@./$(TEST_PRNG_BIN)
	@./$(TEST_ZOBRIST_BIN)
	@./$(TEST_TT_BIN)
	@./$(TEST_MOVEGENS_BIN)

# Target: Build Layer 2 test binary (compilation only)
test_layer2: dirs $(TEST_LAYER2_BIN)

# Target: Build Layer 3 test binaries (compilation only)
test_layer3: dirs $(TEST_PRNG_BIN) $(TEST_ZOBRIST_BIN) $(TEST_TT_BIN)

# Target: Build Layer 4 test binary (compilation only)
test_layer4: dirs $(TEST_MOVEGENS_BIN)

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "Cleaned build artifacts."
