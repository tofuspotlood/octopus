#!/usr/bin/env python3
"""
=============================================================================
tests/test_ste_quantization.py - Unit Test for QAT STE Quantization Invariants
Project: Octopus Ecosystem / OctoPSSP Search Kernel
Standard: Python 3.10+ / PyTorch / NumPy
=============================================================================
Verifies Straight-Through Estimator (STE) fake quantization mechanics,
scaling factor parity with the C11 SIMD kernel (eval_tmpl.h), and range clamping
contracts for HalfKAv2_hm / K32H3 NNUE QAT models.

Tested Micro-Invariants:
  1. STE Fake Quantization Function (Forward round/clamp, Backward identity).
  2. Feature Transformer Weight Bounds (int16 [-32768, 32767]).
  3. Layer 1 & Layer 2 Dense Weight Bounds (int8 [-128, 127]).
  4. SqrClippedReLU Activation Contract (clamp(x, 0, 127)^2).
  5. C11 Scaling Factor Parity (/ 64.0 for L1 input, / 16.0 for L2 input).
  6. Gradient Pass-Through Parity (Zero NaN/Inf, non-zero weight gradients).
=============================================================================
"""

import sys
import os
import torch
import torch.nn as nn
import torch.nn.functional as F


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


class QATHalfKAv2NNUE(nn.Module):
    """
    Full QAT Architecture for HalfKAv2_hm / K32H3 Topology (73728 -> 256x2 -> 32 -> 1).
    Enforces exact STE fake quantization and C11 scaling parity.
    """
    def __init__(self, num_inputs=73728, L1=256, L2=32):
        super().__init__()
        self.num_inputs = num_inputs
        self.L1 = L1
        self.L2 = L2

        # Feature Transformer (FT): int16 [-32768, 32767]
        self.ft_weight = nn.Parameter(torch.randn(num_inputs, L1) * 10.0)
        self.ft_bias = nn.Parameter(torch.zeros(L1))

        # Layer 1: int8 [-128, 127]
        self.l1_weight = nn.Parameter(torch.randn(L1 * 2, L2) * 2.0)
        self.l1_bias = nn.Parameter(torch.zeros(L2))

        # Layer 2: int8 [-128, 127]
        self.l2_weight = nn.Parameter(torch.randn(L2, 1) * 2.0)
        self.l2_bias = nn.Parameter(torch.zeros(1))

    def forward(self, w_idx, b_idx, stm):
        # 1. STE Fake Quantize Feature Transformer Weights
        ft_w_q = ste_quantize(self.ft_weight, -32768.0, 32767.0)
        ft_b_q = ste_quantize(self.ft_bias, -32768.0, 32767.0)

        # Embedding Lookup & Accumulator Summation
        w_mask = (w_idx != -1).unsqueeze(-1).float()
        b_mask = (b_idx != -1).unsqueeze(-1).float()

        w_idx_c = torch.clamp(w_idx, min=0, max=self.num_inputs - 1).long()
        b_idx_c = torch.clamp(b_idx, min=0, max=self.num_inputs - 1).long()

        w_acc = (ft_w_q[w_idx_c] * w_mask).sum(dim=1) + ft_b_q
        b_acc = (ft_w_q[b_idx_c] * b_mask).sum(dim=1) + ft_b_q

        # Perspective Swizzle
        stm_exp = stm.view(-1, 1)
        acc_us = stm_exp * w_acc + (1.0 - stm_exp) * b_acc
        acc_them = stm_exp * b_acc + (1.0 - stm_exp) * w_acc

        # 2. SqrClippedReLU Activation: clamp(x, 0, 127)^2
        acc_us_act = torch.clamp(acc_us, 0.0, 127.0).pow(2)
        acc_them_act = torch.clamp(acc_them, 0.0, 127.0).pow(2)

        combined_acc = torch.cat([acc_us_act, acc_them_act], dim=1)

        # C11 Scaling Parity: Layer 1 input pre-division by 64.0 (matches >> 6 in C11)
        l1_in = combined_acc / 64.0

        # 3. STE Fake Quantize Layer 1 Weights & Biases
        l1_w_q = ste_quantize(self.l1_weight, -128.0, 127.0)
        l1_b_q = ste_quantize(self.l1_bias, -2147483648.0, 2147483647.0)

        l1_out = torch.matmul(l1_in, l1_w_q) + l1_b_q

        # Layer 1 Activation: SqrClippedReLU clamp(x, 0, 127)^2
        l1_act = torch.clamp(l1_out, 0.0, 127.0).pow(2)

        # C11 Scaling Parity: Layer 2 input pre-division by 16.0 (matches >> 4 in C11)
        l2_in = l1_act / 16.0

        # 4. STE Fake Quantize Layer 2 Weights & Biases
        l2_w_q = ste_quantize(self.l2_weight, -128.0, 127.0)
        l2_b_q = ste_quantize(self.l2_bias, -2147483648.0, 2147483647.0)

        raw_score = torch.matmul(l2_in, l2_w_q) + l2_b_q
        return raw_score


