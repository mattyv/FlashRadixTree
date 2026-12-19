// Linux benchmark harness for FlashRadixTree vs std::map.
// Usage: bench_linux -f <file> [-m mult] [-r find_passes] [-c cycles] [-i map|tree_exact|tree_prefix|all]
//        [-o first|sorted]
// Output: <impl> <phase> <n> <total_ns> <ns_per_op> <checksum>   (one line per phase: insert find iterate erase)
//
// WORKLOAD SPEC (a port to another language must match this exactly)
//  Input   : the file's bytes, split on '\n'. From each line strip one trailing '\r' if present; keep every other
//            byte, including leading and trailing spaces ("SH    " is a 6-byte key). Skip empty lines. Each byte
//            of a line is repeated `mult` times (-m, default 1) to form the key ("AB" with -m 3 is "AAABBB").
//            Keys are byte strings, ordered bytewise as unsigned bytes (std::string order).
//  symbols : every key in file order, duplicates included (the find workload).
//  unique  : the distinct keys, in order of first appearance (-o first, the default), or sorted bytewise
//            (-o sorted). Both orders are part of the spec. The value stored for unique[i] is the u64 i.
//  Container: std::map<string,u64> / FlashRadixTree<string,u64,Exact> / FlashRadixTree<string,u64,Prefix>.
//  Cycles  : -c cycles (default 1000). Each cycle, on the same container object, does in this order
//              insert  : insert every unique[i] -> i, in unique order (timed)
//              iterate : walk the container in key order, h = h*1000003 + (value+1) over the values, count items (timed)
//              erase   : erase every unique[i] in unique order (timed)
//            insert/iterate/erase total_ns is the sum over all cycles and n = cycles * unique.size().
//            The iterate checksum h must be identical every cycle (fatal otherwise); it is printed once. Untimed
//            checks: size after insert, iteration count, and on the first cycle strictly increasing key order;
//            container empty after erase.
//  Find    : runs AFTER the cycles, for every implementation: insert all unique (untimed), then r passes (-r,
//            default 100) of looking up every symbol (timed, n = r * symbols.size()), summing the values found
//            (the checksum; a miss is fatal), then erase all (untimed). Prefix mode uses get() and Exact uses find().
//  Arithmetic: the iterate checksum h and the find sum both start at 0 and wrap modulo 2^64.
//  Timing  : CLOCK_MONOTONIC, read immediately before and after each timed loop and nothing else. A cycle's
//            insert, iterate and erase loops are timed separately and summed per phase over all cycles, so each
//            iterate bracket includes a fixed cost of two clock reads per cycle. Find is one bracket over all r
//            passes. ns_per_op = total_ns / n, printed with 2 decimals.
//  Exit    : 0 if the find and iterate checksums of all implementations agree, 1 otherwise.
#include "../FlashRadixTree.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

using u64 = std::uint64_t;

[[noreturn]] static void die(const std::string& msg) {
    std::fprintf(stderr, "error: %s\n", msg.c_str());
    std::exit(1);
}

static inline u64 now_ns() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return u64(ts.tv_sec) * 1000000000ull + u64(ts.tv_nsec);
}

static void report(const char* impl, const char* phase, u64 n, u64 ns, u64 checksum) {
    std::printf("%s %s %llu %llu %.2f %llu\n", impl, phase, (unsigned long long)n,
                (unsigned long long)ns, n ? double(ns) / double(n) : 0.0,
                (unsigned long long)checksum);
}

struct Workload {
    std::vector<std::string> symbols;
    std::vector<std::string> unique;
};

static Workload load(const std::string& path, unsigned mult) {
    std::ifstream in(path, std::ios::binary);
    if (!in) die("cannot open " + path);
    Workload w;
    std::unordered_map<std::string, u64> seen;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::string s;
        s.reserve(line.size() * mult);
        for (char c : line) s.append(mult, c);
        w.symbols.push_back(s);
        if (seen.emplace(s, w.unique.size()).second) w.unique.push_back(std::move(s));
    }
    return w;
}

struct Result {
    u64 find_sum = 0;
    u64 iter_sum = 0;
};

static inline u64 fold(u64 h, u64 v) { return h * 1000003ull + (v + 1); }

static void check_order(const std::string& prev, const std::string& cur, bool first, const char* impl) {
    if (!first && !(prev < cur)) die(std::string(impl) + ": iteration order not strictly increasing");
}

// Adapters: the same operations over each container.
struct MapOps {
    std::map<std::string, u64> c;
    void insert(const std::string& k, u64 v) { c.emplace(k, v); }
    u64 find(const std::string& k) { auto it = c.find(k); if (it == c.end()) die("cpp_map: find miss"); return it->second; }
    template <class F> void each(F f) { for (const auto& kv : c) f(kv.first, kv.second); }
    template <class F> void each_key(F f) { for (const auto& kv : c) f(kv.first); }
    void erase(const std::string& k) { c.erase(k); }
    size_t size() { return c.size(); }
    bool empty() { return c.empty(); }
};

template <MatchMode Mode>
struct TreeOps {
    FlashRadixTree<std::string, u64, Mode> c;
    const char* impl;
    explicit TreeOps(const char* i) : impl(i) {}
    void insert(const std::string& k, u64 v) { c.insert(k, u64(v)); }
    u64 find(const std::string& k) {
        if constexpr (Mode == MatchMode::Prefix) {
            auto* node = c.get(k);  // returns node pointer; value is node->value
            if (node == nullptr) die(std::string(impl) + ": find miss");
            return node->value;
        } else {
            auto it = c.find(k);
            if (it == c.end()) die(std::string(impl) + ": find miss");
            return it->value;
        }
    }
    template <class F> void each(F f) { static const std::string none; for (auto it = c.begin(); it != c.end(); ++it) f(none, it->value); }
    template <class F> void each_key(F f) { for (auto it = c.begin(); it != c.end(); ++it) f(it->getFullKey()); }
    void erase(const std::string& k) { c.erase(k); }
    size_t size() { return c.size(); }
    bool empty() { return c.empty() && c.begin() == c.end() && c.rbegin() == c.rend(); }
};

