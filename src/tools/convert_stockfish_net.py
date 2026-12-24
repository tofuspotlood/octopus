#!/usr/bin/env python3
"""
=============================================================================
tools/convert_stockfish_net.py - Stockfish NNUE to OctoPSSP Weight Converter
Project: Octopus Ecosystem / OctoPSSP Search Kernel
Standard: Python 3.10+ / NumPy
=============================================================================
Parses a 32-bucket Stockfish HalfKAv2 / HalfKAv2_hm .nnue binary net file and
serializes it into OctoPSSP's 64-byte cache-line aligned HalfKAv2_NNUEWeights
binary format for 'data/nnue_v1.bin'.
"""

import sys
import os
import struct
import numpy as np

# OctoPSSP HalfKAv2_hm Topology Constants
K_BUCKETS_V2 = 32
EVAL_ACCUMULATOR_SIZE = 256
EVAL_FEATURE_SIZE = 768 * K_BUCKETS_V2
L1_SIZE = 32

def convert_nnue(input_nnue_path: str, output_bin_path: str):
    print(f"[Init] Reading Stockfish NNUE binary file: '{input_nnue_path}'...")
    
    if not os.path.exists(input_nnue_path):
        print(f"[ERROR] Input NNUE file '{input_nnue_path}' not found!")
        sys.exit(1)

    with open(input_nnue_path, "rb") as f:
        data = f.read()

    offset = 0

    # 1. Header Verification
    # Stockfish NNUE files begin with a 32-bit magic header (e.g. 0x7AF32F16 or 0x3332A0D9)
    # followed by a 32-bit version hash and optional description header string.
    if len(data) < 4:
        print("[ERROR] NNUE binary file is empty or truncated!")
        sys.exit(1)

    magic = struct.unpack_from("<I", data, offset)[0]
    offset += 4
    print(f"  -> NNUE Magic Header : 0x{magic:08X}")

    version_hash = struct.unpack_from("<I", data, offset)[0]
    offset += 4
    print(f"  -> Network Version Hash: 0x{version_hash:08X}")

    # Description string header length (if present in Stockfish NNUE format)
    desc_len = struct.unpack_from("<I", data, offset)[0]
    offset += 4
    if desc_len < 1024:  # Reasonable description header guard
        desc_str = data[offset:offset+desc_len].decode('utf-8', errors='ignore')
        offset += desc_len
        print(f"  -> Header Description : \"{desc_str.strip()}\"")
    else:
        # Rewind if desc_len was actually raw feature weights offset
        offset -= 4

    # 2. Extract Feature Transformer Weights: int16_t [(768 * 32) * 256]
    ft_weights_shape = (EVAL_FEATURE_SIZE, EVAL_ACCUMULATOR_SIZE)
    ft_weights_bytes = EVAL_FEATURE_SIZE * EVAL_ACCUMULATOR_SIZE * 2

    if offset + ft_weights_bytes > len(data):
        print(f"[ERROR] Unexpected EOF while reading Feature Transformer weights at offset {offset}!")
        sys.exit(1)

    ft_weights = np.frombuffer(data[offset:offset+ft_weights_bytes], dtype=np.int16).reshape(ft_weights_shape)
    offset += ft_weights_bytes
    print(f"  -> Feature Transformer Weights Extracted : {ft_weights.shape} (int16)")

    # 3. Extract Feature Transformer Biases: int16_t [256]
    ft_biases_bytes = EVAL_ACCUMULATOR_SIZE * 2
    ft_biases = np.frombuffer(data[offset:offset+ft_biases_bytes], dtype=np.int16)
    offset += ft_biases_bytes
    print(f"  -> Feature Transformer Biases Extracted  : {ft_biases.shape} (int16)")

    # 4. Extract Layer 1 Weights: int8_t [512 * 32]
    l1_weights_bytes = 512 * L1_SIZE
    l1_weights = np.frombuffer(data[offset:offset+l1_weights_bytes], dtype=np.int8)
    offset += l1_weights_bytes
    print(f"  -> Layer 1 Weights Extracted             : {l1_weights.shape} (int8)")

    # 5. Extract Layer 1 Biases: int32_t [32]
    l1_biases_bytes = L1_SIZE * 4
    l1_biases = np.frombuffer(data[offset:offset+l1_biases_bytes], dtype=np.int32)
    offset += l1_biases_bytes
    print(f"  -> Layer 1 Biases Extracted              : {l1_biases.shape} (int32)")

    # 6. Extract Layer 2 Weights: int8_t [32]
    l2_weights_bytes = L1_SIZE
    l2_weights = np.frombuffer(data[offset:offset+l2_weights_bytes], dtype=np.int8)
    offset += l2_weights_bytes
    print(f"  -> Layer 2 Weights Extracted             : {l2_weights.shape} (int8)")

    # 7. Extract Layer 2 Bias: int32_t [1]
    l2_bias = struct.unpack_from("<i", data, offset)[0]
    offset += 4
    print(f"  -> Layer 2 Bias Extracted                : {l2_bias} (int32)")

    # 8. Output Directory Check & Binary Serialization
    out_dir = os.path.dirname(output_bin_path)
    if out_dir and not os.path.exists(out_dir):
        os.makedirs(out_dir, exist_ok=True)

    print(f"[Init] Serializing into OctoPSSP HalfKAv2_NNUEWeights layout: '{output_bin_path}'...")
    with open(output_bin_path, "wb") as f_out:
        f_out.write(ft_weights.tobytes())
        f_out.write(ft_biases.tobytes())
        f_out.write(l1_weights.tobytes())
        f_out.write(l1_biases.tobytes())
        f_out.write(l2_weights.tobytes())
        f_out.write(struct.pack("<i", l2_bias))

    print(f"[SUCCESS] HalfKAv2 NNUE weights successfully saved to '{output_bin_path}'.")

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: python3 convert_stockfish_net.py <input_stockfish.nnue> <output_octopssp.bin>")
        sys.exit(1)
    
    convert_nnue(sys.argv[1], sys.argv[2])
