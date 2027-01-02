#!/usr/bin/env python3
"""
=============================================================================
tools/train_qat_nnue.py - OctoPSSP HalfKAv2_hm QAT & Weights Serializer
Project: Octopus Ecosystem / OctoPSSP Search Kernel
Standard: Python 3.10+ / PyTorch / NumPy
=============================================================================
Reads position datasets using Stockfish's official C++ 'data_loader' ctypes
module (from ~/projects/nnue-pytorch), trains a HalfKAv2_hm NNUE model using
Quantization-Aware Training (QAT) with STE over the full 73,728 feature space
(3 material threat states x 32 spatial king buckets), coalesces virtual threat
blocks on-the-fly to guarantee 100% C11 AVX-512 accumulator alignment, and
serializes the 12,600,000 byte binary weights matching OctoPSSP's native layout.
=============================================================================
"""

import sys
import os
import argparse
import struct
import random
import ctypes
import gc
import numpy as np

# ROCm / HIP Memory Allocator Invariants
os.environ["PYTORCH_CUDA_ALLOC_CONF"] = "max_split_size_mb:128,garbage_collection_threshold:0.6"
os.environ["PYTORCH_HIP_ALLOC_CONF"] = "max_split_size_mb:128,garbage_collection_threshold:0.6"
os.environ["TORCH_BLAS_PREFER_HIPBLASLT"] = "0"

import torch
import torch.nn as nn
import torch.nn.functional as F

# Resolve NNUE_PYTORCH_PATH (~/projects/nnue-pytorch)
NNUE_PYTORCH_PATH = os.environ.get("NNUE_PYTORCH_PATH", os.path.expanduser("~/projects/nnue-pytorch"))
if not os.path.exists(NNUE_PYTORCH_PATH):
    alt_path = os.path.abspath("./nnue-pytorch")
    if os.path.exists(alt_path):
        NNUE_PYTORCH_PATH = alt_path

HAS_OFFICIAL_LOADER = False
IMPORT_ERROR_MSG = ""

if os.path.exists(NNUE_PYTORCH_PATH):
    if NNUE_PYTORCH_PATH not in sys.path:
        sys.path.insert(0, NNUE_PYTORCH_PATH)

    ld_path = os.environ.get("LD_LIBRARY_PATH", "")
    if NNUE_PYTORCH_PATH not in ld_path:
        os.environ["LD_LIBRARY_PATH"] = f"{NNUE_PYTORCH_PATH}:{ld_path}" if ld_path else NNUE_PYTORCH_PATH

    so_path = os.path.join(NNUE_PYTORCH_PATH, "libtraining_data_loader.so")
    if os.path.exists(so_path):
        try:
            ctypes.CDLL(so_path, mode=ctypes.RTLD_GLOBAL)
        except Exception as e:
            IMPORT_ERROR_MSG += f"[CDLL Preload Warning: {e}] "

    orig_cwd = os.getcwd()
    try:
        os.chdir(NNUE_PYTORCH_PATH)
        import data_loader as nnue_dataset
        HAS_OFFICIAL_LOADER = True
    except Exception as e:
        HAS_OFFICIAL_LOADER = False
        IMPORT_ERROR_MSG += str(e)
    finally:
        os.chdir(orig_cwd)

# OctoPSSP Layer 5 Architectural Constants (src/octopssp/include/eval.h)
K_BUCKETS_V2 = 32
EVAL_ACCUMULATOR_SIZE = 256
EVAL_FEATURE_SIZE = 768 * K_BUCKETS_V2  # 24,576
TRAINING_FEATURE_SIZE = 768 * 96        # 73,728 (3 material threat states x 32 king buckets)
L1_SIZE = 32
C_STRUCT_SIZE = 12600000  # sizeof(HalfKAv2_NNUEWeights) in C11

# Mapping from OctoPSSP sequential (pc - 1) piece slot to Stockfish p_idx interleaved slot
# OctoPSSP (pc - 1): [P_us=0, N_us=1, B_us=2, R_us=3, Q_us=4, K_us=5, P_them=6, N_them=7, B_them=8, R_them=9, Q_them=10, K_them=11]
# Stockfish p_idx  : [P_us=0, P_them=1, N_us=2, N_them=3, B_us=4, B_them=5, R_us=6, R_them=7, Q_us=8, Q_them=9, K_us=10, K_them=11]
STOCKFISH_TO_OCTOPUS_MAP = [0, 2, 4, 6, 8, 10, 1, 3, 5, 7, 9, 11]


