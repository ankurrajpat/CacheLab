#!/usr/bin/env python3
"""Generate synthetic address traces with known locality patterns.

Patterns:
  sequential  - streaming scan, no reuse (prefetch-friendly, cache-hostile)
  loop        - repeated passes over a working set (temporal locality)
  matmul      - tiled matrix multiply access pattern (i,k,j order)
  random      - uniform random over a region (worst case)
Usage: gen_trace.py <pattern> <output> [--seed N]
"""
import argparse, random

def emit(f, op, addr):
    f.write(f"{op} {addr:#x}\n")

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pattern", choices=["sequential", "loop", "matmul", "random"])
    ap.add_argument("output")
    ap.add_argument("--seed", type=int, default=42)
    a = ap.parse_args()
    rng = random.Random(a.seed)
    with open(a.output, "w") as f:
        f.write(f"# pattern={a.pattern} seed={a.seed}\n")
        if a.pattern == "sequential":
            base = 0x100000
            for i in range(20000):            # 8-byte elements, 160 KB stream
                emit(f, "R", base + i * 8)
        elif a.pattern == "loop":
            base, n, passes = 0x200000, 2048, 20   # 16 KB working set x20
            for _ in range(passes):
                for i in range(n):
                    emit(f, "W" if i % 16 == 0 else "R", base + i * 8)
        elif a.pattern == "matmul":
            n, base_a, base_b, base_c = 64, 0x300000, 0x310000, 0x320000
            for i in range(n):
                for k in range(n):
                    emit(f, "R", base_a + (i * n + k) * 8)
                    for j in range(n):
                        emit(f, "R", base_b + (k * n + j) * 8)
                        emit(f, "W", base_c + (i * n + j) * 8)
        else:  # random over 1 MB
            for _ in range(50000):
                emit(f, "W" if rng.random() < 0.25 else "R",
                     0x400000 + rng.randrange(0, 1024 * 1024, 8))

if __name__ == "__main__":
    main()
