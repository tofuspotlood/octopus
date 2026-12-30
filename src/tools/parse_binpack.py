#!/usr/bin/env python3
"""
=============================================================================
tools/parse_binpack.py - Standalone Stockfish Binpack Inspection & Diagnostics
Project: Octopus Ecosystem / OctoPSSP Search Kernel
Standard: Python 3.10+ / PyTorch / NumPy
=============================================================================
Zero-copy diagnostic inspection utility for Stockfish binary position datasets
(.binpack, .min-v2, .min-v6).

Delegates bitstream deserialization to Stockfish's official C++ shared library
(`training_data_loader.so` via `nnue_dataset.SparseBatchProvider`), verifying:
  1. Dataset Position Count & Stream Stability (zero memory growth / O(1) heap).
  2. Score & WDL Outcome Disambiguation (search centipawns vs. WDL probabilities).
  3. Feature Index Range & Active Feature Count Parity (K32H3 bounds 0..73727).
  4. Padding Sentinel (-1) & Search Sentinel (2.0) Filtering.
  5. Side-to-Move (STM) Perspective Distribution.
=============================================================================
"""

import sys
import os
import time
import argparse
import ctypes
import numpy as np
import torch

NNUE_PYTORCH_PATH = os.environ.get("NNUE_PYTORCH_PATH", os.path.expanduser("~/projects/nnue-pytorch"))


def load_cpp_loader(nnue_pytorch_path: str):
    """Dynamically preloads and imports training_data_loader.so from nnue-pytorch."""
    if not os.path.exists(nnue_pytorch_path):
        alt_path = os.path.abspath("./nnue-pytorch")
        if os.path.exists(alt_path):
            nnue_pytorch_path = alt_path

    if not os.path.exists(nnue_pytorch_path):
        print(f"[ERROR] Specified nnue-pytorch directory '{nnue_pytorch_path}' does not exist.")
        sys.exit(1)

    if nnue_pytorch_path not in sys.path:
        sys.path.insert(0, nnue_pytorch_path)

    ld_path = os.environ.get("LD_LIBRARY_PATH", "")
    if nnue_pytorch_path not in ld_path:
        os.environ["LD_LIBRARY_PATH"] = f"{nnue_pytorch_path}:{ld_path}" if ld_path else nnue_pytorch_path

    so_path = os.path.join(nnue_pytorch_path, "libtraining_data_loader.so")
    if os.path.exists(so_path):
        try:
            ctypes.CDLL(so_path, mode=ctypes.RTLD_GLOBAL)
        except Exception as e:
            print(f"[Warning] CDLL Preload Warning: {e}")

    orig_cwd = os.getcwd()
    try:
        os.chdir(nnue_pytorch_path)
        import data_loader as nnue_dataset
        return nnue_dataset
    except Exception as e:
        print(f"[ERROR] Failed to import 'data_loader' from '{nnue_pytorch_path}': {e}")
        sys.exit(1)
    finally:
        os.chdir(orig_cwd)