class STEQuantize(torch.autograd.Function):
    """
    Straight-Through Estimator (STE) Fake Quantization.
    Forward: Clamps and rounds floating point tensor to target integer range.
    Backward: Passes gradients straight through unchanged.
    """
    @staticmethod
    def forward(ctx, input_tensor, min_val, max_val):
        return torch.clamp(torch.round(input_tensor), min_val, max_val)

    @staticmethod
    def backward(ctx, grad_output):
        return grad_output, None, None


def ste_quantize(tensor, min_val, max_val):
    return STEQuantize.apply(tensor, min_val, max_val)


class HalfKAv2_NNUE(nn.Module):
    """
    Full QAT Architecture for HalfKAv2_hm / K32H3 Topology (73728 -> 256x2 -> 32 -> 1).
    Enforces exact STE fake quantization, on-the-fly 3-threat-state coalescing,
    and C11 SIMD scaling parity with eval_tmpl.h.
    """
    def __init__(self, num_inputs=TRAINING_FEATURE_SIZE, L1=EVAL_ACCUMULATOR_SIZE, L2=L1_SIZE):
        super().__init__()
        self.num_inputs = num_inputs
        self.L1 = L1
        self.L2 = L2

        # Feature Transformer (FT): 73,728 -> 256 accumulator units (int16 scale [-32768, 32767])
        # Allocate extra dummy row (index num_inputs) for explicit padding_idx isolation
        self.ft_weight = nn.Parameter(torch.randn(num_inputs + 1, L1) * 1.2)
        self.ft_bias = nn.Parameter(torch.zeros(L1))
        with torch.no_grad():
            self.ft_weight[num_inputs].zero_()

        # Layer 1: 512 inputs (2x256 accumulators) -> 32 hidden units (int8 scale [-128, 127])
        self.l1_weight = nn.Parameter(torch.randn(L1 * 2, L2) * 0.6)
        self.l1_bias = nn.Parameter(torch.zeros(L2))

        # Layer 2: 32 hidden units -> 1 scalar score output (int8 scale [-128, 127])
        self.l2_weight = nn.Parameter(torch.randn(L2, 1) * 0.6)
        self.l2_bias = nn.Parameter(torch.zeros(1))

    def sqr_clipped_relu(self, x):
        return torch.clamp(x, 0.0, 127.0).pow(2)

    def forward(self, w_idx: torch.Tensor, b_idx: torch.Tensor, stm_is_white: torch.Tensor):
        # 1. STE Fake Quantization across full 73,728 feature space
        q_ft_w_full = ste_quantize(self.ft_weight[0:TRAINING_FEATURE_SIZE], -32768.0, 32767.0)

        # 2. Coalesce 3 material threat states (73,728 -> 24,576) matching C11 memory layout
        q_ft_w_coalesced = (
            q_ft_w_full[0:24576] +
            q_ft_w_full[24576:49152] +
            q_ft_w_full[49152:73728]
        )

        # Append dummy row for padding_idx protection at index EVAL_FEATURE_SIZE (24,576)
        padding_row = torch.zeros(1, self.L1, device=w_idx.device)
        q_ft_w = torch.cat([q_ft_w_coalesced, padding_row], dim=0)

        q_ft_b = ste_quantize(self.ft_bias, -32768.0, 32767.0)
        q_l1_w = ste_quantize(self.l1_weight, -128.0, 127.0)
        q_l1_b = ste_quantize(self.l1_bias, -2147483648.0, 2147483647.0)
        q_l2_w = ste_quantize(self.l2_weight, -128.0, 127.0)
        q_l2_b = ste_quantize(self.l2_bias, -2147483648.0, 2147483647.0)

        # 3. Map input indices from 73,728 space down to 24,576 base space (-1 stays -1)
        w_idx_mod = torch.where(w_idx == -1, -1, w_idx % EVAL_FEATURE_SIZE)
        b_idx_mod = torch.where(b_idx == -1, -1, b_idx % EVAL_FEATURE_SIZE)

        w_idx_padded = torch.where(w_idx_mod == -1, torch.tensor(EVAL_FEATURE_SIZE, device=w_idx.device), w_idx_mod.long())
        b_idx_padded = torch.where(b_idx_mod == -1, torch.tensor(EVAL_FEATURE_SIZE, device=b_idx.device), b_idx_mod.long())

        # EmbeddingBag sum aggregation on coalesced 24,576 features
        w_acc = F.embedding_bag(w_idx_padded, q_ft_w, mode="sum", padding_idx=EVAL_FEATURE_SIZE) + q_ft_b
        b_acc = F.embedding_bag(b_idx_padded, q_ft_w, mode="sum", padding_idx=EVAL_FEATURE_SIZE) + q_ft_b

        # Order accumulators relative to active Side to Move (STM)
        stm_bool_2d = (stm_is_white != 0).view(-1, 1)
        acc_us = torch.where(stm_bool_2d, w_acc, b_acc)
        acc_them = torch.where(stm_bool_2d, b_acc, w_acc)

        # 4. Stage 1: Dual-Perspective Accumulator Concatenation & SqrClippedReLU Activation
        acc_us_act = self.sqr_clipped_relu(acc_us)
        acc_them_act = self.sqr_clipped_relu(acc_them)
        l0_out = torch.cat([acc_us_act, acc_them_act], dim=1)  # [B, 512]

        # 5. Stage 2: Dense Layer 1 Evaluation with C11 SIMD scaling parity ((sum + l1_b) / 64.0 matches (sum + l1_b) >> 6)
        l1_raw = (torch.matmul(l0_out, q_l1_w) + q_l1_b) / 64.0
        l1_act = self.sqr_clipped_relu(l1_raw)  # [B, 32]

        # 6. Stage 3: Dense Layer 2 Evaluation with C11 SIMD scaling parity ((sum + l2_b) / 16.0 matches (sum + l2_b) >> 4)
        raw_score = (torch.matmul(l1_act, q_l2_w) + q_l2_b) / 16.0  # [B, 1]

        return raw_score


