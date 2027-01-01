#include "hierarchy.h"
#include <cassert>
#include <cmath>
#include <iostream>
static int passed = 0;
#define CHECK(cond) do { assert(cond); ++passed; } while (0)

int main() {
    // 1. Cold miss then hits in same block (spatial locality)
    {
        Cache c({1024, 64, 1, ReplacementPolicy::LRU, WritePolicy::WriteBack, 1});
        CHECK(!c.access(0x00, false).hit);
        CHECK(c.access(0x08, false).hit);
        CHECK(c.access(0x3f, false).hit);
        CHECK(c.stats().hits == 2 && c.stats().misses == 1);
    }
    // 2. Direct-mapped conflict: 0x00 and 0x400 map to same set (16 sets)
    {
        Cache c({1024, 64, 1, ReplacementPolicy::LRU, WritePolicy::WriteBack, 1});
        CHECK(!c.access(0x000, false).hit);
        CHECK(!c.access(0x400, false).hit);   // evicts 0x000
        CHECK(!c.access(0x000, false).hit);   // conflict miss again
        CHECK(c.stats().evictions == 2);
    }
    // 3. LRU vs FIFO: 2-way, one set. Touch A after B, then add C.
    {
        Cache lru({128, 64, 2, ReplacementPolicy::LRU, WritePolicy::WriteBack, 1});
        lru.access(0x00, false); lru.access(0x40, false);
        lru.access(0x00, false);              // A now most-recent
        lru.access(0x80, false);              // evicts B under LRU
        CHECK(lru.access(0x00, false).hit);
        CHECK(!lru.access(0x40, false).hit);

        Cache fifo({128, 64, 2, ReplacementPolicy::FIFO, WritePolicy::WriteBack, 1});
        fifo.access(0x00, false); fifo.access(0x40, false);
        fifo.access(0x00, false);             // hit does not refresh FIFO order
        fifo.access(0x80, false);             // evicts A (oldest inserted)
        CHECK(fifo.access(0x40, false).hit);  // B survived (check before re-adding A)
        CHECK(!fifo.access(0x00, false).hit);
    }
    // 4. Write-back: dirty eviction reported; clean eviction is silent
    {
        Cache c({64, 64, 1, ReplacementPolicy::LRU, WritePolicy::WriteBack, 1});
        c.access(0x00, true);                 // dirty
        AccessResult r = c.access(0x40, false);
        CHECK(r.evicted_dirty && r.evicted_block_addr == 0x00);
        CHECK(c.stats().writebacks == 1);
        AccessResult r2 = c.access(0x80, false);  // evicts clean 0x40
        CHECK(!r2.evicted_dirty && c.stats().writebacks == 1);
    }
    // 5. Write-through: every write propagates, never dirty
    {
        Cache c({64, 64, 1, ReplacementPolicy::LRU, WritePolicy::WriteThrough, 1});
        CHECK(c.access(0x00, true).wrote_through);
        CHECK(c.access(0x00, true).wrote_through);
        AccessResult r = c.access(0x40, false);
        CHECK(!r.evicted_dirty && c.stats().write_throughs == 2);
    }
    // 6. Hierarchy: L1 miss / L2 hit, and AMAT formula
    {
        HierarchyConfig cfg;
        cfg.l1 = {64, 64, 1, ReplacementPolicy::LRU, WritePolicy::WriteBack, 1};
        cfg.l2 = {4096, 64, 4, ReplacementPolicy::LRU, WritePolicy::WriteBack, 10};
        cfg.memory_latency_cycles = 100;
        Hierarchy h(cfg);
        h.access(0x00, false);   // L1 miss, L2 miss, memory
        h.access(0x40, false);   // L1 miss (evict), L2 miss, memory
        h.access(0x00, false);   // L1 miss, L2 HIT
        HierarchyStats s = h.stats();
        CHECK(s.memory_reads == 2);
        CHECK(s.l2.hits == 1);
        double expect = 1 + 1.0 * (10 + (2.0 / 3.0) * 100);  // L1 miss rate 1
        CHECK(std::abs(s.amat_cycles - expect) < 1e-9);
    }
    // 7. Invalid geometry rejected
    {
        bool threw = false;
        try { Cache c({1000, 64, 8, ReplacementPolicy::LRU, WritePolicy::WriteBack, 1}); }
        catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
    }
    std::cout << "All " << passed << " checks passed\n";
    return 0;
}
