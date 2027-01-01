#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

enum class ReplacementPolicy { LRU, FIFO };
enum class WritePolicy { WriteBack, WriteThrough };

struct CacheConfig {
    std::size_t size_bytes = 32 * 1024;
    std::size_t block_size = 64;
    std::size_t associativity = 8;          // 1 = direct-mapped
    ReplacementPolicy replacement = ReplacementPolicy::LRU;
    WritePolicy write = WritePolicy::WriteBack;
    int hit_latency_cycles = 1;
};

struct CacheStats {
    std::uint64_t accesses = 0, reads = 0, writes = 0;
    std::uint64_t hits = 0, misses = 0;
    std::uint64_t evictions = 0;             // valid block displaced
    std::uint64_t writebacks = 0;            // dirty block written to next level
    std::uint64_t write_throughs = 0;        // writes propagated immediately
    double hit_rate() const { return accesses ? double(hits) / double(accesses) : 0.0; }
    double miss_rate() const { return accesses ? double(misses) / double(accesses) : 0.0; }
};

// One cache level. On a miss / writeback it reports the block address that
// must be fetched from / written to the next level, so a hierarchy can be
// composed without this class knowing about memory.
struct AccessResult {
    bool hit = false;
    bool evicted_dirty = false;
    std::uint64_t evicted_block_addr = 0;    // block-aligned, valid if evicted_dirty
    bool wrote_through = false;
};

class Cache {
public:
    explicit Cache(CacheConfig cfg);
    // addr is a byte address; is_write distinguishes R/W.
    AccessResult access(std::uint64_t addr, bool is_write);
    const CacheStats& stats() const { return stats_; }
    const CacheConfig& config() const { return cfg_; }
    std::size_t num_sets() const { return sets_.size(); }

private:
    struct Line {
        bool valid = false;
        bool dirty = false;
        std::uint64_t tag = 0;
        std::uint64_t last_used = 0;         // LRU timestamp
        std::uint64_t inserted = 0;          // FIFO timestamp
    };
    CacheConfig cfg_;
    std::vector<std::vector<Line>> sets_;
    CacheStats stats_;
    std::uint64_t clock_ = 0;
    int offset_bits_ = 0, index_bits_ = 0;
};

std::string to_string(ReplacementPolicy p);
std::string to_string(WritePolicy p);