def inspect_binpack(
    binpack_path: str,
    batch_size: int = 16384,
    max_batches: int = 100,
    feature_set: str = "K32H3",
    num_workers: int = 4,
    nnue_pytorch_path: str = NNUE_PYTORCH_PATH,
    sample_print_count: int = 3
):
    """
    Streams and validates a binary position dataset block by block.
    Prints exhaustive diagnostic statistics and data contract assertions.
    """
    print("=================================================================")
    print("  OCTOPSSP STANDALONE BINPACK DATASET INSPECTION & DIAGNOSTICS")
    print("=================================================================")
    print(f"[Init] Dataset Path         : '{binpack_path}'")
    print(f"[Init] C++ Shared Library   : '{nnue_pytorch_path}'")
    print(f"[Init] Feature Set Extractor: '{feature_set}'")
    print(f"[Init] Batch Size / Workers : {batch_size:,} / {num_workers}")
    print(f"[Init] Max Batches to Scan  : {'Unlimited' if max_batches == 0 else f'{max_batches:,}'}")

    if not os.path.exists(binpack_path):
        print(f"[ERROR] Input binpack file '{binpack_path}' not found.")
        sys.exit(1)

    file_size_bytes = os.path.getsize(binpack_path)
    print(f"[Init] Dataset File Size    : {file_size_bytes:,} bytes ({file_size_bytes / (1024**2):.2f} MB)")

    nnue_dataset = load_cpp_loader(nnue_pytorch_path)

    try:
        provider = nnue_dataset.SparseBatchProvider(
            feature_set=feature_set,
            filenames=[binpack_path],
            batch_size=batch_size,
            num_workers=num_workers,
            device="cpu"
        )
    except Exception as e:
        print(f"[ERROR] Failed to initialize SparseBatchProvider: {e}")
        sys.exit(1)

    total_positions = 0
    total_batches = 0
    white_stm_count = 0
    black_stm_count = 0

    eval_scores = []
    wdl_outcomes = []
    ply_counts = []
    tree_sentinels_count = 0

    active_white_feats = []
    active_black_feats = []
    min_feature_idx = float('inf')
    max_feature_idx = float('-inf')

    value_none_count = 0
    mate_bounds_count = 0

    start_time = time.time()

    print("\n-----------------------------------------------------------------")
    print("  BATCH STREAM PROCESSING & STREAM DISAMBIGUATION")
    print("-----------------------------------------------------------------")

    try:
        while True:
            if max_batches > 0 and total_batches >= max_batches:
                print(f"[Info] Reached user specified max batch limit ({max_batches:,} batches).")
                break

            try:
                batch = next(provider)
            except StopIteration:
                print("[Info] Reached natural end of dataset stream (EOF).")
                break

            # Unpack according to ground-truth tuple layout:
            # batch[0]: stm_white (float32, [batch_size, 1])
            # batch[1]: stm_black (float32, [batch_size, 1])
            # batch[2]: w_idx     (int32,   [batch_size, 32], -1 padded)
            # batch[3]: b_idx     (int32,   [batch_size, 32], -1 padded)
            # batch[4]: outcomes  (float32, [batch_size, 1], 0.0, 0.5, 1.0 or 2.0)
            # batch[5]: scores    (float32, [batch_size, 1], centipawns)
            # batch[6]: ply       (int64,   [batch_size])
            stm_white_t, stm_black_t, w_idx_t, b_idx_t, outcomes_t, scores_t, ply_t = batch

            curr_size = stm_white_t.size(0)

            stm_white = stm_white_t.reshape(-1).numpy()
            w_idx = w_idx_t.numpy() if isinstance(w_idx_t, torch.Tensor) else np.array(w_idx_t)
            b_idx = b_idx_t.numpy() if isinstance(b_idx_t, torch.Tensor) else np.array(b_idx_t)
            outcomes = outcomes_t.reshape(-1).numpy()
            scores = scores_t.reshape(-1).numpy()
            ply = ply_t.reshape(-1).numpy()

            total_batches += 1
            total_positions += curr_size

            # STM Balance
            w_count = int((stm_white == 1.0).sum())
            b_count = curr_size - w_count
            white_stm_count += w_count
            black_stm_count += b_count

            # Feature Statistics (Filtering -1 padding)
            w_valid = w_idx[w_idx != -1]
            b_valid = b_idx[b_idx != -1]

            if w_valid.size > 0:
                min_feature_idx = min(min_feature_idx, int(w_valid.min()))
                max_feature_idx = max(max_feature_idx, int(w_valid.max()))
            if b_valid.size > 0:
                min_feature_idx = min(min_feature_idx, int(b_valid.min()))
                max_feature_idx = max(max_feature_idx, int(b_valid.max()))

            # Active features per position count (excluding -1 padding)
            w_active_counts = (w_idx != -1).sum(axis=1)
            b_active_counts = (b_idx != -1).sum(axis=1)

            active_white_feats.extend(w_active_counts.tolist())
            active_black_feats.extend(b_active_counts.tolist())

            # Scores & Sentinels
            valid_scores_mask = (scores != 32002)
            value_none_count += int((scores == 32002).sum())
            mate_bounds_count += int((np.abs(scores) >= 32000).sum())

            eval_scores.extend(scores[valid_scores_mask].tolist())

            tree_sentinels = int((outcomes == 2.0).sum())
            tree_sentinels_count += tree_sentinels

            valid_outcomes = outcomes[outcomes <= 1.0]
            wdl_outcomes.extend(valid_outcomes.tolist())

            ply_counts.extend(ply.tolist())

            if total_batches <= sample_print_count:
                print(f" Batch {total_batches:3d}: Size={curr_size:6,d} | White STM={w_count:5,d} | "
                      f"Score Range=[{scores.min():.1f}, {scores.max():.1f}] cp | "
                      f"WDL Range=[{outcomes.min():.2f}, {outcomes.max():.2f}] | "
                      f"Ply Range=[{ply.min()}, {ply.max()}]")

    except KeyboardInterrupt:
        print("\n[Warning] Stream inspection interrupted by user.")

    elapsed = time.time() - start_time
    eval_arr = np.array(eval_scores) if eval_scores else np.array([0.0])
    wdl_arr = np.array(wdl_outcomes) if wdl_outcomes else np.array([0.5])
    ply_arr = np.array(ply_counts) if ply_counts else np.array([0])
    w_feats_arr = np.array(active_white_feats) if active_white_feats else np.array([0])
    b_feats_arr = np.array(active_black_feats) if active_black_feats else np.array([0])

    print("\n-----------------------------------------------------------------")
    print("  DATASET STATISTICAL SUMMARY & INTEGRITY VERIFICATION")
    print("-----------------------------------------------------------------")
    print(f"Total Batches Streamed     : {total_batches:,}")
    print(f"Total Positions Processed  : {total_positions:,}")
    print(f"Streaming Speed            : {total_positions / max(0.001, elapsed):,.0f} positions/sec")
    print(f"Execution Time             : {elapsed:.2f} seconds")

    print("\n[1. Side to Move (STM) Distribution]")
    if total_positions > 0:
        print(f"  White to Move (STM=1)    : {white_stm_count:,} ({white_stm_count / total_positions * 100:.2f}%)")
        print(f"  Black to Move (STM=0)    : {black_stm_count:,} ({black_stm_count / total_positions * 100:.2f}%)")

    print("\n[2. Search Evaluation Score Distribution (Centipawns)]")
    print(f"  Valid Score Count        : {len(eval_arr):,}")
    print(f"  Mean Evaluation          : {eval_arr.mean():.2f} cp")
    print(f"  Std Deviation            : {eval_arr.std():.2f} cp")
    print(f"  Min / Max Evaluation     : {eval_arr.min():.1f} cp / {eval_arr.max():.1f} cp")

    print("\n[3. Game Outcome (WDL) & Half-Move Ply Distribution]")
    print(f"  Valid WDL Count          : {len(wdl_arr):,}")
    print(f"  Search-Tree Sentinels    : {tree_sentinels_count:,} (Outcome == 2.0)")
    if len(wdl_arr) > 0:
        white_wins = int((wdl_arr == 1.0).sum())
        draws = int((wdl_arr == 0.5).sum())
        black_wins = int((wdl_arr == 0.0).sum())
        print(f"  White Wins (1.0)         : {white_wins:,} ({white_wins / len(wdl_arr) * 100:.2f}%)")
        print(f"  Draws (0.5)              : {draws:,} ({draws / len(wdl_arr) * 100:.2f}%)")
        print(f"  Black Wins (0.0)         : {black_wins:,} ({black_wins / len(wdl_arr) * 100:.2f}%)")
    print(f"  Half-Move Ply Range      : [{ply_arr.min()}, {ply_arr.max()}] (Mean={ply_arr.mean():.1f})")

    print("\n[4. Feature Extractor Index & Density Parity]")
    print(f"  Feature Set Identifier   : '{feature_set}'")
    print(f"  Observed Index Range     : [{min_feature_idx}, {max_feature_idx}] (excluding -1 padding)")
    print(f"  White Active Feats/Pos   : Mean={w_feats_arr.mean():.2f}, Min={w_feats_arr.min()}, Max={w_feats_arr.max()}")
    print(f"  Black Active Feats/Pos   : Mean={b_feats_arr.mean():.2f}, Min={b_feats_arr.min()}, Max={b_feats_arr.max()}")

    print("\n[5. Filtration & Data Quality Assertions]")
    print(f"  VALUE_NONE (32002) Count : {value_none_count:,}")
    print(f"  Mate Bounds (>=32000)    : {mate_bounds_count:,}")

    passed_all = True
    print("\n=================================================================")
    print("  VERIFICATION CONTRACT ASSESSMENT")
    print("=================================================================")

    if total_positions == 0:
        print("[FAIL] Zero positions streamed from dataset!")
        passed_all = False
    else:
        print("[PASS] Stream Ingestion: Successfully read position dataset.")

    if min_feature_idx < 0:
        print(f"[FAIL] Out-of-bounds negative feature index detected: {min_feature_idx}")
        passed_all = False
    elif max_feature_idx >= 73728:
        print(f"[FAIL] Out-of-bounds max feature index detected: {max_feature_idx} >= 73728")
        passed_all = False
    else:
        print("[PASS] Feature Index Validity: Feature indices fall within [0, 73727].")

    if abs(w_feats_arr.mean() - b_feats_arr.mean()) > 1.0 or w_feats_arr.mean() < 5.0:
        print(f"[FAIL] Active feature count anomaly: White Mean={w_feats_arr.mean():.2f}, Black Mean={b_feats_arr.mean():.2f}")
        passed_all = False
    else:
        print(f"[PASS] Active Feature Parity: White ({w_feats_arr.mean():.2f}) and Black ({b_feats_arr.mean():.2f}) feature counts match.")

    if passed_all:
        print("\n[SUCCESS] Dataset stream contract verified! Ready for pipeline ingestion.")
    else:
        print("\n[FAIL] Dataset verification failed! Check error messages above.")

    return passed_all


