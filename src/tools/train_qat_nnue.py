import torch
import torch.nn as nn
import torch.nn.functional as F
from torch.utils.data import IterableDataset, DataLoader

# OctoPSSP Layer 5 HalfKAv2_hm Architectural Constants (src/octopssp/include/nnue.h)
NNUE_K_BUCKETS = 32
NNUE_ACCUMULATOR_SIZE = 256
NNUE_FEATURE_SIZE = 768 * NNUE_K_BUCKETS  # 24,576
L1_SIZE = 32
C_STRUCT_SIZE = 12604800  # sizeof(HalfKAv2_NNUEWeights) in C11 with 64-byte struct alignment


def fake_quantize(w, min_val, max_val):
    w_clamped = torch.clamp(w, min_val, max_val)
    return w_clamped + (torch.round(w_clamped) - w_clamped).detach()


class HalfKAv2NNUE(nn.Module):
    def __init__(self):
        super().__init__()
        self.ft_weight = nn.Parameter(torch.randn(NNUE_FEATURE_SIZE, NNUE_ACCUMULATOR_SIZE) * 12.0)
        self.ft_bias = nn.Parameter(torch.zeros(NNUE_ACCUMULATOR_SIZE))

        self.l1 = nn.Linear(NNUE_ACCUMULATOR_SIZE * 2, L1_SIZE)
        self.l2 = nn.Linear(L1_SIZE, 1)

    def forward(self, w_features, b_features, stm):
        w_acc = torch.matmul(w_features, self.ft_weight) + self.ft_bias
        b_acc = torch.matmul(b_features, self.ft_weight) + self.ft_bias

        us_acc = torch.where(stm.unsqueeze(1) == 0, w_acc, b_acc)
        them_acc = torch.where(stm.unsqueeze(1) == 0, b_acc, w_acc)

        us_act = torch.clamp(us_acc, 0.0, 127.0) ** 2
        them_act = torch.clamp(them_acc, 0.0, 127.0) ** 2

        l1_in = torch.cat([us_act, them_act], dim=1)
        l1_out = torch.clamp(self.l1(l1_in), 0.0, 127.0) ** 2

        out = self.l2(l1_out)
        return out