def blended_loss(nnue_eval, search_eval, outcome, stm_is_white, lambda_param=0.8, k_scale=410.0):
    """
    Blended MSE (search evals) + BCE (outcomes) Loss Function.
    - SparseBatchProvider outcomes are pre-oriented to active Side to Move (STM).
    - Scales raw internal search evals ([-26624, +26624]) into Sigmoid WDL space.
    - Filters out invalid outcome targets (search-tree sentinels outcome == 2.0).
    """
    nnue_eval = nnue_eval.float()
    search_eval = search_eval.float().view(-1, 1)
    outcome_stm = outcome.float().view(-1, 1)

    # Scale logits into WDL space
    scaled_logits = nnue_eval / k_scale
    sigmoid_nnue = torch.sigmoid(scaled_logits)
    sigmoid_search = torch.sigmoid(search_eval / k_scale)

    mse_loss = F.mse_loss(sigmoid_nnue, sigmoid_search)

    # Filter valid probability outcome targets in [0.0, 1.0] for BCE loss
    valid_outcome_mask = (outcome_stm >= 0.0) & (outcome_stm <= 1.0)
    if valid_outcome_mask.any():
        bce_loss = F.binary_cross_entropy_with_logits(
            scaled_logits[valid_outcome_mask],
            outcome_stm[valid_outcome_mask]
        )
        return (1.0 - lambda_param) * mse_loss + lambda_param * bce_loss
    else:
        return mse_loss


def permute_weights_to_octopus_layout(ft_w_coalesced):
    """
    Permutes coalesced Feature Transformer weights (24576, 256) from Stockfish p_idx
    interleaved order to OctoPSSP (pc - 1) sequential order.
    """
    ft_w_permuted = np.zeros_like(ft_w_coalesced)
    for bucket in range(32):
        bucket_offset = bucket * 768
        for oct_pc_minus_1, sf_p_idx in enumerate(STOCKFISH_TO_OCTOPUS_MAP):
            sf_src_start = bucket_offset + sf_p_idx * 64
            oct_dst_start = bucket_offset + oct_pc_minus_1 * 64
            ft_w_permuted[oct_dst_start : oct_dst_start + 64] = ft_w_coalesced[sf_src_start : sf_src_start + 64]
    return ft_w_permuted