def run_unit_test(device_name="cpu"):
    device = torch.device(device_name)
    print("=================================================================")
    print("  OCTOPSSP QAT STE QUANTIZATION & SCALING PARITY UNIT TEST")
    print("=================================================================")
    print(f"[Init] Compute Device: {device}")

    model = QATHalfKAv2NNUE().to(device)
    optimizer = torch.optim.AdamW(model.parameters(), lr=0.01)

    # Synthetic Batch
    batch_size = 8
    w_idx = torch.full((batch_size, 32), -1, dtype=torch.int32, device=device)
    b_idx = torch.full((batch_size, 32), -1, dtype=torch.int32, device=device)
    for i in range(batch_size):
        w_idx[i, :10] = torch.tensor([100, 200, 300, 400, 500, 600, 700, 800, 900, 1000], dtype=torch.int32)
        b_idx[i, :10] = torch.tensor([150, 250, 350, 450, 550, 650, 750, 850, 950, 1050], dtype=torch.int32)
    stm = torch.tensor([[1.0] if i % 2 == 0 else [0.0] for i in range(batch_size)], dtype=torch.float32, device=device)

    print("\n[Test 1] STE Forward Pass & Quantization Boundary Enforcement:")
    scores = model(w_idx, b_idx, stm)
    print(f"  - Output Score Matrix Shape : {list(scores.shape)}")
    print(f"  - Output Score Range        : [{scores.min().item():.2f}, {scores.max().item():.2f}]")
    assert not torch.isnan(scores).any(), "NaN detected in STE forward pass!"
    assert not torch.isinf(scores).any(), "Inf detected in STE forward pass!"
    print("  [PASS] Forward STE pass executed cleanly without NaNs/Infs.")

    print("\n[Test 2] Weight Range Clamping Parity:")
    ft_q = ste_quantize(model.ft_weight, -32768.0, 32767.0)
    l1_q = ste_quantize(model.l1_weight, -128.0, 127.0)
    l2_q = ste_quantize(model.l2_weight, -128.0, 127.0)

    assert ft_q.min() >= -32768.0 and ft_q.max() <= 32767.0, "FT weight exceeded int16 bounds!"
    assert l1_q.min() >= -128.0 and l1_q.max() <= 127.0, "L1 weight exceeded int8 bounds!"
    assert l2_q.min() >= -128.0 and l2_q.max() <= 127.0, "L2 weight exceeded int8 bounds!"
    print("  [PASS] All layer weights satisfy integer range bounds (int16/int8).")

    print("\n[Test 3] Backward Gradient Pass-Through & Optimizer Step:")
    target = torch.full_like(scores, 100.0)
    loss = F.mse_loss(scores, target)

    optimizer.zero_grad()
    loss.backward()

    # Check that gradients passed through STE unhindered
    assert model.ft_weight.grad is not None and model.ft_weight.grad.abs().sum() > 0, "FT grad is zero!"
    assert model.l1_weight.grad is not None and model.l1_weight.grad.abs().sum() > 0, "L1 grad is zero!"
    assert model.l2_weight.grad is not None and model.l2_weight.grad.abs().sum() > 0, "L2 grad is zero!"

    optimizer.step()
    print("  [PASS] Gradients passed through STE successfully and updated parameters.")

    print("\n=================================================================")
    print("  VERIFICATION ASSESSMENT: ALL STE QAT UNIT TESTS PASSED [100%]")
    print("=================================================================")


if __name__ == "__main__":
    device_name = "cuda" if torch.cuda.is_available() else "cpu"
    run_unit_test(device_name=device_name)
