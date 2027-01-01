#pragma once
#include "cache.h"

// Two-level hierarchy: L1 -> L2 -> main memory (latency only, no data).
// Non-inclusive: an L2 eviction does not invalidate L1. Dirty L1 evictions
// are written into L2; dirty L2 evictions are counted as memory writebacks.
struct HierarchyConfig {
    CacheConfig l1{32 * 1024, 64, 8, ReplacementPolicy::LRU, WritePolicy::WriteBack, 1};
    CacheConfig l2{256 * 1024, 64, 8, ReplacementPolicy::LRU, WritePolicy::WriteBack, 12};
    int memory_latency_cycles = 200;
    bool enable_l2 = true;
};

struct HierarchyStats {
    CacheStats l1, l2;
    std::uint64_t memory_reads = 0;      // L2 misses (or L1 misses if no L2)
    std::uint64_t memory_writebacks = 0; // dirty blocks reaching memory
    double amat_cycles = 0.0;            // average memory access time
};

class Hierarchy {
public:
    explicit Hierarchy(HierarchyConfig cfg);
    void access(std::uint64_t addr, bool is_write);
    HierarchyStats stats() const;
    const HierarchyConfig& config() const { return cfg_; }
private:
    HierarchyConfig cfg_;
    Cache l1_, l2_;
    std::uint64_t memory_reads_ = 0, memory_writebacks_ = 0;
    void write_to_l2(std::uint64_t block_addr);
};