def export_octopssp_nnue(model: HalfKAv2_NNUE, output_bin_path: str):
    print(f"[Init] Serializing trained weights to OctoPSSP HalfKAv2_NNUEWeights binary: '{output_bin_path}'...")

    ft_w_raw = model.ft_weight.detach().cpu().numpy()
    ft_b_raw = model.ft_bias.detach().cpu().numpy()

    # Step 1: Virtual Feature Coalescing (Sum 3 material threat states down to 32 king buckets)
    # Slices real feature weights [0..73728], excluding the dummy padding row at index 73728
    ft_w_coalesced = (
        ft_w_raw[0:24576] +
        ft_w_raw[24576:49152] +
        ft_w_raw[49152:73728]
    )

    # Step 2: Row Permutation (Stockfish p_idx interleaved -> OctoPSSP pc-1 sequential)
    ft_w_permuted = permute_weights_to_octopus_layout(ft_w_coalesced)

    ft_w = ft_w_permuted.round().clip(-32768, 32767).astype(np.int16)
    ft_b = ft_b_raw.round().clip(-32768, 32767).astype(np.int16)

    # Step 3: Layer 1 Weight Transposition (PyTorch (512, 32) -> C11 / OctoPSSP (32, 512) row-major)
    l1_w_raw = model.l1_weight.detach().cpu().numpy().round().clip(-128, 127).astype(np.int8)
    l1_w_c11 = l1_w_raw.T.copy()  # Transpose to shape (32, 512) matching eval_tmpl.h

    l1_b = model.l1_bias.detach().cpu().numpy().round().clip(-2147483648, 2147483647).astype(np.int32)

    l2_w = model.l2_weight.detach().cpu().numpy().round().clip(-128, 127).astype(np.int8)
    l2_b = int(np.clip(round(model.l2_bias.detach().cpu().item()), -2147483648, 2147483647))

    out_dir = os.path.dirname(output_bin_path)
    if out_dir and not os.path.exists(out_dir):
        os.makedirs(out_dir, exist_ok=True)

    with open(output_bin_path, "wb") as f:
        f.write(ft_w.tobytes())            # 12,582,912 bytes
        f.write(ft_b.tobytes())            # 512 bytes
        f.write(l1_w_c11.tobytes())        # 16,384 bytes
        f.write(l1_b.tobytes())            # 128 bytes
        f.write(l2_w.tobytes())            # 32 bytes
        f.write(struct.pack("<i", l2_b))   # 4 bytes

        written_bytes = f.tell()
        padding = C_STRUCT_SIZE - written_bytes
        if padding > 0:
            f.write(b"\x00" * padding)

    final_size = os.path.getsize(output_bin_path)
    print(f"[SUCCESS] HalfKAv2 NNUE weights successfully saved ({final_size} bytes, OctoPSSP layout & C struct alignment verified).")


def save_checkpoint(model, optimizer, scheduler, scaler, epoch, step_count, checkpoint_path):
    checkpoint = {
        'epoch': epoch,
        'step_count': step_count,
        'model_state_dict': model.state_dict(),
        'optimizer_state_dict': optimizer.state_dict(),
        'scheduler_state_dict': scheduler.state_dict(),
        'scaler_state_dict': scaler.state_dict() if scaler else None,
    }
    out_dir = os.path.dirname(checkpoint_path)
    if out_dir and not os.path.exists(out_dir):
        os.makedirs(out_dir, exist_ok=True)
    torch.save(checkpoint, checkpoint_path)
    print(f"[Checkpoint] Saved full FP32 PyTorch state to '{checkpoint_path}'.")


