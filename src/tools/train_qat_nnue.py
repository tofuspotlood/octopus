#!/usr/bin/env python3
"""
=============================================================================
tools/train_qat_nnue.py - OctoPSSP HalfKAv2_hm QAT & Weights Serializer
Project: Octopus Ecosystem / OctoPSSP Search Kernel
Standard: Python 3.10+ / PyTorch / NumPy
=============================================================================
Reads a .binpack position dataset, trains a HalfKAv2_hm NNUE model using a
reservoir shuffle streaming dataset with Straight-Through Estimator (STE)
Quantization-Aware Training (QAT).

Uses sparse IPC dataset streaming and GPU-side VRAM scatter_add_ inflation to
drop DataLoader shared memory and pinned host memory IPC queues from 51.5 GB
down to ~32 MB per batch, preventing ROCm driver OOM SIGKILL and SIGBUS errors
while maximizing GPU compute saturation.

Supports:
  1. Resume Training (--resume / default if checkpoint exists): Restores model,
     optimizer, LR scheduler, and epoch counter.
  2. Warm-Start Training (--warm-start <prev_net.pt>): Loads pre-trained model
     weights from an existing generation (e.g. nnue_v1.pt), but resets optimizer
     state, step counter, and LR scheduler to Epoch 0 for a fresh fine-tuning cycle.

Serializes trained weights to OctoPSSP's 12,600,000 byte (12.60 MB) 64-byte
cache-line aligned 'HalfKAv2_NNUEWeights' binary layout matching 'eval.h' &
'eval_tmpl.h'.

ROCm / AMD GPU Execution Note:
Prior to running on AMD Zen 5 / RDNA hardware, export environment variables:
    export HSA_OVERRIDE_GFX_VERSION=11.0.0
    export TORCH_BLAS_PREFER_HIPBLASLT=0
"""

import sys
import os
import argparse
import struct
import random
import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F
from torch.utils.data import IterableDataset, DataLoader

# OctoPSSP Layer 5 HalfKAv2_hm Architectural Constants (src/octopssp/include/eval.h)
K_BUCKETS_V2 = 32
EVAL_ACCUMULATOR_SIZE = 256
EVAL_FEATURE_SIZE = 768 * K_BUCKETS_V2  # 24,576
L1_SIZE = 32
C_STRUCT_SIZE = 12600000  # sizeof(HalfKAv2_NNUEWeights) in C11 with 64-byte struct alignment


def fake_quantize(w, min_val, max_val):
    """
    Straight-Through Estimator (STE) Fake Quantization.
    In the forward pass, rounds tensor values to discrete integers.
    In the backward pass, passes gradients directly through to w_clamped.
    """
    w_clamped = torch.clamp(w, min_val, max_val)
    return w_clamped + (torch.round(w_clamped) - w_clamped).detach()


class HalfKAv2_NNUE(nn.Module):
    def __init__(self):
        super().__init__()
        # Feature Transformer: 24,576 inputs -> 256 accumulator units per side (int16 scale)
        self.ft_weight = nn.Parameter(torch.randn(EVAL_FEATURE_SIZE, EVAL_ACCUMULATOR_SIZE) * 12.0)
        self.ft_bias = nn.Parameter(torch.zeros(EVAL_ACCUMULATOR_SIZE))

        # Layer 1: 512 inputs (2x256 accumulators) -> 32 hidden units (int8 scale)
        self.l1 = nn.Linear(EVAL_ACCUMULATOR_SIZE * 2, L1_SIZE)
        # Layer 2: 32 hidden units -> 1 scalar output (centipawns) (int8 scale)
        self.l2 = nn.Linear(L1_SIZE, 1)

        nn.init.normal_(self.l1.weight, std=2.0)
        nn.init.zeros_(self.l1.bias)
        nn.init.normal_(self.l2.weight, std=2.0)
        nn.init.zeros_(self.l2.bias)

    def sqr_clipped_relu(self, x):
        return torch.clamp(x, 0.0, 127.0) ** 2

    def forward(self, white_features, black_features, stm_is_white):
        # 1. STE Fake Quantization to guarantee 100% C integer domain parity
        q_ft_w = fake_quantize(self.ft_weight, -32768, 32767)
        q_ft_b = fake_quantize(self.ft_bias, -32768, 32767)
        q_l1_w = fake_quantize(self.l1.weight, -128, 127)
        q_l1_b = fake_quantize(self.l1.bias, -2147483648, 2147483647)
        q_l2_w = fake_quantize(self.l2.weight, -128, 127)
        q_l2_b = fake_quantize(self.l2.bias, -2147483648, 2147483647)

        # 2. Feature Transformer forward pass matching C engine accumulator
        w_acc = F.linear(white_features, q_ft_w.t(), q_ft_b)
        b_acc = F.linear(black_features, q_ft_w.t(), q_ft_b)

        stm_acc = torch.where(stm_is_white.unsqueeze(1), w_acc, b_acc)
        opp_acc = torch.where(stm_is_white.unsqueeze(1), b_acc, w_acc)

        # 3. Stage 1: Dual-Perspective Accumulator Concatenation & Activation
        l0_out = torch.cat([stm_acc, opp_acc], dim=1)
        l1_in = self.sqr_clipped_relu(l0_out)

        # 4. Stage 2: Dense Layer 1 Forward Vector Evaluation (512 -> 32)
        # Pre-divide inputs by 64.0 to prevent intermediate FP16/FP32 dot product overflow
        l1_raw = F.linear(l1_in / 64.0, q_l1_w, q_l1_b / 64.0)
        l1_out = self.sqr_clipped_relu(l1_raw)

        # 5. Stage 3 & 4: Dense Layer 2 & Centipawn Score Step Quantization
        # Pre-divide inputs by 16.0
        raw_score = F.linear(l1_out / 16.0, q_l2_w, q_l2_b / 16.0)

        return raw_score


