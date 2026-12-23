#!/usr/bin/env python3
"""
generate_dummy_weights.py - Layer 5 HalfKAv2_hm Synthetic NNUE Weight Generator
Project: Octopus Ecosystem / OctoPSSP Search Kernel
Standard: Python 3.12 / C11 Struct Target

Generates a 1,589,952-byte synthetic binary weight file matching the 64-byte
cache-line aligned HalfKAv2_NNUEWeights C structure layout defined in src/octopssp/include/eval.h.
"""

import os
import sys
import struct
import random

def generate_dummy_weights(output_path="data/dummy_weights.bin"):
    random.seed(42)
    data = bytearray()

    # 1. ft_weights: 32 * (768 * 32) = 786,432 int16 values (1,572,864 bytes)
    ft_weights_count = 32 * (768 * 32)
    for _ in range(ft_weights_count):
        val = random.randint(-15, 15)
        data.extend(struct.pack('<h', val))

    # 2. ft_biases: 256 int16 values (512 bytes)
    for _ in range(256):
        val = random.randint(0, 10)
        data.extend(struct.pack('<h', val))

    # 3. l1_weights: 512 * 32 = 16,384 int8 values (16,384 bytes)
    for _ in range(512 * 32):
        val = random.randint(-8, 8)
        data.extend(struct.pack('<b', val))

    # 4. l1_biases: 32 int32 values (128 bytes)
    for _ in range(32):
        val = random.randint(-30, 30)
        data.extend(struct.pack('<i', val))

    # 5. l2_weights: 32 int8 values (32 bytes)
    for _ in range(32):
        val = random.randint(-10, 10)
        data.extend(struct.pack('<b', val))

    # 6. l2_bias: 1 int32 value (4 bytes)
    data.extend(struct.pack('<i', 64))

    # 7. Struct Alignment Padding: 28 bytes padding for alignas(64) boundary
    l2_block_size = 32 * 1 + 4
    padding_bytes = (64 - (l2_block_size % 64)) % 64
    data.extend(b'\x00' * padding_bytes)

    # Ensure parent directory exists
    os.makedirs(os.path.dirname(output_path) if os.path.dirname(output_path) else '.', exist_ok=True)

    with open(output_path, "wb") as f:
        f.write(data)

    print(f"Generated synthetic NNUE binary weight file: {output_path} ({len(data)} bytes)")

if __name__ == "__main__":
    out_file = sys.argv[1] if len(sys.argv) > 1 else "data/dummy_weights.bin"
    generate_dummy_weights(out_file)
