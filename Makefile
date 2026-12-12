# =========================================================================
# Makefile - Octopus Chess Engine & OctoPSSP Search Kernel
# Standard: C11 (-std=c11)
# Target Architecture: AMD Zen 5 ("Strix Halo" / znver5)
# =========================================================================

CC ?= gcc
CFLAGS ?= -std=c11 -O3 -Wall -Wextra -pedantic \
          -march=znver5 -mavx512f -mavx512bw -mavx512dq -mavx512vnni \
          -mbmi -mbmi2 -mpopcnt \
          -Isrc -Isrc/octopssp

LDFLAGS ?= -lm -lpthread

# Directory layout
SRC_DIR := src
OCTOPSSP_DIR := src/octopssp
TESTS_DIR := tests
BUILD_DIR := build
BIN_DIR := bin

# Source files
KERNEL_SRCS := $(OCTOPSSP_DIR)/bitboards.c
TEST_LAYER2_SRC := $(TESTS_DIR)/test_bitboards.c

# Object files
KERNEL_OBJS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(KERNEL_SRCS))
TEST_LAYER2_OBJ := $(BUILD_DIR)/tests/test_bitboards.o

# Output Binaries
TEST_LAYER2_BIN := $(BIN_DIR)/test_bitboards

.PHONY: all test test_layer2 clean dirs

all: dirs test_layer2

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
$(TEST_LAYER2_BIN): $(KERNEL_OBJS) $(TEST_LAYER2_OBJ)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Target: Build and run Layer 2 tests
test: test_layer2
	@echo "Running OctoPSSP Layer 2 Unit Tests..."
	@./$(TEST_LAYER2_BIN)

test_layer2: dirs $(TEST_LAYER2_BIN)

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "Cleaned build artifacts."

distclean: clean 
	rm -rf .aider* 
	@echo "Cleaned AI agent caches."

