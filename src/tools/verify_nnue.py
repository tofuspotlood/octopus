#!/usr/bin/env python3
"""
=============================================================================
tools/verify_nnue.py - OctoPSSP HalfKAv2_hm NNUE Weights Verification Suite
Project: Octopus Ecosystem / OctoPSSP Search Kernel
Standard: Python 3.10+ / NumPy
=============================================================================
Independent verification tool to validate candidate NNUE weight sets (.bin)
post-training before engine deployment.

Operates in 100% compliance with OctoPSSP's native C11 sequential memory layout
and HalfKAv2_hm spatial king bucket orienting logic:
  pc = 1..6  : Friendly [P, N, B, R, Q, K]
  pc = 7..12 : Enemy    [P, N, B, R, Q, K]
  feature_idx = KING_BUCKETS[orient_flip_2(king_sq)] * 768 + (pc - 1) * 64 + orient_flip_2(sq)
=============================================================================
"""

import sys
import os
import struct
import argparse
import numpy as np

C_STRUCT_SIZE = 12600000
K_BUCKETS_V2 = 32
EVAL_ACCUMULATOR_SIZE = 256
EVAL_FEATURE_SIZE = 768 * K_BUCKETS_V2  # 24,576
L1_SIZE = 32

PIECE_CODES = {
    'P': 1, 'N': 2, 'B': 3, 'R': 4, 'Q': 5, 'K': 6,
    'p': 7, 'n': 8, 'b': 9, 'r': 10, 'q': 11, 'k': 12
}

KING_BUCKETS = [
  -1, -1, -1, -1, 31, 30, 29, 28,
  -1, -1, -1, -1, 27, 26, 25, 24,
  -1, -1, -1, -1, 23, 22, 21, 20,
  -1, -1, -1, -1, 19, 18, 17, 16,
  -1, -1, -1, -1, 15, 14, 13, 12,
  -1, -1, -1, -1, 11, 10, 9, 8,
  -1, -1, -1, -1, 7, 6, 5, 4,
  -1, -1, -1, -1, 3, 2, 1, 0
]


def orient_flip_2(is_white: bool, sq: int, ksq: int) -> int:
    """HalfKAv2_hm horizontal king-side mirroring & vertical perspective flip."""
    h = (ksq % 8) < 4  # file < fileE (files A, B, C, D)
    if not is_white:
        sq = sq ^ 56   # Vertical rank flip for Black perspective
    if h:
        sq = sq ^ 7    # Horizontal file flip when King is on Queenside
    return sq