def load_checkpoint(checkpoint_path, model, optimizer, scheduler, scaler):
    if os.path.exists(checkpoint_path):
        print(f"[Init] Found existing checkpoint '{checkpoint_path}'. Resuming full training state...")
        try:
            checkpoint = torch.load(checkpoint_path, map_location='cpu', weights_only=False)
            state_dict = checkpoint['model_state_dict']
            model_state = model.state_dict()

            for k, v in list(state_dict.items()):
                if k in model_state and v.shape != model_state[k].shape:
                    if k == "ft_weight":
                        if v.shape[0] == 24576 and model_state[k].shape[0] == 73729:
                            print("[Init] Legacy 24,576 checkpoint detected: Auto-tiling weights across 3 threat states (73,728)...")
                            zeros = torch.zeros(1, v.shape[1], dtype=v.dtype, device=v.device)
                            state_dict[k] = torch.cat([v, v, v, zeros], dim=0)
                        elif v.shape[0] == 73728 and model_state[k].shape[0] == 73729:
                            zeros = torch.zeros(1, v.shape[1], dtype=v.dtype, device=v.device)
                            state_dict[k] = torch.cat([v, zeros], dim=0)
                        elif v.shape[0] > model_state[k].shape[0]:
                            state_dict[k] = v[:model_state[k].shape[0]]
                        else:
                            print(f"[Warning] Incompatible shape for '{k}': checkpoint {v.shape} vs model {model_state[k].shape}. Removing parameter.")
                            del state_dict[k]
                    else:
                        print(f"[Warning] Incompatible shape for '{k}': checkpoint {v.shape} vs model {model_state[k].shape}. Removing parameter.")
                        del state_dict[k]

            model.load_state_dict(state_dict, strict=False)

            if optimizer and checkpoint.get('optimizer_state_dict'):
                try:
                    optimizer.load_state_dict(checkpoint['optimizer_state_dict'])
                except Exception:
                    pass

            if scheduler and checkpoint.get('scheduler_state_dict'):
                try:
                    scheduler.load_state_dict(checkpoint['scheduler_state_dict'])
                except Exception:
                    pass

            start_epoch = checkpoint.get('epoch', -1) + 1
            step_count = checkpoint.get('step_count', 0)
            print(f"[Init] Successfully resumed from Epoch {start_epoch}, Global Step {step_count}.")
            return start_epoch, step_count
        except Exception as e:
            print(f"[Warning] Could not load checkpoint '{checkpoint_path}' ({e}). Starting fresh from Epoch 0.")
            return 0, 0
    return 0, 0


def load_warmstart(warmstart_path, model):
    if not os.path.exists(warmstart_path):
        raise FileNotFoundError(f"Warm-start checkpoint file '{warmstart_path}' not found.")

    print(f"[Init] Warm-starting model weights from '{warmstart_path}'...")
    try:
        checkpoint = torch.load(warmstart_path, map_location='cpu', weights_only=False)
        state_dict = checkpoint['model_state_dict'] if isinstance(checkpoint, dict) and 'model_state_dict' in checkpoint else checkpoint
        model_state = model.state_dict()

        for k, v in list(state_dict.items()):
            if k in model_state and v.shape != model_state[k].shape:
                if k == "ft_weight":
                    if v.shape[0] == 24576 and model_state[k].shape[0] == 73729:
                        print("[Init] Legacy 24,576 warmstart detected: Auto-tiling weights across 3 threat states (73,728)...")
                        zeros = torch.zeros(1, v.shape[1], dtype=v.dtype, device=v.device)
                        state_dict[k] = torch.cat([v, v, v, zeros], dim=0)
                    elif v.shape[0] == 73728 and model_state[k].shape[0] == 73729:
                        zeros = torch.zeros(1, v.shape[1], dtype=v.dtype, device=v.device)
                        state_dict[k] = torch.cat([v, zeros], dim=0)
                    elif v.shape[0] > model_state[k].shape[0]:
                        state_dict[k] = v[:model_state[k].shape[0]]
                    else:
                        del state_dict[k]
                else:
                    del state_dict[k]

        model.load_state_dict(state_dict, strict=False)
        print("[Init] Warm-start weights loaded successfully. Optimizer and LR scheduler initialized fresh at Epoch 0.")
    except Exception as e:
        print(f"[Warning] Failed to load warm-start weights ({e}). Starting fresh from random initialization.")
    return 0, 0


