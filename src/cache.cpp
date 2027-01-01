#include "cache.h"
#include <stdexcept>

static int log2_exact(std::size_t v, const char* name) {
    if (v == 0 || (v & (v - 1)) != 0)
        throw std::invalid_argument(std::string(name) + " must be a power of two");
    int b = 0; while ((std::size_t(1) << b) < v) ++b; return b;
}

Cache::Cache(CacheConfig cfg) : cfg_(cfg) {
    if (cfg_.associativity == 0) throw std::invalid_argument("associativity must be >= 1");
    offset_bits_ = log2_exact(cfg_.block_size, "block_size");
    std::size_t num_blocks = cfg_.size_bytes / cfg_.block_size;
    if (num_blocks == 0 || num_blocks % cfg_.associativity != 0)
        throw std::invalid_argument("size/block_size must be a multiple of associativity");
    std::size_t num_sets = num_blocks / cfg_.associativity;
    index_bits_ = log2_exact(num_sets, "number of sets");
    sets_.assign(num_sets, std::vector<Line>(cfg_.associativity));
}

AccessResult Cache::access(std::uint64_t addr, bool is_write) {
    ++clock_;
    ++stats_.accesses;
    is_write ? ++stats_.writes : ++stats_.reads;

    std::uint64_t index = index_bits_ ? ((addr >> offset_bits_) & ((1ULL << index_bits_) - 1)) : 0;
    std::uint64_t tag = addr >> (offset_bits_ + index_bits_);
    auto& set = sets_[index];

    for (auto& line : set) {
        if (line.valid && line.tag == tag) {           // hit
            ++stats_.hits;
            line.last_used = clock_;
            AccessResult r; r.hit = true;
            if (is_write) {
                if (cfg_.write == WritePolicy::WriteBack) line.dirty = true;
                else { ++stats_.write_throughs; r.wrote_through = true; }
            }
            return r;
        }
    }

    ++stats_.misses;                                    // miss: write-allocate
    Line* victim = nullptr;
    for (auto& line : set) if (!line.valid) { victim = &line; break; }
    if (!victim) {                                      // pick by policy
        victim = &set[0];
        for (auto& line : set) {
            std::uint64_t key = cfg_.replacement == ReplacementPolicy::LRU ? line.last_used : line.inserted;
            std::uint64_t best = cfg_.replacement == ReplacementPolicy::LRU ? victim->last_used : victim->inserted;
            if (key < best) victim = &line;
        }
    }

    AccessResult r;
    if (victim->valid) {
        ++stats_.evictions;
        if (victim->dirty) {
            ++stats_.writebacks;
            r.evicted_dirty = true;
            r.evicted_block_addr = (victim->tag << (offset_bits_ + index_bits_))
                                 | (index << offset_bits_);
        }
    }
    victim->valid = true;
    victim->tag = tag;
    victim->dirty = is_write && cfg_.write == WritePolicy::WriteBack;
    victim->last_used = clock_;
    victim->inserted = clock_;
    if (is_write && cfg_.write == WritePolicy::WriteThrough) {
        ++stats_.write_throughs; r.wrote_through = true;
    }
    return r;
}

std::string to_string(ReplacementPolicy p) { return p == ReplacementPolicy::LRU ? "LRU" : "FIFO"; }
std::string to_string(WritePolicy p) { return p == WritePolicy::WriteBack ? "write-back" : "write-through"; }