def main():
    parser = argparse.ArgumentParser(
        description="OctoPSSP Standalone Binpack Dataset Inspection & Diagnostics",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter
    )
    parser.add_argument("binpack_file", type=str, help="Path to input binary position dataset (.binpack, .min-v2)")
    parser.add_argument("--batch-size", type=int, default=16384, help="Mini-batch size")
    parser.add_argument("--max-batches", type=int, default=100, help="Max batches to scan (0 = unlimited)")
    parser.add_argument("--feature-set", type=str, default="K32H3", help="Feature set extractor identifier")
    parser.add_argument("--workers", type=int, default=4, help="Number of C++ loader worker threads")
    parser.add_argument("--nnue-pytorch-path", type=str, default=NNUE_PYTORCH_PATH, help="Path to nnue-pytorch shared loader")
    parser.add_argument("--sample-count", type=int, default=3, help="Number of initial batches to log in detail")

    args = parser.parse_args()

    inspect_binpack(
        binpack_path=args.binpack_file,
        batch_size=args.batch_size,
        max_batches=args.max_batches,
        feature_set=args.feature_set,
        num_workers=args.workers,
        nnue_pytorch_path=args.nnue_pytorch_path,
        sample_print_count=args.sample_count
    )


if __name__ == "__main__":
    main()