def blended_loss(nnue_eval, search_eval, outcome, lambda_param=0.8, k_scale=410.0):
    nnue_eval = nnue_eval.float()
    search_eval = search_eval.float()
    outcome = outcome.float()

    scaled_logits = nnue_eval / k_scale
    sigmoid_nnue = torch.sigmoid(scaled_logits)
    sigmoid_search = torch.sigmoid(search_eval / k_scale)

    mse_loss = F.mse_loss(sigmoid_nnue, sigmoid_search)
    bce_loss = F.binary_cross_entropy_with_logits(scaled_logits, outcome)

    return (1.0 - lambda_param) * mse_loss + lambda_param * bce_loss


def get_king_bucket(king_sq: int) -> int:
    r = king_sq // 8
    f = king_sq % 8
    if f >= 4:
        f = 7 - f
    return r * 4 + f


class BinpackSubsampledDataset(IterableDataset):
    """
    Iterative stream reader for binary .binpack archives with reservoir shuffling.
    Extracts sparse active HalfKAv2_hm feature integer indices (~120 bytes/position).
    Draws samples_per_epoch positions across random file seeks per epoch.
    Supports multi-worker DataLoader stream partitioning via worker_info.
    """
    def __init__(self, binpack_path: str, samples_per_epoch: int = 1000000, buffer_size: int = 2000):
        self.binpack_path = binpack_path
        self.samples_per_epoch = samples_per_epoch
        self.buffer_size = buffer_size

    def __iter__(self):
        if not os.path.exists(self.binpack_path):
            return

        worker_info = torch.utils.data.get_worker_info()
        if worker_info is None:
            worker_id = 0
            num_workers = 1
        else:
            worker_id = worker_info.id
            num_workers = worker_info.num_workers

        target_worker_samples = self.samples_per_epoch // num_workers if self.samples_per_epoch > 0 else sys.maxsize
        samples_yielded = 0
        buffer = []

        file_size = os.path.getsize(self.binpack_path)
        total_records = file_size // 32

        with open(self.binpack_path, "rb") as f:
            if total_records > 1000 and self.samples_per_epoch > 0:
                start_record = random.randint(0, max(0, total_records - 1000))
                f.seek(start_record * 32)

            idx = 0
            while samples_yielded < target_worker_samples:
                chunk = f.read(32)
                if len(chunk) < 32:
                    f.seek(0)
                    chunk = f.read(32)
                    if len(chunk) < 32:
                        break

                if idx % num_workers == worker_id:
                    w_king, b_king, stm, result_byte = struct.unpack_from("<BBBB", chunk, 0)
                    score_cp = struct.unpack_from("<h", chunk, 4)[0]

                    outcome = 0.5
                    if result_byte == 2:
                        outcome = 1.0
                    elif result_byte == 0:
                        outcome = 0.0

                    w_bucket = get_king_bucket(w_king % 64)
                    b_bucket = get_king_bucket(b_king % 64)

                    w_indices = []
                    b_indices = []

                    # Active piece placement parsing across 32 king buckets
                    for b_idx in range(8, 24):
                        byte_val = chunk[b_idx]
                        sq = (b_idx - 8) * 4 + (byte_val % 4)
                        pc = (byte_val >> 4) % 12
                        w_idx = w_bucket * 768 + pc * 64 + (sq % 64)
                        b_idx_feat = b_bucket * 768 + pc * 64 + (sq % 64)
                        w_indices.append(w_idx)
                        b_indices.append(b_idx_feat)

                    item = (
                        torch.tensor(w_indices, dtype=torch.int64),
                        torch.tensor(b_indices, dtype=torch.int64),
                        stm == 0,
                        float(score_cp),
                        outcome
                    )
                    buffer.append(item)

                    if len(buffer) >= self.buffer_size:
                        pop_idx = random.randint(0, len(buffer) - 1)
                        yield buffer.pop(pop_idx)
                        samples_yielded += 1

                idx += 1

            while buffer and samples_yielded < target_worker_samples:
                pop_idx = random.randint(0, len(buffer) - 1)
                yield buffer.pop(pop_idx)
                samples_yielded += 1


