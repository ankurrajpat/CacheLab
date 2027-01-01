#include "hierarchy.h"

Hierarchy::Hierarchy(HierarchyConfig cfg) : cfg_(cfg), l1_(cfg.l1), l2_(cfg.l2) {}

void Hierarchy::write_to_l2(std::uint64_t block_addr) {
    if (!cfg_.enable_l2) { ++memory_writebacks_; return; }
    AccessResult r = l2_.access(block_addr, true);
    if (r.evicted_dirty || r.wrote_through) ++memory_writebacks_;
}

void Hierarchy::access(std::uint64_t addr, bool is_write) {
    AccessResult r1 = l1_.access(addr, is_write);
    if (r1.evicted_dirty || r1.wrote_through) {
        // write-through propagates the written block; write-back the victim
        write_to_l2(r1.evicted_dirty ? r1.evicted_block_addr : addr);
    }
    if (r1.hit) return;
    if (!cfg_.enable_l2) { ++memory_reads_; return; }
    AccessResult r2 = l2_.access(addr, false);   // fetch block into L1
    if (r2.evicted_dirty) ++memory_writebacks_;
    if (!r2.hit) ++memory_reads_;
}

HierarchyStats Hierarchy::stats() const {
    HierarchyStats s;
    s.l1 = l1_.stats(); s.l2 = l2_.stats();
    s.memory_reads = memory_reads_;
    s.memory_writebacks = memory_writebacks_;
    // AMAT = L1 hit time + L1 miss rate * (L2 hit time + L2 local miss rate * memory)
    double l1_miss = s.l1.miss_rate();
    if (cfg_.enable_l2) {
        double l2_local_miss = s.l2.miss_rate();
        s.amat_cycles = cfg_.l1.hit_latency_cycles
            + l1_miss * (cfg_.l2.hit_latency_cycles + l2_local_miss * cfg_.memory_latency_cycles);
    } else {
        s.amat_cycles = cfg_.l1.hit_latency_cycles + l1_miss * cfg_.memory_latency_cycles;
    }
    return s;
}