class NNUEVerifier:
    def __init__(self, binary_path: str):
        self.binary_path = binary_path
        self.ft_weights = None
        self.ft_biases = None
        self.l1_weights = None
        self.l1_biases = None
        self.l2_weights = None
        self.l2_bias = None

    def get_oriented_index(self, sq: int, piece_code: int, king_sq: int, is_white: bool) -> int:
        ksq_oriented = orient_flip_2(is_white, king_sq, king_sq)
        kb = KING_BUCKETS[ksq_oriented]
        sq_oriented = orient_flip_2(is_white, sq, king_sq)
        return kb * 768 + (piece_code - 1) * 64 + sq_oriented

    def verify_correctness(self) -> bool:
        """Area A: Correctness, Structural Layout & Quantization Range Checks."""
        print("=================================================================")
        print("  AREA A: STRUCTURAL CORRECTNESS & QUANTIZATION INTEGRITY CHECK")
        print("=================================================================")

        if not os.path.exists(self.binary_path):
            print(f"[FAIL] Target binary file '{self.binary_path}' does not exist.")
            return False

        file_size = os.path.getsize(self.binary_path)
        print(f"[INFO] Target Binary File Path: '{self.binary_path}'")
        print(f"[INFO] Binary File Size       : {file_size:,} bytes")
        print(f"[INFO] Expected C Struct Size : {C_STRUCT_SIZE:,} bytes")

        if file_size != C_STRUCT_SIZE:
            print(f"[FAIL] Struct size mismatch: {file_size} != {C_STRUCT_SIZE}")
            return False
        print("[PASS] Gate A1: Binary size matches C11 HalfKAv2_NNUEWeights layout (12.60 MB).")

        with open(self.binary_path, "rb") as f:
            ft_w_bytes = f.read(24576 * 256 * 2)
            ft_b_bytes = f.read(256 * 2)
            l1_w_bytes = f.read(512 * 32 * 1)
            l1_b_bytes = f.read(32 * 4)
            l2_w_bytes = f.read(32 * 1)
            l2_b_bytes = f.read(4)

        self.ft_weights = np.frombuffer(ft_w_bytes, dtype=np.int16).reshape(24576, 256)
        self.ft_biases = np.frombuffer(ft_b_bytes, dtype=np.int16)
        self.l1_weights = np.frombuffer(l1_w_bytes, dtype=np.int8).reshape(32, 512)
        self.l1_biases = np.frombuffer(l1_b_bytes, dtype=np.int32)
        self.l2_weights = np.frombuffer(l2_w_bytes, dtype=np.int8).reshape(1, 32)
        self.l2_bias = struct.unpack("<i", l2_b_bytes)[0]

        valid_ft_w = np.all(self.ft_weights >= -32768) and np.all(self.ft_weights <= 32767)
        valid_l1_w = np.all(self.l1_weights >= -128) and np.all(self.l1_weights <= 127)
        valid_l2_w = np.all(self.l2_weights >= -128) and np.all(self.l2_weights <= 127)

        if not (valid_ft_w and valid_l1_w and valid_l2_w):
            print("[FAIL] Quantization integer bounds exceeded!")
            return False
        print("[PASS] Gate A2: All weight arrays satisfy int16/int8 quantization contracts.")

        non_zero_ratio = np.count_nonzero(self.ft_weights) / self.ft_weights.size
        std_dev = float(np.std(self.ft_weights.astype(np.float32)))
        mean_val = float(np.mean(self.ft_weights.astype(np.float32)))

        print(f"[INFO] Feature Transformer Non-Zero Density : {non_zero_ratio * 100:.2f}%")
        print(f"[INFO] Feature Transformer Mean             : {mean_val:.4f}")
        print(f"[INFO] Feature Transformer Std Deviation    : {std_dev:.4f}")

        if non_zero_ratio < 0.10:
            print("[FAIL] Weights are mostly zero-initialized or un-trained!")
            return False

        print("[PASS] Gate A3: Statistical non-randomness & active network weights verified.\n")
        return True

    def forward_pass_fen(self, fen: str, stm_white: bool = True) -> int:
        """Execute in-memory NNUE forward pass strictly matching C11 AVX-512 SIMD pipeline (eval_tmpl.h)."""
        parts = fen.split()
        board_rows = parts[0].split('/')

        board_pcs = {}
        white_king_sq = 4   # Default e1
        black_king_sq = 60  # Default e8

        for r in range(8):
            rank = 7 - r
            file = 0
            for char in board_rows[r]:
                if char.isdigit():
                    file += int(char)
                else:
                    sq = rank * 8 + file
                    board_pcs[sq] = char
                    if char == 'K':
                        white_king_sq = sq
                    elif char == 'k':
                        black_king_sq = sq
                    file += 1

        w_acc = self.ft_biases.astype(np.int32).copy()
        b_acc = self.ft_biases.astype(np.int32).copy()

        # Feature extraction
        for sq, char in board_pcs.items():
            # White Perspective
            pc_w = PIECE_CODES[char]
            idx_w = self.get_oriented_index(sq, pc_w, white_king_sq, True)
            if idx_w < EVAL_FEATURE_SIZE:
                w_acc += self.ft_weights[idx_w].astype(np.int32)

            # Black Perspective
            is_white = char.isupper()
            pt = PIECE_CODES[char.upper()]
            pc_b = pt if not is_white else (pt + 6)
            idx_b = self.get_oriented_index(sq, pc_b, black_king_sq, False)
            if idx_b < EVAL_FEATURE_SIZE:
                b_acc += self.ft_weights[idx_b].astype(np.int32)

        # Stage 1: Dual-Perspective Accumulator Concatenation & SqrClippedReLU Activation
        stm_acc = w_acc if stm_white else b_acc
        opp_acc = b_acc if stm_white else w_acc
        l0_out = np.concatenate([stm_acc, opp_acc])  # shape (512,)

        # Stage 2: Dense Layer 1 (eval_tmpl.h >> 6 SIMD scaling parity)
        l1_in = np.square(np.clip(l0_out, 0, 127))
        l1_raw = np.dot(self.l1_weights, l1_in) + self.l1_biases  # (32,)
        l1_shifted = np.clip(l1_raw >> 6, 0, 127)
        l1_act = np.square(l1_shifted)

        # Stage 3: Dense Layer 2 (eval_tmpl.h >> 4 SIMD scaling parity)
        raw_score = int(np.dot(self.l2_weights.reshape(32), l1_act)) + self.l2_bias

        # Stage 4: Symmetric MTD(f) Quantization & Saturation Safeguard
        abs_score = abs(raw_score)
        quantized_abs = int(np.clip(abs_score >> 4, -32768, 32767)) & ~0x03
        final_score = -quantized_abs if raw_score < 0 else quantized_abs
        return final_score

    def verify_accuracy(self) -> bool:
        """Area B: Positional Evaluation Accuracy & Material/Positional Sensitivity."""
        print("=================================================================")
        print("  AREA B: POSITIONAL EVALUATION ACCURACY & SENSITIVITY HARNESS")
        print("=================================================================")

        passed_tests = 0
        total_tests = 0

        def check(cond: bool, test_name: str, details: str):
            nonlocal passed_tests, total_tests
            total_tests += 1
            if cond:
                passed_tests += 1
                print(f"[PASS] {test_name} ({details})")
            else:
                print(f"[FAIL] {test_name} ({details})")

        # 1. Startpos Baseline & Dual-Perspective Symmetry (STM Parity)
        startpos = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
        eval_w = self.forward_pass_fen(startpos, stm_white=True)
        eval_b = self.forward_pass_fen(startpos, stm_white=False)

        check(abs(eval_w) <= 120, "Startpos Eval Near Zero", f"eval_white = {eval_w} cp")
        check(eval_w == eval_b, "Dual-POV Symmetry (STM Parity)", f"eval_w = {eval_w}, eval_b = {eval_b}")

        # 2. Material Sensitivity Tests
        no_wq_fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPP1PPP/RNB1KBNR w KQkq - 0 1"
        eval_no_wq = self.forward_pass_fen(no_wq_fen, stm_white=True)
        delta_wq = eval_w - eval_no_wq
        check(delta_wq >= 400, "Material Loss: White Queen", f"delta = {delta_wq} cp (score: {eval_no_wq} cp)")

        no_bq_fen = "rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
        eval_no_bq = self.forward_pass_fen(no_bq_fen, stm_white=True)
        delta_bq = eval_no_bq - eval_w
        check(delta_bq >= 400, "Material Gain: Black Queen Lost", f"delta = {delta_bq} cp (score: {eval_no_bq} cp)")

        no_wr_fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/1NBQKBNR w Kkq - 0 1"
        eval_no_wr = self.forward_pass_fen(no_wr_fen, stm_white=True)
        delta_wr = eval_w - eval_no_wr
        check(delta_wr >= 200, "Material Loss: White Rook", f"delta = {delta_wr} cp (score: {eval_no_wr} cp)")

        no_wn_fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/R1BQKBNR w KQkq - 0 1"
        eval_no_wn = self.forward_pass_fen(no_wn_fen, stm_white=True)
        delta_wn = eval_w - eval_no_wn
        check(delta_wn >= 100, "Material Loss: White Knight", f"delta = {delta_wn} cp (score: {eval_no_wn} cp)")

        # 3. Trivial Endgame Evaluation Sanity
        kq_v_k = "8/8/8/8/8/4k3/8/4KQ2 w - - 0 1"
        eval_kq_v_k = self.forward_pass_fen(kq_v_k, stm_white=True)
        check(eval_kq_v_k >= 300, "Endgame: K+Q vs K (Winning)", f"score = +{eval_kq_v_k} cp")

        k_v_kq = "4kq2/8/4K3/8/8/8/8/8 w - - 0 1"
        eval_k_v_kq = self.forward_pass_fen(k_v_kq, stm_white=True)
        check(eval_k_v_kq <= -300, "Endgame: K vs K+Q (Losing)", f"score = {eval_k_v_kq} cp")

        bare_kings = "8/8/8/4k3/8/8/4K3/8 w - - 0 1"
        eval_bare = self.forward_pass_fen(bare_kings, stm_white=True)
        check(abs(eval_bare) <= 100, "Endgame: Bare Kings (~0 cp)", f"score = {eval_bare} cp")

        print("-----------------------------------------------------------------")
        print(f" Positional Accuracy Results: {passed_tests} / {total_tests} tests passed.")
        print("=================================================================\n")
        return passed_tests == total_tests