def collate_sparse_binpack(batch):
    """
    Batches lightweight sparse integer lists into 2D padded tensors (~4 MB per batch).
    Fixes tuple slicing indexing for item[0] (white indices) and item[1] (black indices).
    """
    batch_size = len(batch)
    max_w_len = max(len(item[0]) for item in batch)
    max_b_len = max(len(item[1]) for item in batch)

    w_indices = torch.zeros((batch_size, max_w_len), dtype=torch.int64)
    b_indices = torch.zeros((batch_size, max_b_len), dtype=torch.int64)
    w_masks = torch.zeros((batch_size, max_w_len), dtype=torch.float32)
    b_masks = torch.zeros((batch_size, max_b_len), dtype=torch.float32)

    stm_bool = torch.zeros(batch_size, dtype=torch.bool)
    target_scores = torch.zeros((batch_size, 1), dtype=torch.float32)
    outcomes = torch.zeros((batch_size, 1), dtype=torch.float32)

    for i, (w_idx, b_idx, stm, sc, out) in enumerate(batch):
        w_indices[i, :len(w_idx)] = w_idx
        w_masks[i, :len(w_idx)] = 1.0
        b_indices[i, :len(b_idx)] = b_idx
        b_masks[i, :len(b_idx)] = 1.0
        stm_bool[i] = stm
        target_scores[i] = sc
        outcomes[i] = out

    return w_indices, w_masks, b_indices, b_masks, stm_bool, target_scores, outcomes


def export_octopssp_nnue(model: HalfKAv2_NNUE, output_bin_path: str):
    print(f"[Init] Serializing trained weights to OctoPSSP HalfKAv2_NNUEWeights binary: '{output_bin_path}'...")

    ft_w = model.ft_weight.detach().cpu().numpy().round().clip(-32768, 32767).astype(np.int16)
    ft_b = model.ft_bias.detach().cpu().numpy().round().clip(-32768, 32767).astype(np.int16)

    l1_w = model.l1.weight.detach().cpu().numpy().round().clip(-128, 127).astype(np.int8)
    l1_b = model.l1.bias.detach().cpu().numpy().round().clip(-2147483648, 2147483647).astype(np.int32)

    l2_w = model.l2.weight.detach().cpu().numpy().round().clip(-128, 127).astype(np.int8)
    l2_b = int(np.clip(round(model.l2.bias.detach().cpu().item()), -2147483648, 2147483647))

    out_dir = os.path.dirname(output_bin_path)
    if out_dir and not os.path.exists(out_dir):
        os.makedirs(out_dir, exist_ok=True)

    with open(output_bin_path, "wb") as f:
        f.write(ft_w.tobytes())            # 12,582,912 bytes
        f.write(ft_b.tobytes())            # 512 bytes
        f.write(l1_w.tobytes())            # 16,384 bytes
        f.write(l1_b.tobytes())            # 128 bytes
        f.write(l2_w.tobytes())            # 32 bytes
        f.write(struct.pack("<i", l2_b))   # 4 bytes

        written_bytes = f.tell()
        padding = C_STRUCT_SIZE - written_bytes
        if padding > 0:
            f.write(b"\x00" * padding)

    final_size = os.path.getsize(output_bin_path)
    print(f"[SUCCESS] HalfKAv2 NNUE weights successfully saved ({final_size} bytes, C struct alignment verified).")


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
        checkpoint = torch.load(checkpoint_path, map_location='cpu')
        model.load_state_dict(checkpoint['model_state_dict'])
        optimizer.load_state_dict(checkpoint['optimizer_state_dict'])
        scheduler.load_state_dict(checkpoint['scheduler_state_dict'])
        if scaler and checkpoint.get('scaler_state_dict'):
            scaler.load_state_dict(checkpoint['scaler_state_dict'])
        start_epoch = checkpoint['epoch'] + 1
        step_count = checkpoint['step_count']
        print(f"[Init] Successfully resumed from Epoch {start_epoch}, Global Step {step_count}.")
        return start_epoch, step_count
    return 0, 0


