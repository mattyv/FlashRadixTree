// Google Benchmark suite for FlashRadixTree. Workload as in bench_linux.cpp (read its header comment): keys are the
// lines of a file, each byte repeated `mult` times; find() runs over every line in file order (duplicates included,
// so frequent keys are looked up often); insert/iterate/erase run over the unique keys in order of first appearance,
// value of unique[i] = i.
//
// Differences from bench_linux: insert builds a fresh container each time (bench_linux reuses one container over
// 1000 cycles); iterate uses the same fold h = h*1000003 + (v+1) but is checked against the sorted-key order only for
// the ordered containers (std::unordered_map has no order, it is checked by count and value sum).
//
//   FRT_KEYS  key file (default sample_data.txt)
//   FRT_MULT  comma separated positive integers, duplicates ignored (default 1,17,51)
//
// Benchmarks are named <op>/<container>/m<mult>, use real time, and report items_per_second and `ns_per_op`.
// The JSON (see gbench_table.py) is the source of truth; the console unit is whatever Google Benchmark picks.
//  insert : build kBatch containers from empty (timed); destroying them is untimed.
//  find   : one pass of find over every line of the file (timed) on a pre-built container.
//  iterate: one full in-order traversal (timed).
//  erase  : erase every unique key from kBatch prepared containers (timed); building and destroying them is untimed.
// insert and erase handle kBatch containers per iteration so the PauseTiming/ResumeTiming cost (~0.5 us per pair)
// is spread over thousands of operations.
// Built twice: frt_gbench (std::map, std::unordered_map, tree exact/prefix) and frt_gbench_splay
// (USE_SPLAY_TREE changes the tree's types, so it needs its own program; only the splay trees are registered).
#include "../FlashRadixTree.hpp"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using u64 = std::uint64_t;

namespace {

struct Workload {
    std::vector<std::string> symbols;  // every line, in file order
    std::vector<std::string> unique;   // distinct keys, first appearance order
    u64 find_sum = 0;                  // sum of value (= unique index) over symbols
    u64 value_sum = 0;                 // sum of 0..unique-1
    u64 sorted_hash = 0;               // fold over the values in sorted key order
    unsigned batch = 1;                // containers per timed iteration for insert/erase
};

inline u64 fold(u64 h, u64 v) { return h * 1000003ull + (v + 1); }

Workload load(const std::string& path, unsigned mult) {
    std::ifstream in(path, std::ios::binary);
    if (!in) { std::fprintf(stderr, "error: cannot open %s\n", path.c_str()); std::exit(1); }
    Workload w;
    std::unordered_map<std::string, u64> seen;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::string s;
        s.reserve(line.size() * mult);
        for (char c : line) s.append(mult, c);
        auto r = seen.emplace(s, w.unique.size());
        if (r.second) w.unique.push_back(s);
        w.find_sum += r.first->second;
        w.symbols.push_back(std::move(s));
    }
    for (u64 i = 0; i < w.unique.size(); ++i) w.value_sum += i;
    std::vector<u64> idx(w.unique.size());
    for (u64 i = 0; i < idx.size(); ++i) idx[i] = i;
    std::sort(idx.begin(), idx.end(), [&](u64 a, u64 b) { return w.unique[a] < w.unique[b]; });
    for (u64 i : idx) w.sorted_hash = fold(w.sorted_hash, i);
    w.batch = unsigned(std::min<u64>(256, std::max<u64>(1, 65536 / std::max<u64>(1, w.unique.size()))));
    return w;
}

// Adapters
struct MapOps {
    static constexpr bool ordered = true;
    std::map<std::string, u64> c;
    void insert(const std::string& k, u64 v) { c.emplace(k, v); }
    u64 find(const std::string& k) const { auto it = c.find(k); return it == c.end() ? ~0ull : it->second; }
    template <class F> void each(F f) const { for (const auto& kv : c) f(kv.second); }
    void erase(const std::string& k) { c.erase(k); }
    size_t size() const { return c.size(); }
};