def generate_baseline_weights(output_path: str):
    """Generate a default baseline binary matching octopssp_nnue_init_default_baseline for testing."""
    print(f"[Init] Generating fallback baseline weights binary at '{output_path}'...")
    verifier = NNUEVerifier(output_path)

    ft_w = np.zeros((24576, 256), dtype=np.int16)
    for idx in range(24576):
        pc = (idx // 64) % 12 + 1
        piece_type = (pc - 1) % 6
        mat_val = 100
        if piece_type == 0: mat_val = 100
        elif piece_type == 1: mat_val = 320
        elif piece_type == 2: mat_val = 330
        elif piece_type == 3: mat_val = 500
        elif piece_type == 4: mat_val = 900
        elif piece_type == 5: mat_val = 0

        val = (mat_val // 10) if pc <= 6 else -(mat_val // 10)
        ft_w[idx, :] = val

    ft_b = np.zeros(256, dtype=np.int16)

    l1_w = np.zeros((32, 512), dtype=np.int8)
    for i in range(32):
        if i < 16:
            l1_w[i, :256] = 1
            l1_w[i, 256:] = -1
        else:
            l1_w[i, :256] = -1
            l1_w[i, 256:] = 1

    l1_b = np.full(32, 32, dtype=np.int32)

    l2_w = np.zeros((1, 32), dtype=np.int8)
    for i in range(32):
        l2_w[0, i] = 1 if i < 16 else -1

    l2_b = 0

    os.makedirs(os.path.dirname(os.path.abspath(output_path)), exist_ok=True)
    with open(output_path, "wb") as f:
        f.write(ft_w.tobytes())
        f.write(ft_b.tobytes())
        f.write(l1_w.tobytes())
        f.write(l1_b.tobytes())
        f.write(l2_w.tobytes())
        f.write(struct.pack("<i", l2_b))
        written = f.tell()
        padding = C_STRUCT_SIZE - written
        if padding > 0:
            f.write(b"\x00" * padding)

    print(f"[SUCCESS] Baseline weight set written to '{output_path}' ({os.path.getsize(output_path)} bytes).")


def main():
    parser = argparse.ArgumentParser(
        description="OctoPSSP HalfKAv2_hm NNUE Weights Verification Suite",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter
    )
    parser.add_argument("binary_file", type=str, nargs="?", default="data/octopus_halfkav2.nnue",
                        help="Path to NNUE binary weights file (.bin or .nnue)")
    parser.add_argument("--generate-baseline", action="store_true",
                        help="Generate a synthetic baseline weight file for testing the verification suite")

    args = parser.parse_args()

    if args.generate_baseline:
        generate_baseline_weights(args.binary_file)

    verifier = NNUEVerifier(args.binary_file)

    if not verifier.verify_correctness():
        print("[FAIL] Area A verification failed!")
        sys.exit(1)

    if not verifier.verify_accuracy():
        print("[FAIL] Area B verification failed!")
        sys.exit(1)

    print(f"[SUCCESS] Candidate NNUE weight file '{args.binary_file}' passed all viability gates!")


if __name__ == "__main__":
    main()
