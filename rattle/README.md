# FlashRadixTree in Rattle

A port of `FlashRadixTree.hpp` to [Rattle](https://github.com/anthropics/rattle), a Rust-like language whose
programs are verified with proofs written in AnTT. The tree is proved memory safe, and its public functions are
proved to behave as a sorted map, with no axioms and nothing left unproved.

## What is proved

Against a model that is a sorted list of keys and values:

| Function | Contract |
|---|---|
| `new`, `clear` | the tree is empty; `clear` frees every node |
| `insert` | the key is added, or its value kept if present; returns whether it was new |
| `erase` | the key is removed; returns whether it was there |
| `find_exact` | gives exactly the model's value for the key |
| `words`, `Words::next`, `Words::key` | iteration visits each entry once, in key order |
| `len`, `is_empty` | the number of entries |
| `get_prefix` | finds every stored key, and never gives a value that is not in the tree |

`get_prefix` is proved only in that weaker form, because the C++ answers keys that are not stored by matching on
first bytes, by design. The destructor frees every node by calling `clear`.

## Layout

- `flash_radix_tree/`: the tree (`src/`), its contracts' definitions (`specs/`) and the proofs (`proofs/`).
- `edge/`: edge labels. `blocks/`: node storage, vendored from Rattle's standard library (Apache-2.0, see its
  `NOTICE`).
- `bench/`: the benchmark, the same workload and checksums as `../bench/bench_linux.cpp`.
- `fuzz/`: random operations checked against a simple model.
- `flash_radix_tree_walk*`: an earlier variant, not proved.
- `results/`: benchmark data, mutation runs (each planted bug and how the proofs refused it) and other evidence.
- `NOTES.md`: how the proofs are built, the differences from the C++, and their limits. `PROOF_TIMES.md`: every
  proof build, with time and memory.

## Building

Rattle runs on x86-64 Linux only. Build its compiler first ([instructions](https://github.com/anthropics/rattle)),
with the Rattle checkout beside this repository (`MODULE.bazel` expects `../../rattle/rattle`). Then, from this folder:

```
bazel build //flash_radix_tree //blocks //edge     # checks every proof
bazel build //bench:bench && bazel-bin/bench/bench -f ../sample_data.txt -m 1 -o first
```

## Speed

i7-13700, one isolated core, median ns per key, dictionary keys (`results/dell-2026-12-20*.tsv`):

| | insert | find | erase |
|---|---|---|---|
| C++ (this repository), glibc malloc | 62.3 | 22.9 | 60.7 |
| C++, mimalloc | 46.4 | 23.0 | 46.0 |
| Rattle | 32.8 | 19.6 | 28.6 |

Rattle's default allocator is a verified port of mimalloc. Most of the remaining difference is node layout: the C++
keeps each node's children in a `std::map` and frees them through a `std::function` deleter.
