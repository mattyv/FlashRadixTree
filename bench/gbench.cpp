// Google Benchmark suite for FlashRadixTree. Same workload as bench_linux.cpp (read its header comment):
// keys are the lines of a file, each byte repeated `mult` times; find() runs over every line in file order
// (duplicates included, so frequent keys are looked up often); insert/iterate/erase run over the unique keys
// in order of first appearance, value of unique[i] = i.
//
//   FRT_KEYS  key file (default sample_data.txt)
//   FRT_MULT  comma separated multipliers (default 1,17,51)
//
// Benchmarks are named <op>/<container>/m<mult>; every one reports items_per_second and a `ns_per_op` counter.
//  insert : build the whole container from empty (timed); destroying it is untimed.
//  find   : one pass of find over every line of the file (timed) on a pre-built container.
//  iterate: one full in-order traversal (timed).
//  erase  : erase every unique key (timed); the rebuild before it is untimed (PauseTiming).
// Built twice: frt_gbench (std::map, std::unordered_map, tree exact/prefix) and frt_gbench_splay
// (USE_SPLAY_TREE changes the tree's types, so it needs its own program; only the splay trees are registered).
#include "../FlashRadixTree.hpp"

#include <benchmark/benchmark.h>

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
};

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
    return w;
}

// Adapters
struct MapOps {
    std::map<std::string, u64> c;
    void insert(const std::string& k, u64 v) { c.emplace(k, v); }
    u64 find(const std::string& k) const { auto it = c.find(k); return it == c.end() ? ~0ull : it->second; }
    template <class F> void each(F f) const { for (const auto& kv : c) f(kv.second); }
    void erase(const std::string& k) { c.erase(k); }
    size_t size() const { return c.size(); }
};

struct UMapOps {
    std::unordered_map<std::string, u64> c;
    void insert(const std::string& k, u64 v) { c.emplace(k, v); }
    u64 find(const std::string& k) const { auto it = c.find(k); return it == c.end() ? ~0ull : it->second; }
    template <class F> void each(F f) const { for (const auto& kv : c) f(kv.second); }
    void erase(const std::string& k) { c.erase(k); }
    size_t size() const { return c.size(); }
};

template <MatchMode Mode>
struct TreeOps {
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
    for (auto _ : st) {
        auto ops = std::make_unique<Ops>();
        for (u64 i = 0; i < count; ++i) ops->insert(w->unique[i], i);
        benchmark::ClobberMemory();
        if (ops->size() != count) { st.SkipWithError("size mismatch after insert"); return; }
        st.PauseTiming();
        ops.reset();  // destroy outside the timed region
        st.ResumeTiming();
    }
    set_counters(st, count);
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
    u64 sum = 0, cnt = 0;
    for (auto _ : st) {
        sum = 0; cnt = 0;
        ops.each([&](u64 v) { sum += v; ++cnt; });
        benchmark::DoNotOptimize(sum);
    }
    if (cnt != w->unique.size() || sum != w->value_sum) { st.SkipWithError("iterate mismatch"); return; }
    set_counters(st, w->unique.size());
}

template <class Ops>
void BM_erase(benchmark::State& st, const Workload* w) {
    const u64 count = w->unique.size();
    for (auto _ : st) {
        st.PauseTiming();
        Ops ops;
        for (u64 i = 0; i < count; ++i) ops.insert(w->unique[i], i);
        st.ResumeTiming();
        for (const auto& s : w->unique) ops.erase(s);
        benchmark::ClobberMemory();
        if (ops.size() != 0) { st.SkipWithError("not empty after erase"); return; }
    }
    set_counters(st, count);
}

template <class Ops>
void register_container(const char* name, const Workload* w, unsigned mult) {
    const std::string suffix = std::string("/") + name + "/m" + std::to_string(mult);
    benchmark::RegisterBenchmark(("insert" + suffix).c_str(), BM_insert<Ops>, w);
    benchmark::RegisterBenchmark(("find" + suffix).c_str(), BM_find<Ops>, w);
    benchmark::RegisterBenchmark(("iterate" + suffix).c_str(), BM_iterate<Ops>, w);
    benchmark::RegisterBenchmark(("erase" + suffix).c_str(), BM_erase<Ops>, w);
}

}  // namespace

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    const char* keys_env = std::getenv("FRT_KEYS");
    const std::string keys = keys_env ? keys_env : "sample_data.txt";
    const char* mult_env = std::getenv("FRT_MULT");
    std::stringstream ms(mult_env ? mult_env : "1,17,51");
    static std::vector<Workload*> loaded;  // kept alive for the benchmarks
    for (std::string tok; std::getline(ms, tok, ',');) {
        const unsigned mult = unsigned(std::atoi(tok.c_str()));
        if (mult < 1) { std::fprintf(stderr, "error: bad FRT_MULT entry '%s'\n", tok.c_str()); return 1; }
        auto* w = new Workload(load(keys, mult));
        if (w->symbols.empty()) { std::fprintf(stderr, "error: no keys in %s\n", keys.c_str()); return 1; }
        loaded.push_back(w);
#ifdef USE_SPLAY_TREE
        register_container<TreeOps<MatchMode::Exact>>("tree_exact_splay", w, mult);
        register_container<TreeOps<MatchMode::Prefix>>("tree_prefix_splay", w, mult);
#else
        register_container<MapOps>("std_map", w, mult);
        register_container<UMapOps>("std_unordered_map", w, mult);
        register_container<TreeOps<MatchMode::Exact>>("tree_exact", w, mult);
        register_container<TreeOps<MatchMode::Prefix>>("tree_prefix", w, mult);
#endif
    }
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    return 0;
}