struct UMapOps {
    static constexpr bool ordered = false;
    std::unordered_map<std::string, u64> c;
    void insert(const std::string& k, u64 v) { c.emplace(k, v); }
    u64 find(const std::string& k) const { auto it = c.find(k); return it == c.end() ? ~0ull : it->second; }
    template <class F> void each(F f) const { for (const auto& kv : c) f(kv.second); }
    void erase(const std::string& k) { c.erase(k); }
    size_t size() const { return c.size(); }
};

template <MatchMode Mode>
struct TreeOps {
    static constexpr bool ordered = true;
    FlashRadixTree<std::string, u64, Mode> c;
    void insert(const std::string& k, u64 v) { c.insert(k, u64(v)); }
    u64 find(const std::string& k) {
        if constexpr (Mode == MatchMode::Prefix) {
            auto* node = c.get(k);
            return node == nullptr ? ~0ull : node->value;
        } else {
            auto it = c.find(k);
            return it == c.end() ? ~0ull : it->value;
        }
    }
    template <class F> void each(F f) { for (auto it = c.begin(); it != c.end(); ++it) f(it->value); }
    void erase(const std::string& k) { c.erase(k); }
    size_t size() const { return c.size(); }
};

void set_counters(benchmark::State& st, u64 ops_per_iter) {
    const double n = double(st.iterations()) * double(ops_per_iter);
    st.SetItemsProcessed(int64_t(n));
    // kIsRate|kInvert gives seconds per op; the 1e9 scale (n/1e9 ops) makes it nanoseconds per op
    st.counters["ns_per_op"] = benchmark::Counter(n * 1e-9, benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <class Ops>
void BM_insert(benchmark::State& st, const Workload* w) {
    const u64 count = w->unique.size();
    const unsigned K = w->batch;
    std::vector<std::unique_ptr<Ops>> cs(K);
    for (auto _ : st) {
        st.PauseTiming();
        for (auto& c : cs) c = std::make_unique<Ops>();
        st.ResumeTiming();
        for (auto& c : cs)
            for (u64 i = 0; i < count; ++i) c->insert(w->unique[i], i);
        benchmark::ClobberMemory();
        st.PauseTiming();
        const bool ok = cs.back()->size() == count;
        for (auto& c : cs) c.reset();  // destruction is untimed
        st.ResumeTiming();
        if (!ok) { st.SkipWithError("size mismatch after insert"); return; }
    }
    set_counters(st, count * K);
}

template <class Ops>
void BM_find(benchmark::State& st, const Workload* w) {
    Ops ops;
    for (u64 i = 0; i < w->unique.size(); ++i) ops.insert(w->unique[i], i);
    u64 sum = 0;
    for (auto _ : st) {
        sum = 0;
        for (const auto& s : w->symbols) sum += ops.find(s);
        benchmark::DoNotOptimize(sum);
    }
    if (sum != w->find_sum) { st.SkipWithError("find checksum mismatch (miss?)"); return; }
    set_counters(st, w->symbols.size());
}

template <class Ops>
void BM_iterate(benchmark::State& st, const Workload* w) {
    Ops ops;
    for (u64 i = 0; i < w->unique.size(); ++i) ops.insert(w->unique[i], i);
    u64 h = 0, cnt = 0;
    for (auto _ : st) {
        h = 0; cnt = 0;
        ops.each([&](u64 v) { h = fold(h, v); ++cnt; });
        benchmark::DoNotOptimize(h);
    }
    u64 sum = 0, cnt2 = 0;  // untimed check
    ops.each([&](u64 v) { sum += v; ++cnt2; });
    if (cnt != w->unique.size() || cnt2 != cnt || sum != w->value_sum || (Ops::ordered && h != w->sorted_hash)) {
        st.SkipWithError("iterate mismatch");
        return;
    }
    set_counters(st, w->unique.size());
}

template <class Ops>
void BM_erase(benchmark::State& st, const Workload* w) {
    const u64 count = w->unique.size();
    const unsigned K = w->batch;
    std::vector<std::unique_ptr<Ops>> cs(K);
    for (auto _ : st) {
        st.PauseTiming();
        for (auto& c : cs) {
            c = std::make_unique<Ops>();
            for (u64 i = 0; i < count; ++i) c->insert(w->unique[i], i);
        }
        st.ResumeTiming();
        for (auto& c : cs)
            for (const auto& k : w->unique) c->erase(k);
        benchmark::ClobberMemory();
        st.PauseTiming();
        const bool ok = cs.back()->size() == 0;
        for (auto& c : cs) c.reset();  // destruction is untimed
        st.ResumeTiming();
        if (!ok) { st.SkipWithError("not empty after erase"); return; }
    }
    set_counters(st, count * K);
}

// One multiplier's workload lives at a time: built on first use, freed when the next multiplier starts.
// Benchmarks are registered (and so run) grouped by multiplier.
const Workload* workload_for(const std::string& keys, unsigned mult) {
    static std::unique_ptr<Workload> cur;
    static unsigned cur_mult = 0;
    if (!cur || cur_mult != mult) {
        cur.reset();
        cur = std::make_unique<Workload>(load(keys, mult));
        cur_mult = mult;
        if (cur->symbols.empty()) { std::fprintf(stderr, "error: no keys in %s\n", keys.c_str()); std::exit(1); }
    }
    return cur.get();
}

template <class Ops>
void register_container(const char* name, const std::string& keys, unsigned mult) {
    const std::string suffix = std::string("/") + name + "/m" + std::to_string(mult);
    auto reg = [&](const char* op, void (*fn)(benchmark::State&, const Workload*)) {
        benchmark::RegisterBenchmark((op + suffix).c_str(), [fn, keys, mult](benchmark::State& st) {
            fn(st, workload_for(keys, mult));
        })->UseRealTime();
    };
    reg("insert", BM_insert<Ops>);
    reg("find", BM_find<Ops>);
    reg("iterate", BM_iterate<Ops>);
    reg("erase", BM_erase<Ops>);
}

}  // namespace

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
    const char* keys_env = std::getenv("FRT_KEYS");
    const std::string keys = keys_env ? keys_env : "sample_data.txt";
    const char* mult_env = std::getenv("FRT_MULT");
    std::vector<unsigned> mults;
    std::stringstream ms(mult_env ? mult_env : "1,17,51");
    for (std::string tok; std::getline(ms, tok, ',');) {
        char* end = nullptr;
        errno = 0;
        const unsigned long m = std::strtoul(tok.c_str(), &end, 10);
        if (tok.empty() || !std::isdigit(static_cast<unsigned char>(tok[0])) || *end != '\0' || errno || m < 1 || m > 100000) {
            std::fprintf(stderr, "error: bad FRT_MULT entry '%s'\n", tok.c_str());
            return 1;
        }
        if (std::find(mults.begin(), mults.end(), unsigned(m)) == mults.end()) mults.push_back(unsigned(m));
    }
    if (mults.empty()) { std::fprintf(stderr, "error: FRT_MULT is empty\n"); return 1; }
    for (unsigned mult : mults) {
#ifdef USE_SPLAY_TREE
        register_container<TreeOps<MatchMode::Exact>>("tree_exact_splay", keys, mult);
        register_container<TreeOps<MatchMode::Prefix>>("tree_prefix_splay", keys, mult);
#else
        register_container<MapOps>("std_map", keys, mult);
        register_container<UMapOps>("std_unordered_map", keys, mult);
        register_container<TreeOps<MatchMode::Exact>>("tree_exact", keys, mult);
        register_container<TreeOps<MatchMode::Prefix>>("tree_prefix", keys, mult);
#endif
    }
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    return 0;
}
