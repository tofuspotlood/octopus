# Layer 4 - Phase 2c: Multi-Depth Perft Verification & Performance Specification (layer4-2c.md)
# Target Engine: Octopus Chess Engine / OctoPSSP Kernel
# Standard: C11 (-std=c11) | Architecture: AMD Zen 5 (znver5)

## 1. Executive Summary & Deliverables

Phase 2c completes Layer 4 by implementing the depth-first recursive Perft (Performance Test) verification harness. This suite validates move generation completeness, fast pin legality guards, and state mutation round-trip symmetry across complex tactical test positions.

### Key Output Files
- `tests/test_perft.c`: Comprehensive multi-depth Perft benchmark harness with FEN parsing, global node tracking, and MNPS throughput reporting.
- `layer4-2c.md`: Architectural specification and perft validation suite documentation.

---

## 2. Test Suite Benchmark Positions

### Position 1: Standard Initial Position
- **FEN**: `rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1`
- **Depths**: 1 through 5 (4,865,609 leaf nodes at Depth 5).

### Position 2: Kiwetech Position
- **FEN**: `r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1`
- **Depths**: 1 through 4 (4,085,601 leaf nodes at Depth 4).

### Position 3: Pin & En Passant Stress Test
- **FEN**: `8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1`
- **Depths**: 1 through 5 (674,624 leaf nodes at Depth 5).

### Position 4: Promotion & Castling Complex
- **FEN**: `r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1`
- **Depths**: 1 through 4 (422,333 leaf nodes at Depth 4).

---

## 3. Metrics & Performance Tracking

- **Cumulative Node Counter**: Evaluates total leaf nodes traversed across all test positions (10,381,643 total nodes).
- **High-Precision Clocking**: Measures total execution time via `clock_t` and reports throughput in Mega Nodes Per Second (**MNPS**).

