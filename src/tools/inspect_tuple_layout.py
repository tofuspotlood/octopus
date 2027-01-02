#!/usr/bin/env python3
"""
=============================================================================
tools/inspect_tuple_layout.py - Raw Tuple Layout Inspector for SparseBatchProvider
Project: Octopus Ecosystem / OctoPSSP Search Kernel
Standard: Python 3.10+ / PyTorch / NumPy
=============================================================================
Raw tuple structure inspection utility for Stockfish binary position dataset batches.
Iterates over every returned tensor/array element in next(provider) and prints
its index, shape, data type, min, max, and first 5 sample values.
=============================================================================
"""

import sys
import os
import ctypes
import torch

NNUE_PYTORCH_PATH = os.environ.get("NNUE_PYTORCH_PATH", os.path.expanduser("~/projects/nnue-pytorch"))


def main():
    if not os.path.exists(NNUE_PYTORCH_PATH):
        alt_path = os.path.abspath("./nnue-pytorch")
        if os.path.exists(alt_path):
            nnue_pytorch_path = alt_path
        else:
            nnue_pytorch_path = NNUE_PYTORCH_PATH
    else:
        nnue_pytorch_path = NNUE_PYTORCH_PATH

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
    except Exception as e:
        print(f"[ERROR] Failed to import data_loader from '{nnue_pytorch_path}': {e}")
        sys.exit(1)
    finally:
        os.chdir(orig_cwd)

    binpack_path = sys.argv[1] if len(sys.argv) > 1 else "data/binpacks/test77-2022-01-jan-2tb7p.min-v2.binpack"
    feature_set = sys.argv[2] if len(sys.argv) > 2 else "K32H3"

    print("=================================================================")
    print("  RAW TUPLE LAYOUT INSPECTOR FOR SPARSEBATCHPROVIDER")
    print("=================================================================")
    print(f"[Init] Binpack Path        : '{binpack_path}'")
    print(f"[Init] Feature Set         : '{feature_set}'")
    print(f"[Init] Shared Library Path : '{nnue_pytorch_path}'")

    if not os.path.exists(binpack_path):
        print(f"[ERROR] Binpack file '{binpack_path}' does not exist.")
        sys.exit(1)

    try:
        provider = nnue_dataset.SparseBatchProvider(
            feature_set=feature_set,
            filenames=[binpack_path],
            batch_size=16384,
            num_workers=1,
            device="cpu"
        )
    except Exception as e:
        print(f"[ERROR] Failed to initialize SparseBatchProvider: {e}")
        sys.exit(1)

    batch = next(provider)

    print(f"\n[INFO] Total elements in returned tuple: {len(batch)}\n")
    for idx, elem in enumerate(batch):
        if isinstance(elem, torch.Tensor):
            flat = elem.reshape(-1)
            min_val = flat.min().item() if flat.numel() > 0 else float('nan')
            max_val = flat.max().item() if flat.numel() > 0 else float('nan')
            print(f"Index [{idx}]: Torch Tensor | Shape: {list(elem.shape)} | Dtype: {elem.dtype} | Min: {min_val:.2f} | Max: {max_val:.2f}")
            sample = flat[:5].tolist() if flat.numel() > 0 else []
            print(f"  First 5 samples: {sample}\n")
        else:
            try:
                arr = torch.tensor(elem)
                flat = arr.reshape(-1)
                min_val = flat.min().item() if flat.numel() > 0 else float('nan')
                max_val = flat.max().item() if flat.numel() > 0 else float('nan')
                print(f"Index [{idx}]: Non-Tensor ({type(elem).__name__}) | Size: {len(elem)} | Min: {min_val:.2f} | Max: {max_val:.2f}")
                sample = flat[:5].tolist() if flat.numel() > 0 else []
                print(f"  First 5 samples: {sample}\n")
            except Exception as ex:
                print(f"Index [{idx}]: Non-Tensor ({type(elem).__name__}) | Could not convert to tensor ({ex})\n")


if __name__ == "__main__":
    main()