template <class Ops>
static Result run_impl(Ops& ops, const Workload& w, unsigned passes, unsigned cycles, const char* impl) {
    const u64 count = w.unique.size();
    u64 ins_ns = 0, it_ns = 0, er_ns = 0, first_h = 0;
    for (unsigned cyc = 0; cyc < cycles; ++cyc) {
        u64 t0 = now_ns();
        for (u64 i = 0; i < count; ++i) ops.insert(w.unique[i], i);
        u64 t1 = now_ns();
        ins_ns += t1 - t0;
        if (ops.size() != count) die(std::string(impl) + ": size mismatch after insert");

        u64 h = 0, cnt = 0;
        t0 = now_ns();
        ops.each([&](const std::string&, u64 v) { h = fold(h, v); ++cnt; });
        t1 = now_ns();
        it_ns += t1 - t0;
        if (cnt != count) die(std::string(impl) + ": iterate count mismatch");
        if (cyc == 0) {
            first_h = h;
            std::string prev;
            bool first = true;
            ops.each_key([&](const std::string& k) { check_order(prev, k, first, impl); prev = k; first = false; });
        } else if (h != first_h) {
            die(std::string(impl) + ": iterate checksum differs between cycles");
        }

        t0 = now_ns();
        for (const auto& s : w.unique) ops.erase(s);
        t1 = now_ns();
        er_ns += t1 - t0;
        if (!ops.empty()) die(std::string(impl) + ": not empty after erase");
    }

    // find phase (after the cycles): one untimed insert-all, timed passes, untimed erase-all
    for (u64 i = 0; i < count; ++i) ops.insert(w.unique[i], i);
    if (ops.size() != count) die(std::string(impl) + ": size mismatch after insert");
    u64 sum = 0;
    u64 t0 = now_ns();
    for (unsigned p = 0; p < passes; ++p)
        for (const auto& s : w.symbols) sum += ops.find(s);
    u64 t1 = now_ns();
    const u64 find_ns = t1 - t0;
    for (const auto& s : w.unique) ops.erase(s);
    if (!ops.empty()) die(std::string(impl) + ": not empty after final erase");

    const u64 n = u64(cycles) * count;
    report(impl, "insert", n, ins_ns, 0);
    report(impl, "find", u64(passes) * w.symbols.size(), find_ns, sum);
    report(impl, "iterate", n, it_ns, first_h);
    report(impl, "erase", n, er_ns, 0);
    return {sum, first_h};
}

static Result run_map(const Workload& w, unsigned passes, unsigned cycles) {
    MapOps ops;
    return run_impl(ops, w, passes, cycles, "cpp_map");
}

template <MatchMode Mode>
static Result run_tree(const Workload& w, unsigned passes, unsigned cycles, const char* impl) {
    TreeOps<Mode> ops(impl);
    return run_impl(ops, w, passes, cycles, impl);
}

int main(int argc, char** argv) {
    std::string file, impl = "all", order = "first";
    unsigned mult = 1, passes = 100, cycles = 1000;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (i + 1 >= argc) die("missing value for " + a);
        if (a == "-f") file = argv[++i];
        else if (a == "-m") mult = unsigned(std::atoi(argv[++i]));
        else if (a == "-r") passes = unsigned(std::atoi(argv[++i]));
        else if (a == "-c") cycles = unsigned(std::atoi(argv[++i]));
        else if (a == "-i") impl = argv[++i];
        else if (a == "-o") order = argv[++i];
        else die("unknown option " + a);
    }
    if (file.empty()) die("usage: bench_linux -f <file> [-m mult] [-r passes] [-c cycles] [-i map|tree_exact|tree_prefix|all] [-o first|sorted]");
    if (mult < 1) die("-m must be >= 1");
    if (cycles < 1) die("-c must be >= 1");
    if (impl != "all" && impl != "map" && impl != "tree_exact" && impl != "tree_prefix") die("bad -i value");

    Workload w = load(file, mult);
    if (w.symbols.empty()) die("no keys loaded");
    if (order != "first" && order != "sorted") die("bad -o value");
    // -o sorted re-orders `unique` bytewise (values then index the sorted order).
    if (order == "sorted") std::sort(w.unique.begin(), w.unique.end());

    std::vector<std::pair<const char*, Result>> results;
    if (impl == "all" || impl == "map") results.push_back({"cpp_map", run_map(w, passes, cycles)});
    if (impl == "all" || impl == "tree_exact")
        results.push_back({"cpp_tree_exact", run_tree<MatchMode::Exact>(w, passes, cycles, "cpp_tree_exact")});
    if (impl == "all" || impl == "tree_prefix")
        results.push_back({"cpp_tree_prefix", run_tree<MatchMode::Prefix>(w, passes, cycles, "cpp_tree_prefix")});

    int rc = 0;
    for (size_t i = 1; i < results.size(); ++i) {
        if (results[i].second.find_sum != results[0].second.find_sum) {
            std::fprintf(stderr, "find checksum mismatch: %s vs %s\n", results[0].first, results[i].first);
            rc = 1;
        }
        if (results[i].second.iter_sum != results[0].second.iter_sum) {
            std::fprintf(stderr, "iterate checksum mismatch: %s vs %s\n", results[0].first, results[i].first);
            rc = 1;
        }
    }
    return rc;
}
