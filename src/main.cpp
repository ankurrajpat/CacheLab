#include "hierarchy.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

static void usage() {
    std::cout <<
"cache-sim -- trace-driven L1/L2 cache simulator\n"
"Usage: cache-sim [options] <trace-file>\n"
"Trace format: one access per line, \"R <hex-addr>\" or \"W <hex-addr>\" (# = comment)\n"
"Options (sizes in bytes, must give power-of-two set counts):\n"
"  --l1-size N --l1-assoc N --l1-block N     (default 32768, 8, 64)\n"
"  --l2-size N --l2-assoc N --l2-block N     (default 262144, 8, 64)\n"
"  --no-l2                                   single level\n"
"  --policy lru|fifo                         replacement (both levels)\n"
"  --write write-back|write-through          write policy (both levels)\n"
"  --l1-latency N --l2-latency N --mem-latency N  (default 1, 12, 200 cycles)\n";
}

static void print_level(const char* name, const CacheConfig& c, const CacheStats& s) {
    std::printf("%s: %zu B, %zu-way, %zu B blocks, %s, %s\n", name, c.size_bytes,
                c.associativity, c.block_size,
                to_string(c.replacement).c_str(), to_string(c.write).c_str());
    std::printf("  accesses %llu (R %llu / W %llu)  hits %llu  misses %llu\n",
        (unsigned long long)s.accesses, (unsigned long long)s.reads,
        (unsigned long long)s.writes, (unsigned long long)s.hits,
        (unsigned long long)s.misses);
    std::printf("  hit rate %.2f%%  miss rate %.2f%%  evictions %llu  writebacks %llu  write-throughs %llu\n",
        100 * s.hit_rate(), 100 * s.miss_rate(),
        (unsigned long long)s.evictions, (unsigned long long)s.writebacks,
        (unsigned long long)s.write_throughs);
}

int main(int argc, char** argv) {
    HierarchyConfig cfg;
    std::string trace_path;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() { if (i + 1 >= argc) { usage(); std::exit(2); } return std::string(argv[++i]); };
        if (a == "--help" || a == "-h") { usage(); return 0; }
        else if (a == "--l1-size") cfg.l1.size_bytes = std::stoull(next());
        else if (a == "--l1-assoc") cfg.l1.associativity = std::stoull(next());
        else if (a == "--l1-block") cfg.l1.block_size = std::stoull(next());
        else if (a == "--l2-size") cfg.l2.size_bytes = std::stoull(next());
        else if (a == "--l2-assoc") cfg.l2.associativity = std::stoull(next());
        else if (a == "--l2-block") cfg.l2.block_size = std::stoull(next());
        else if (a == "--no-l2") cfg.enable_l2 = false;
        else if (a == "--l1-latency") cfg.l1.hit_latency_cycles = std::stoi(next());
        else if (a == "--l2-latency") cfg.l2.hit_latency_cycles = std::stoi(next());
        else if (a == "--mem-latency") cfg.memory_latency_cycles = std::stoi(next());
        else if (a == "--policy") {
            std::string v = next();
            auto p = v == "fifo" ? ReplacementPolicy::FIFO : ReplacementPolicy::LRU;
            if (v != "lru" && v != "fifo") { std::cerr << "bad --policy\n"; return 2; }
            cfg.l1.replacement = cfg.l2.replacement = p;
        } else if (a == "--write") {
            std::string v = next();
            auto p = v == "write-through" ? WritePolicy::WriteThrough : WritePolicy::WriteBack;
            if (v != "write-back" && v != "write-through") { std::cerr << "bad --write\n"; return 2; }
            cfg.l1.write = cfg.l2.write = p;
        } else if (!a.empty() && a[0] == '-') { std::cerr << "unknown option " << a << "\n"; return 2; }
        else trace_path = a;
    }
    if (trace_path.empty()) { usage(); return 2; }

    std::ifstream in(trace_path);
    if (!in) { std::cerr << "cannot open " << trace_path << "\n"; return 1; }

    Hierarchy h(cfg);
    std::string line; std::uint64_t n = 0;
    while (std::getline(in, line)) {
        std::istringstream ss(line);
        char op; std::string addr_s;
        if (!(ss >> op)) continue;
        if (op == '#') continue;
        if (!(ss >> addr_s) || (op != 'R' && op != 'W' && op != 'r' && op != 'w')) {
            std::cerr << "bad trace line: " << line << "\n"; return 1;
        }
        std::uint64_t addr = std::stoull(addr_s, nullptr, 16);
        h.access(addr, op == 'W' || op == 'w');
        ++n;
    }
    HierarchyStats s = h.stats();
    std::printf("Trace: %s (%llu accesses)\n", trace_path.c_str(), (unsigned long long)n);
    print_level("L1", cfg.l1, s.l1);
    if (cfg.enable_l2) print_level("L2", cfg.l2, s.l2);
    std::printf("Memory: reads %llu  writebacks %llu\n",
        (unsigned long long)s.memory_reads, (unsigned long long)s.memory_writebacks);
    std::printf("AMAT: %.3f cycles (L1 %d + miss-rate x (L2 %d + L2-miss-rate x mem %d))\n",
        s.amat_cycles, cfg.l1.hit_latency_cycles, cfg.l2.hit_latency_cycles,
        cfg.memory_latency_cycles);
    return 0;
}
