
## Issue tracking
[![Open Issues](https://img.shields.io/github/issues-raw/mattyv/FlashRadixTree.svg)](https://github.com/mattyv/FlashRadixTree/issues)
# FlashRadixTree
Fast key value pair data structure with ordered traversal. On par with std::map with keys with common prefixes and asymmetric key distribution.

If you have keys such as "go" "google" "goggles", "hell", "hello" "hollow" and you need to keep them in an ordered container, it turns out a nice way to find the key is to break the keys up into prefixes and store them in a tree structure. If you know you keys will be there i.e your keys space doesn't change after you fill the container, you can search even faster by checking the first letter of parts of the tree... see below for details.

## Performance Overview
Measured on an Intel i7-13700 (one P-core, isolated), Rocky Linux 10, GCC 14.4, `-O3`. Median nanoseconds per
operation from [Google Benchmark](#google-benchmark-suite-optional), on `sample_data.txt` (288 unique keys, 10,388
lookups with a skewed distribution), keys 1 byte per character (`m1`) and repeated 17 times (`m17`):

| m1 | insert | find | iterate | erase |
|---|---:|---:|---:|---:|
| `std::map` | 69.2 | 37.3 | 2.1 | 56.0 |
| `std::unordered_map` | 17.9 | 8.0 | 1.0 | 15.1 |
| FlashRadixTree, exact match | 77.2 | 23.2 | 1.2 | 61.0 |
| FlashRadixTree, prefix match | 78.4 | 16.2 | 1.3 | 66.4 |
| FlashRadixTree with splay children, exact | 81.7 | 29.5 | 1.6 | 58.2 |
| FlashRadixTree with splay children, prefix | 80.6 | 23.4 | 1.4 | 56.9 |

| m17 | insert | find | iterate | erase |
|---|---:|---:|---:|---:|
| `std::map` | 55.6 | 35.9 | 2.3 | 52.7 |
| `std::unordered_map` | 35.2 | 15.2 | 1.2 | 31.5 |
| FlashRadixTree, exact match | 98.7 | 25.9 | 1.4 | 83.8 |
| FlashRadixTree, prefix match | 97.2 | 16.5 | 1.4 | 84.3 |
| FlashRadixTree with splay children, exact | 124.5 | 32.6 | 1.7 | 107.3 |
| FlashRadixTree with splay children, prefix | 121.6 | 24.0 | 1.8 | 105.7 |

Lookups in prefix mode are about 2x faster than `std::map` and stay flat as keys grow; `std::unordered_map` is
faster still, but unordered. Three passes of three repetitions each; passes agree within a few percent (ranges and
`m51` in [bench/results](bench/results)). Under GCC `-O3` the tree's insert is sensitive to code layout: the same
insert measured by `bench/bench_linux.cpp`, or built with `-O2` or Clang, is 15-20% faster.

## Overview
It's hard to beat STL's' unordered_map for raw speed. Especially lookup speed.
But if you need ordered traversal then you lose the ability to hash and the penalty can be high. Typically the AVL tree implementation tries to balance, but it's trying to optimised against the average case. In the case of calling find() over a key set with non uniform distribution of find() calls your average AVL tree is not optimised for this. 

This project explores some ideas i've had regarding alternate data structures to the unorderd_map and map, and aiming the exploration to key sets with a non uniform distribution and key sets with common prefix's. Example of these can be found in many places. 

### What is a Radix tree? 
Its a compressed form of a Trie. A Trie is a tree of nodes, where each node is a character. The root node is a null character, and each node has a list of children, each child is a character. 

How does a Radix tree differ from a Trie? A Radix tree is a prefix flavour of a Trie. It compresses the trie by merging nodes with a single child to form strings of prefixes.

Below is an example of a Trie containing the words "go" "google" "goggles", "hell", "hello" "hollow".

```
Root
|
+-- g
|   |
|   +-- o
|       |
|       +-- (end of word "go")
|       |
|       +-- o
|       |   |
|       |   +-- g
|       |   |   |
|       |   |   +-- l
|       |   |   |   |
|       |   |   |   +-- e (end of word "google")
|       |   |   |
|       |   |   +-- e (end of word "goggles")
|       |   |
|       |   +-- g
|       |       |
|       |       +-- l
|       |       |   |
|       |       |   +-- e
|       |       |   |   |
|       |       |   |   +-- s (end of word "goggles")
|       |
|       +-- l
|           |
|           +-- l
|               |
|               +-- o
|                   |
|                   +-- w (end of word "hollow")
|
+-- h
    |
    +-- e
    |   |
    |   +-- l
    |   |   |
    |   |   +-- l (end of word "hell")
    |   |
    |   +-- l
    |       |
    |       +-- o  (end of word "hello")
    |
    +-- o
        |
        +-- l
            |
            +-- l
                |
                +-- o
                    |
                    +-- w (end of word "hollow")
```
                    
Below is an example of a Radix tree containing the same words.
```
Root
|
+-- go
|   |
|   +-- (end of word "go")
|   |
|   +-- ogle
|       |
|       +-- (end of word "google")
|       |
|       +-- s (end of word "goggles")
|
+-- h
    |
    +-- ell
    |   |
    |   +-- (end of word "hell")
    |   |
    |   +-- o (end of word "hello")
    |
    +-- ollow (end of word "hollow")
```
    
You can see its more compact and whats more it well structured for cases with common prefixes.
You'll also notice that each level of the tree the first letter is unique. We'll come back to this later.


With some data sets you want to optimise for find speed which as mentioned unordered_map does well, all be it the loss of ordered iteration. 
If you can pre-load the data structure ahead of time, and this may be an advantage you can work with. 
In the case of our Radix tree this can give us an advantage. 

### How to search fast then using this advantage? 
The children of the tree will always have a unique first character, so we can assume that if we have a match of the first character and the node in question is 'End-of-word' with no children, then we have a match, and we can save the comparison on the remaining characters. Likewise if we find a node which is end of word with children, and the lengths of the key and prefix match we can also save a full comparison as this must be the key we're looking for. This is an advantage for most keys sizes, but especially in situations with very long keys.
For this reason the FlashRadixTree has two match modes specified on construction, "Partial" and "Exact". Where partial assumes the case above, and Exact matches the entire key when required.

Let’s run through 3 examples. 
1. We're looking for the key "google" using prefix matching. First character is 'g', and we find a node with some children and the key is an end-of-word. We check the size of "google" to "go", they don't match so we continue... We deduce our next key will be 'o' after stripping off "go" and find a node with no children and the key is an end-of-word. We have our match with 3 actions: find 'g', size check, find 'o'.
2. We're looking for the key "go" using prefix matching. First character is 'g', and we find a node with some children and the key is an end-of-word and the lengths match. We have our key with 2 actions: find 'g', and size check. 
3. We're looking for the key "hello" using prefix matching. First character is 'h', and we find a node with some children and the key is not an end-of-word, so we continue... We deduce the next key is 'e' and we find "ell" which is a node with some children and is an end-of-word, but the key lengths of "ello" and "ell" don't match so we continue on to the last node "o". We have our key with 4 actions: find 'h', find 'e', size check, find 'o'.
You can see that in many cases we make less comparisons than the key length (if you ignore slightly the cost of the find). And the longer the prefixes are the better the ratio of key length to comparison gets. Given the find on each lower child only searches for a single character, we also save the cost of repeated comparisons on the remaining portion of the key.  

The non uniform nature of keys is an interesting case which this structure tries to focus on. In many cases you may find that some keys are more active than others. this is probably very true of a lot of other scenarios. Can we optimise for this. Well..? this is a ticky one...

Enter the curios case of the Splay tree. 

### What is a Splay tree? 
Its a self adjusting binary search tree with the additional property that recently accessed elements are quick to access again. It does this by rotating the trough through a series of "Zigs", "Zags", and "Zig Zag" rotations to bring the accessed node to the root of the tree during the access. This is a very interesting property. A good description of this can be found here: https://en.wikipedia.org/wiki/Splay_tree

It performs basic binary search tree operations such as insertion, look-up and removal in O(log n) amortised time. For many practical purposes, it is the same as the self-balancing binary search tree. It was invented by Daniel Sleator and Robert Tarjan in 1985.
A lot of research has been done into this data structure and to this day it remains a bit of an enigma as to its performance characteristics and temporal locality benefits. But it does seem to work well in some situations for non uniform access. Particularly because of the self adjusting property and the temporal locality of the data.

So in the FlashRadixTree i offer two options. To use the use of the Splay tree or the use of the map. The Splay tree or map is used to populate the child nodes of reach level of our radix tree. As for which is better? It may depend on your key set, and I leave it to you to test which one works better. 


## Example Timings
Per-call distributions (min, 10th, 50th and 90th percentile, max) in CPU cycles, for key sizes from 6 to 1,806
bytes, from `FlashRadixTreeWithSplay -t` on the same i7-13700 core. Each sample includes the counter read itself:
43 instructions and 105 cycles, constant, not subtracted. To rerun: `cd Performance && RUN_PREFIX="taskset -c 4"
./RunPerformance.bash`, then `python3 Performance/Performance.py` (needs pandas and matplotlib).

![find() FlashRadixTree, prefix match](Performance/Performance/tree_prefix_match_cycles_metrics_find().png)
![find() std::map](Performance/Performance/map_cycles_metrics_find().png)
![find() std::unordered_map](Performance/Performance/hash_map_cycles_metrics_find().png)

Large keys: FlashRadixTree performs well against unordered_map and map for find() in these tests (again, I encourage
your own testing). I also look at the top 10% of keys used by find, as typically you want those to be fast.

### As a curiosity: Rattle
[`rattle/`](rattle/README.md) is a port of this tree to [Rattle](https://github.com/anthropics/rattle), a language whose
programs carry machine-checked proofs: the port is proved memory safe and proved to behave as a sorted map. Same core,
same workload (`bench/bench_linux.cpp` and its Rattle twin, identical checksums), median ns per op of 5 interleaved
passes. The C++ is built with the same CMake Release flags as the tables above (`-O3`), with glibc malloc and with
mimalloc:

| | m1 insert | m1 find | m1 erase | m17 insert | m17 find | m17 erase |
|---|---:|---:|---:|---:|---:|---:|
| C++, exact match, glibc malloc | 63.7 | 22.9 | 61.1 | 87.8 | 24.5 | 80.9 |
| C++, exact match, mimalloc | 46.5 | 23.0 | 46.1 | 53.3 | 24.1 | 46.5 |
| Rattle, exact match | 33.3 | 19.6 | 28.6 | 49.3 | 31.0 | 43.4 |
| C++, prefix match, glibc malloc | 73.0 | 18.9 | 66.4 | 98.6 | 19.4 | 84.7 |
| C++, prefix match, mimalloc | 54.5 | 18.8 | 53.2 | 65.4 | 19.4 | 53.5 |
| Rattle, prefix match | 33.4 | 14.6 | 28.4 | 50.1 | 14.7 | 45.6 |

These C++ numbers come from a different harness than the tables above. Exact-match find and both erases agree within
about 1%; three numbers do not: insert (63.7 here against 77.2 for exact match, 73.0 against 78.4 for prefix) and
prefix-match find (18.9 against 16.2). For insert the cause is GCC `-O3` laying the code out differently in the two
programs (with `-O2` or Clang they agree); the prefix-find difference is unexplained, and is likely the same kind of
effect. Compare rows within one table, not across them.

Rattle's default allocator is a verified port of mimalloc, which explains most of the gap; the rest is node layout
(this header keeps each node's children in a `std::map` and frees them through a `std::function` deleter). Raw data:
[bench/results/bench_linux-vs-rattle-2026-12-20.tsv](bench/results/bench_linux-vs-rattle-2026-12-20.tsv).

[Benchmark Graphs](./Performance/Performance/Performance.md) and
[Raw Benchmark Data](./Performance/benchmarks)

## Running the tests

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
ctest --test-dir build --output-on-failure
```

`FlashRadixTree` and `FlashRadixTreeWithSplay` run the unit tests first (print "Unit tests passed"; `-t` skips them).
`alloc_fail_test` and `alloc_fail_test_splay` make every heap allocation inside `insert()` and `erase()` fail in turn and check that
the tree is unchanged afterwards. They replace the global `operator new`, so they are separate programs. For a
sanitizer run add `-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"` (use a Debug build).

### Google Benchmark suite (optional)

`bench/gbench.cpp` times insert, find, iterate and erase of `std::map`, `std::unordered_map` and the tree (exact and
prefix match, plus the splay variant) on the key workload of `bench/bench_linux.cpp` (find over the file's lines, insert/iterate/erase over the unique keys). Like that harness, insert and erase reuse one container, inserting and erasing every key each iteration; each times only its own half. It is off by default; turning it on
uses an installed Google Benchmark or downloads v1.9.5.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFRT_BENCHMARKS=ON
cmake --build build -j8 --target frt_gbench frt_gbench_splay
FRT_KEYS=sample_data.txt FRT_MULT=1,17,51 build/frt_gbench --benchmark_format=json --benchmark_out=a.json
FRT_KEYS=sample_data.txt FRT_MULT=1,17,51 build/frt_gbench_splay --benchmark_format=json --benchmark_out=b.json
python3 bench/gbench_table.py a.json b.json      # Markdown tables, ns per op, one per multiplier
```

`FRT_KEYS` (default `sample_data.txt`) and `FRT_MULT` (default `1,17,51`) pick the key file and multipliers. The splay
variant is a separate program because `USE_SPLAY_TREE` changes the tree's types. The JSON, via `gbench_table.py`, is the source of truth (it uses the median when `--benchmark_repetitions` is given); the console output uses Google Benchmark's own time unit. The usual Google Benchmark flags
(`--benchmark_filter`, `--benchmark_repetitions`, `--benchmark_min_time`) work.

## Usage

The container comes with many standard map like functions. 
For speed I recomend using value_type_pointer get(const Key& key) instead of iterator find(const Key& key) as find() returns an iterator and get() returns a pointer which is much faster. 

The 'Key' type needs to be either std::basic_string or std::basic_string_view. You'll get an error if its not. You can replace they 'value_type' of the type as needed, but it needs to support less than, greater than, and equals operators.  

I recomend using string_view unless you need to erase a lot. As erasing colapses tree nodes so its not possible to combine strig_views to form new string_views. So for the string_view variation it will 'mark as deleted', while string variation will actually erase. string_view will be a lot faster and avoids copying keys so use it if you can get away with it. 

With string_view keys the tree keeps the views you inserted, not copies, so the storage of every key you insert has to outlive the tree. That includes keys you have erased: erase only marks the node as deleted, and the node still points at the key's storage, which a later insert may walk.

The empty key is not stored: `insert("")` is ignored (it returns `end()` and the size does not change), and `find("")`, `get("")` and `contains("")` find nothing.

Erasing from a std::string tree merges nodes, but the node which survives a merge stays where it is: pointers (`get()`) and iterators to other keys stay valid across an `erase()`. A failed `erase()` or `insert()` (std::bad_alloc) leaves the tree as it was, and a failed insert does not take the value you passed.

Iterators to elements stay valid, and compare equal to the new tree's iterators, when a tree is moved. An iterator taken before a move (any iterator, not only `end()`) must not be decremented from the end position afterwards, as that looks for the last element in the moved from tree. As with standard containers, `end()` iterators of different trees compare equal.

Example of creating a new object
```
FlashRadixTree<std::string, int, MatchMode::Exact> rTreeExact;
FlashRadixTree<std::string_view, int, MatchMode::Prefix> rTreePrefix;

auto itInsert = rTree.insert("AB", 1);
auto valExpect = rTree.find("AB");
std::stringstream ss;
for( auto& it : rTree)
{
    ss << it.prefix << "," << it.value << "," << it.getFullKey() << std::endl;
}
rTree.erase("AB");
```