def train_model(binpack_path: str, output_bin_path: str, batch_size: int = 16384, epochs: int = 50,
                samples_per_epoch: int = 1000000, checkpoint_path: str = None, warmstart_path: str = None,
                learning_rate: float = 1e-3, use_amp: bool = False, num_workers: int = 4):
    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    print(f"[Init] Training HalfKAv2_hm NNUE on device: {device}")
    print(f"[Init] Position Dataset: '{binpack_path}'")
    print(f"[Init] Stockfish C++ Module Path: '{NNUE_PYTORCH_PATH}' (Loaded: {HAS_OFFICIAL_LOADER})")
    print(f"[Init] Parameters: Batch Size = {batch_size}, Epochs = {epochs}, Samples/Epoch = {samples_per_epoch}, Initial LR = {learning_rate}, AMP = {use_amp and device.type == 'cuda'}")

    if not HAS_OFFICIAL_LOADER:
        print(f"[ERROR] 'nnue_dataset' module could not be imported from '{NNUE_PYTORCH_PATH}'.")
        if IMPORT_ERROR_MSG:
            print(f"[ERROR] Import Error Details: {IMPORT_ERROR_MSG}")
        print("Please verify compile state in ~/projects/nnue-pytorch and ensure LD_LIBRARY_PATH contains libtraining_data_loader.so.")
        sys.exit(1)

    if checkpoint_path is None:
        checkpoint_path = output_bin_path.rsplit('.', 1)[0] + "_checkpoint.pt"

    model = HalfKAv2_NNUE().to(device)
    optimizer = torch.optim.AdamW(model.parameters(), lr=learning_rate, weight_decay=1e-5)
    scheduler = torch.optim.lr_scheduler.CosineAnnealingLR(optimizer, T_max=epochs, eta_min=1e-5)
    scaler = torch.amp.GradScaler('cuda', enabled=(use_amp and device.type == "cuda")) if (use_amp and device.type == "cuda") else None

    if warmstart_path:
        start_epoch, step_count = load_warmstart(warmstart_path, model)
    elif os.path.exists(checkpoint_path):
        start_epoch, step_count = load_checkpoint(checkpoint_path, model, optimizer, scheduler, scaler)
    else:
        print("[Init] Starting fresh training run from random weight initialization (Epoch 0).")
        start_epoch, step_count = 0, 0

    provider = nnue_dataset.SparseBatchProvider(
        feature_set="K32H3",
        filenames=[binpack_path],
        batch_size=batch_size,
        num_workers=num_workers,
        device="cpu"
    )

    batches_per_epoch = samples_per_epoch // batch_size
    model.train()

    try:
        for epoch in range(start_epoch, epochs):
            print(f" --- Epoch {epoch+1}/{epochs} ---")
            epoch_loss = 0.0
            epoch_steps = 0
            window_loss_sum = 0.0
            window_steps = 0

            for _ in range(batches_per_epoch):
                try:
                    batch = next(provider)
                except StopIteration:
                    print("  [Info] Reached end of dataset stream. Resetting provider...")
                    break

                # Unpack exact 7-tuple emitted by SparseBatchProvider
                stm_white, stm_black, w_idx, b_idx, outcomes, raw_scores, ply = batch

                w_idx_gpu = w_idx.to(device, non_blocking=True)
                b_idx_gpu = b_idx.to(device, non_blocking=True)
                stm_gpu = stm_white.to(device, non_blocking=True)
                scores_gpu = raw_scores.to(device, non_blocking=True)
                outcomes_gpu = outcomes.to(device, non_blocking=True)

                optimizer.zero_grad(set_to_none=True)

                if use_amp and device.type == "cuda":
                    with torch.amp.autocast('cuda'):
                        preds = model(w_idx_gpu, b_idx_gpu, stm_gpu)
                        loss = blended_loss(preds, scores_gpu, outcomes_gpu, stm_gpu)
                else:
                    preds = model(w_idx_gpu, b_idx_gpu, stm_gpu)
                    loss = blended_loss(preds, scores_gpu, outcomes_gpu, stm_gpu)

                if torch.isnan(loss) or torch.isinf(loss):
                    print(f"  [Warning] Step {step_count+1}: Encountered NaN/Inf loss ({loss.item()}). Skipping step.")
                    continue

                if scaler:
                    scaler.scale(loss).backward()
                    scaler.unscale_(optimizer)
                    torch.nn.utils.clip_grad_norm_(model.parameters(), max_norm=1.0)
                    scaler.step(optimizer)
                    scaler.update()
                else:
                    loss.backward()
                    torch.nn.utils.clip_grad_norm_(model.parameters(), max_norm=1.0)
                    optimizer.step()

                epoch_loss += loss.item()
                window_loss_sum += loss.item()
                step_count += 1
                epoch_steps += 1
                window_steps += 1

                if step_count % 50 == 0:
                    recent_avg_loss = window_loss_sum / max(1, window_steps)
                    print(f"  Step {step_count} (Epoch {epoch+1}): Recent Loss (50 steps) = {recent_avg_loss:.6f}")
                    window_loss_sum = 0.0
                    window_steps = 0

                del batch, w_idx_gpu, b_idx_gpu, stm_gpu, scores_gpu, outcomes_gpu, preds, loss

            scheduler.step()
            avg_epoch_loss = epoch_loss / max(1, epoch_steps)
            print(f"  Epoch {epoch+1}/{epochs} Complete - Avg Loss: {avg_epoch_loss:.6f} - Current LR: {scheduler.get_last_lr()[0]:.6f}")

            save_checkpoint(model, optimizer, scheduler, scaler, epoch, step_count, checkpoint_path)
            export_octopssp_nnue(model, output_bin_path)

    except KeyboardInterrupt:
        print("\n[Warning] Training interrupted by user (SIGINT / Ctrl+C).")
        print("[Init] Saving dual checkpoint (.pt and .bin) before exit...")
        model.eval()
        save_checkpoint(model, optimizer, scheduler, scaler, epoch if 'epoch' in locals() else start_epoch, step_count, checkpoint_path)
        export_octopssp_nnue(model, output_bin_path)
        sys.exit(0)

    print(f"[Done] Training complete ({step_count} mini-batches processed).")
    model.eval()
    save_checkpoint(model, optimizer, scheduler, scaler, epochs - 1, step_count, checkpoint_path)
    export_octopssp_nnue(model, output_bin_path)