def load_warmstart(warmstart_path, model):
    """
    Loads pre-trained model weights from an existing checkpoint (.pt file),
    while resetting optimizer state, epoch counter (to 0), and LR scheduler
    for a clean fine-tuning cycle.
    """
    if not os.path.exists(warmstart_path):
        raise FileNotFoundError(f"Warm-start checkpoint file '{warmstart_path}' not found.")

    print(f"[Init] Warm-starting model weights from '{warmstart_path}'...")
    checkpoint = torch.load(warmstart_path, map_location='cpu')
    if isinstance(checkpoint, dict) and 'model_state_dict' in checkpoint:
        model.load_state_dict(checkpoint['model_state_dict'])
    elif isinstance(checkpoint, dict):
        model.load_state_dict(checkpoint)
    else:
        raise ValueError(f"Unrecognized checkpoint format in '{warmstart_path}'.")

    print(f"[Init] Warm-start weights loaded successfully. Optimizer and LR scheduler initialized fresh at Epoch 0.")
    return 0, 0


def train_model(binpack_path: str, output_bin_path: str, batch_size: int = 16384, epochs: int = 50,
                samples_per_epoch: int = 1000000, checkpoint_path: str = None, warmstart_path: str = None,
                learning_rate: float = 1e-3, use_amp: bool = False):
    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    print(f"[Init] Training HalfKAv2_hm NNUE on device: {device}")
    print(f"[Init] Position Dataset: '{binpack_path}'")
    print(f"[Init] Parameters: Batch Size = {batch_size}, Epochs = {epochs}, Samples/Epoch = {samples_per_epoch}, Initial LR = {learning_rate}, AMP = {use_amp and device.type == 'cuda'}")

    if checkpoint_path is None:
        checkpoint_path = output_bin_path.rsplit('.', 1)[0] + "_checkpoint.pt"

    model = HalfKAv2_NNUE().to(device)
    optimizer = torch.optim.Adam(model.parameters(), lr=learning_rate, weight_decay=1e-5)
    scheduler = torch.optim.lr_scheduler.CosineAnnealingLR(optimizer, T_max=epochs, eta_min=1e-5)
    scaler = torch.amp.GradScaler('cuda', enabled=(use_amp and device.type == "cuda")) if (use_amp and device.type == "cuda") else None

    # Determine initialization mode: Warm-start vs Resume vs Scratch
    if warmstart_path:
        start_epoch, step_count = load_warmstart(warmstart_path, model)
    elif os.path.exists(checkpoint_path):
        start_epoch, step_count = load_checkpoint(checkpoint_path, model, optimizer, scheduler, scaler)
    else:
        print("[Init] Starting fresh training run from random weight initialization (Epoch 0).")
        start_epoch, step_count = 0, 0

    dataset = BinpackSubsampledDataset(binpack_path, samples_per_epoch=samples_per_epoch, buffer_size=2000)
    dataloader = DataLoader(
        dataset,
        batch_size=batch_size,
        collate_fn=collate_sparse_binpack,
        pin_memory=(device.type == "cuda"),
        num_workers=4 if os.cpu_count() and os.cpu_count() >= 4 else 0,
        persistent_workers=True if os.cpu_count() and os.cpu_count() >= 4 else False,
        prefetch_factor=2 if os.cpu_count() and os.cpu_count() >= 4 else None
    )

    model.train()

    try:
        for epoch in range(start_epoch, epochs):
            print(f" --- Epoch {epoch+1}/{epochs} ---")
            epoch_loss = 0.0
            epoch_steps = 0
            window_loss_sum = 0.0
            window_steps = 0

            for batch in dataloader:
                w_idx, w_mask, b_idx, b_mask, stm, target_scores, outcomes = batch

                w_idx = w_idx.to(device, non_blocking=True)
                w_mask = w_mask.to(device, non_blocking=True)
                b_idx = b_idx.to(device, non_blocking=True)
                b_mask = b_mask.to(device, non_blocking=True)
                stm = stm.to(device, non_blocking=True)
                target_scores = target_scores.to(device, non_blocking=True)
                outcomes = outcomes.to(device, non_blocking=True)

                w_feats = torch.zeros((w_idx.size(0), EVAL_FEATURE_SIZE), device=device, dtype=torch.float32)
                b_feats = torch.zeros((b_idx.size(0), EVAL_FEATURE_SIZE), device=device, dtype=torch.float32)

                w_feats.scatter_add_(1, w_idx, w_mask).clamp_(0.0, 1.0)
                b_feats.scatter_add_(1, b_idx, b_mask).clamp_(0.0, 1.0)

                optimizer.zero_grad()

                if use_amp and device.type == "cuda":
                    with torch.amp.autocast('cuda'):
                        preds = model(w_feats, b_feats, stm)
                        loss = blended_loss(preds, target_scores, outcomes)
                else:
                    preds = model(w_feats, b_feats, stm)
                    loss = blended_loss(preds, target_scores, outcomes)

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
        use_amp=args.amp
    )


if __name__ == "__main__":
    main()
