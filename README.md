# CacheLab — CPU Cache Simulator

**[Live Demo](https://ankurrajpat.github.io/CacheLab/)** — configure the cache and run traces in your browser.

Trace-driven simulator of a two-level CPU cache hierarchy (L1 → L2 → main
memory), written in C++17 with no external dependencies. Built to study how
cache geometry and policies affect hit rate and average memory access time
(AMAT) on workloads with different locality.

## What it models

- **Configurable geometry** per level: size, block size, associativity
  (1 = direct-mapped, up to fully associative when sets = 1)
- **Replacement policies:** LRU and FIFO
- **Write policies:** write-back (dirty bit, writeback on eviction) and
  write-through; both write-allocate
- **Two-level hierarchy:** non-inclusive L2 — dirty L1 evictions are written
  into L2, dirty L2 evictions are counted as memory writebacks
- **Statistics:** accesses, hits/misses, hit/miss rate, evictions,
  writebacks, write-throughs, memory reads, and AMAT

AMAT is computed recursively:

```
AMAT = L1 hit time + L1 miss rate × (L2 hit time + L2 local miss rate × memory latency)
```

Default latencies: L1 = 1, L2 = 12, memory = 200 cycles (all configurable).

## Build and run

```sh
make            # builds ./cache-sim and ./test_cache
make test       # 22 unit checks
make traces     # regenerate the sample traces (deterministic, seed 42)
./cache-sim traces/matmul.trace
./cache-sim --l1-size 4096 --l1-assoc 4 --policy fifo traces/loop.trace
./cache-sim --help
```

CMake works too: `cmake -B build && cmake --build build && ctest --test-dir build`.

## Trace format

One access per line: `R <hex-address>` or `W <hex-address>`. Lines starting
with `#` are comments. `scripts/gen_trace.py` generates four patterns with
known locality: `sequential` (streaming scan), `loop` (16 KB working set,
20 passes), `matmul` (64×64, i-k-j order), `random` (uniform over 1 MB).

## Results (default config: L1 32 KB 8-way, L2 256 KB 8-way, 64 B blocks, LRU, write-back)

| Trace | Accesses | L1 hit rate | L2 hit rate | AMAT (cycles) |
|---|---|---|---|---|
| sequential | 20,000 | 87.50% | 0.00% | 27.500 |
| loop | 40,960 | 99.38% | 0.00% | 2.325 |
| matmul | 528,384 | 98.19% | 84.72% | 1.769 |
| random | 50,000 | 2.88% | 37.36% | 134.314 |

Reading the results:

- **Sequential** hits 87.5% in L1 purely from spatial locality: 8 accesses
  per 64 B block, so 1 compulsory miss per 8 accesses. L2 never helps —
  nothing is reused.
- **Loop** fits its 16 KB working set in L1, so after 256 compulsory
  misses everything hits. Shrink L1 to 4 KB and the L1 hit rate drops to
  87.50%, but L2 absorbs it (96.65% L2 hit rate, AMAT only 3.34) — the
  hierarchy doing its job.
- **Matmul** (i-k-j) reuses B rows and C rows, giving 98.19% L1 hits and
  AMAT 1.77. Sweeping L1 associativity at fixed 32 KB is non-monotonic:
  direct-mapped 96.64%, 2-way 99.28%, 4-way 98.95%, 8-way 98.19% — more
  ways means fewer sets, so conflict behaviour depends on how the three
  matrices' addresses map onto sets, not just on associativity.
- **Random** over 1 MB defeats both levels (AMAT 134). LRU vs FIFO barely
  differs here (AMAT 134.3 vs 135.0) because there is no temporal locality
  for LRU to exploit. Write-through sends all 12,729 writes toward memory
  versus 10,369 dirty writebacks under write-back.

## Design notes

- Address decomposition is `tag | index | offset`, computed from geometry
  at construction; non-power-of-two geometry is rejected.
- Each line stores valid/dirty bits, tag, and two timestamps: `last_used`
  for LRU and `inserted` for FIFO. A hit updates only `last_used`, which
  is exactly why FIFO and LRU diverge in the unit test.
- A cache level does not know about the level below it: `access()` returns
  whether it hit, whether a dirty victim must be written down (and its
  block address, reconstructed from tag+index), and whether a write went
  through. `Hierarchy` composes two levels from those results.
- The simulator models timing only through the AMAT formula — no MSHRs,
  prefetching, coherence, or TLB. Those are the natural extensions.

## Layout

```
include/cache.h, hierarchy.h   interfaces
src/cache.cpp                  one cache level
src/hierarchy.cpp              L1+L2 composition, AMAT
src/main.cpp                   CLI + trace reader
tests/test_cache.cpp           unit checks (conflict, LRU vs FIFO, dirty eviction, AMAT)
scripts/gen_trace.py           trace generator
traces/                        generated sample traces
```