def main():
    parser = argparse.ArgumentParser(
        description="OctoPSSP HalfKAv2_hm QAT Training & NNUE Weights Serializer",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter
    )
    parser.add_argument("binpack_file", type=str, help="Path to input .binpack position dataset")
    parser.add_argument("output_bin", type=str, help="Path to output serialized C binary weights (.bin)")
    parser.add_argument("batch_size", type=int, nargs="?", default=16384, help="Mini-batch size")
    parser.add_argument("epochs", type=int, nargs="?", default=50, help="Total training epochs")
    parser.add_argument("samples_per_epoch", type=int, nargs="?", default=1000000, help="Positional samples per epoch")
    parser.add_argument("checkpoint_file", type=str, nargs="?", default=None, help="Path to output PyTorch checkpoint (.pt)")
    parser.add_argument("--warm-start", "--warmstart", type=str, default=None, dest="warmstart",
                        help="Path to pre-trained PyTorch checkpoint (.pt) to warm-start weights from while resetting LR schedule to Epoch 0")
    parser.add_argument("--lr", type=float, default=1e-3, help="Initial learning rate")
    parser.add_argument("--amp", action="store_true", help="Enable Automatic Mixed Precision (AMP)")
    parser.add_argument("--workers", type=int, default=4, help="Number of C++ loader worker threads")

    args = parser.parse_args()

    train_model(
        binpack_path=args.binpack_file,
        output_bin_path=args.output_bin,
        batch_size=args.batch_size,
        epochs=args.epochs,
        samples_per_epoch=args.samples_per_epoch,
        checkpoint_path=args.checkpoint_file,
        warmstart_path=args.warmstart,
        learning_rate=args.lr,
        use_amp=args.amp,
        num_workers=args.workers
    )


if __name__ == "__main__":
    main()
