# FlashRadixTree in Rattle: port notes

Two crates, both plain Rattle (`.rt`) with functional contracts written but UNPROVED (`proved = False`):

- `flash_radix_tree/` (the like-for-like port of C++ HEAD): nodes in individually allocated blocks owned by a
  `Blocks<Node<V>>` (copied from std's LinkedList), linked by raw `Address` (`*mut u8`): `parent`, `next`, `prev`,
  children `BTreeMap<u8, Address>`. `first_word` + `next` threads word nodes in key order. Edge = inline 15 bytes
  or `Vec<u8>` above. `_insert` is a loop; `_linkWord`, `_unlinkWord`, `_prevWordNode`, `_prevSibling` (BTreeMap
  `range(..key).next_back()`), `_lastInSubtree`, `_absorbOnlyChild`, `_erase`, `_findExact`, `_findPrefix` follow the
  C++. Iteration (`words()`) hops `next`; `Words::key()` climbs `parent` (used only for the untimed order check).
  Only `Blocks::{get,get_mut,insert,remove}` are unsafe. `clear` frees every node via an explicit stack, and the
  destructor is `clear`.
- `flash_radix_tree_walk/`: the earlier safe variant: `Node { prefix: Vec<u8>, value, children: BTreeMap<u8, Box<Node>> }`,
  recursive insert/erase, no word list; iteration walks a stack of `btree_map::Iter` (`cursor()` with keys,
  `values()` without).
- `bench/`: spec of `bench_linux.cpp`; impls `rt_tree_exact|prefix`, `rt_walk_exact|prefix`
  (`-i tree_exact|tree_prefix|walk_exact|walk_prefix|all`; `exact`/`prefix` alias the tree ones).
- `fuzz/`: differential test against `std::BTreeMap` for both crates (300 seeds x 400 ops each, erase-to-empty).

## Real remaining deviations from the C++
- Child map is `BTreeMap<u8,_>` not `std::map` (red-black tree); `_prevSibling` uses a range query instead of `lower_bound`.
- Rattle's allocator vs glibc malloc; node size differs (Edge is 16+8+24 bytes plus a `Vec` header, `Option<V>`).
- C++ copies strings in some timed loops; Rattle uses slices.
- No exception rollback (Rattle has no exceptions; allocation failure aborts).
- `deleted` flag and `fullKey` cache dropped (not needed without iterator invalidation / string_view keys).
- `get_prefix` only checks the first byte per edge (same as C++ `_findPrefix`); results for absent keys are
  unspecified but memory-safe (proved: a stored key is found, and any result is some entry's value). Empty keys
  are rejected.

## Rattle findings
- Compiled almost first try; only compiler error class hit: values that can't be dropped (linear types). Fixes:
  `impl<'a, V: Drop> ...`, `#[derive(Drop)]` on structs holding references/addresses, including iterator temporaries.
  Generic containers need `V: Drop`, which spreads through every impl.
- Rust dialect (`.rs`) can't carry contracts and has no maps with functional contracts, so the library is `.rt`
  and the bench is `.rs`.
- `std::alloc::allocate_one` is not public; `Blocks` uses `allocate::<T>(1)` + `ptr::write/read` + `deallocate`.
  `Blocks` is private to std's LinkedList, so it was copied (`src/blocks.rt`, `specs/Linked*.antt`).
- The runtime `index` argument of std's `Blocks` ops is unused; here it is dropped and contracts use existentials.
- Unproved builds do not check contract/spec text beyond parsing: a bad spec only fails once proofs are enabled
  (first proof build of the walk crate's specs gave 5 scope errors for `⊤`/`≤`, fixed by adding imports).
- First proof-mode build takes ~75-160 s, unproved ~6-11 s.
- AnTT has no nested data types, so the recursive tree model is function/list based; the new crate's model uses a
  fuel-bounded `entries_of nodes root` over the Blocks entry list (specs/Lib.antt, UNCHECKED).

## Proof status
(Updated 2026-12-19, after the cleared-tree change: `clear`, `drop = clear`, the C++ null tests.)
- `blocks/` (layer 1 and the by-address additions): PROVED, no axioms.
- `edge/` (layer 3): PROVED.
- `flash_radix_tree/` (layers 2, 4, 5): PROVED WHOLE. No `unproved` line, no `pending.rt`, no `proved = False`, no
  axioms. Every function: `words::link_after`, `unlink`, `take_place` (layer 4); `tree_node`, `len`, `is_empty`,
  `last_child`, `last_in_subtree`, `prev_sibling`, `prev_word_node`, `link_word`, `unlink_word`,
  `absorb_only_child`, `free_all`, `new`, `clear`, `insert`, `insert_rooted`, `erase`, `find_exact`, `get_prefix`,
  `words`, `Words::next`, `Words::key`, and the destructor `drop` (layer 5: memory safety, no overflow, and the
  invariant `IsWhole` = cleared or a tree, established by `new` and kept by `clear`, `insert`, `erase` and `drop`).
  `free_all` and `clear` are proved to leave no block. Layer 6 (functional contracts): the model, the
  representation relation are written; the contracts of `find_exact`, `insert` (with `insert_rooted`, `link_word`
  and the helpers under it), `new`, `clear`, `erase` (with `absorb_only_child`), `words`, `Words::next`,
  `Words::key`, `len`, `is_empty` and `get_prefix` (weak contract) are all PROVED (see "Layer 6"). Layer 6 is
  complete: every public function has a contract against the sorted list of entries.
- `flash_radix_tree_walk_mem`: memory safety PROVED earlier (no functional contracts). Not touched in this work.
- `flash_radix_tree_walk`: NOT proved (12 errors that predate this work). Not touched.

## Layer 1: std's `Blocks`, vendored and PROVED (crate `blocks/`)
`//blocks` builds with proofs on, no holes, no `proved = False`, no `unproved`, no axioms. All ten by-hand proofs of
std's blocks.rt, the `agrees` and both `threads` answers carry over. Eight functions' proofs are byte-identical to std's
after the renames below; `remove` and `insert` each have one step changed (item 4).

Files and where they come from (std = rattle/library/std in the Rattle repository):
| here | from std | text changes |
|---|---|---|
| src/lib.rt | src/collections/linked_list/blocks.rt | items 1-4 below |
| specs/Linked.antt, specs/Linked/Owning.antt | specs/Collections/Linked.antt, Linked/Owning.antt | module paths only |
| specs/Lib.antt | the four lines of specs/Lib.antt that name `linked`, `linked_owning`, `vec`, `MutValue` | paths |
| specs/Allows.antt | specs/Allows.antt's line `("collections", allocations)` | written as `("", allocations)`: item 5 |
| proofs/Linked/{Each,Laws,Lending,Dropping}.antt | proofs/Collections/Linked/ | paths and names only |
| proofs/Linked/Nodes.antt | same | paths only (lemmas on `AreLinked`, `links_of`; no goal here uses them yet) |
| proofs/Linked/Functions.antt | same | paths, names, `private.` -> `contracts.` (item 1), and item 4 |
| proofs/Lists.antt | proofs/Collections/Deque/Lists.antt (Nodes.antt imports its `by_index`) | none |
| proofs/Threads.antt | the two `-threads-by_hand` answers of proofs/Concurrency/Threads.antt, and `in_each`, `blocks_own`, `blocks_lend`, `nodes_own` of specs/Lemmas/Threadless.antt | paths, names |
| proofs/Lib.antt, proofs/Linked.antt | the `Blocks` entries of proofs/Lib.antt and proofs/Collections/Linked.antt | paths, names |
| proofs/Retyping.antt | NEW, not from std: item 4 | |

Every change:
1. Visibility: `pub(super)` -> `pub` (types, fields, functions). So the methods' contracts move from
   `Rattle.std.crate.contracts` to `Rattle.blocks.contracts`, and Functions.antt names them `contracts.` not `private.`.
2. Paths and names: `Rattle.std...Collections.Linked` -> `Rattle.blocks...Linked`; the prefix
   `collections-linked_list-blocks-` is gone from every goal, contract and type name (the crate root is the module).
3. `#![total]` at the top of lib.rt, as std's lib.rt has. Without it `uses` lists the allocator calls as partial and
   std's `has (calls_function ..) refl` fails ("expected `none ≡ some ..`").
4. UNAVOIDABLE CODE CHANGE: std's private `intrinsics` module can't be reached or redeclared outside std ("only `core`,
   `alloc`, `os` and `std` can declare this"). `load`/`store` come from the public `core::operations` (same MIR
   operation, proofs unchanged). `retype` has no public form, so its two uses (`*mut u8` -> `NonNull<T>` in `remove`,
   `NonNull<Node>` -> `*mut Node` in `insert`) are `core::operations::transmute`, also one MIR assignment with no call.
   `NonNull::new_unchecked`/`as_ptr` were tried first and can't be used in `remove`: they need `T` to outlive the call,
   which `#[may_dangle] T` doesn't give. In each proof the step `converting refl .. refl` became `transmuting ..` plus
   `rewriting_latest`, and proofs/Retyping.antt (56 lines, two `grind` cases each way) proves what `transmuting` asks:
   a pointer's bytes decode the same as a raw pointer and as a `NonNull` when the address isn't 0. Contracts unchanged.
5. specs/Allows.antt gives the whole crate the allowance `allocations`, which is what std's own Allows.antt gives
   `collections::linked_list::blocks`. std's proofs of `remove` and `insert` use `implementing_listed`, which needs it.
6. NOT vendored: proofs/Collections/Linked/Answers.antt and proofs/Invariants/Linked.antt. They answer goals and give
   loop invariants of `LinkedList`'s own functions (push_front, iter, ..), which this crate doesn't have. They remain
   the style model for layers 4-5.
7. `Blocks-first_values` (specs/Lemmas/FirstValues.antt) was not needed: nothing here puts a `Blocks` in a static.

No by-hand proof failed to carry over.

## Layer 2 finding: std's index arguments are RUNTIME values, and a tree has none (decision needed)
std's `get(&self, index: usize, at)`, `get_mut`, `remove`, `insert` and `Lent::take` take the block's position in
the model list as a real `usize` (`requires { IsAt self.now index at }`). `LinkedList` always knows it (0, `len - 1`,
or the loop counter). The tree reaches a node by address only (`parent`, `next`, `prev`, a child map entry), and
`remove` shifts every later index, so no stored index survives an erase. So the tree can call `insert(0, ..)` and
`lend()` as they are, but not `get`, `get_mut`, `remove` or `take` without an O(n) search or a new maintained field
(a real change to the executable, which the rules forbid).
- Ghost parameters (`ghost index: { ℕ }`) don't fit either: Invariants.antt gives them as a function of the caller's
  own parameters, not of a loop's current node.
- DECIDED (coordinator): index-free entry points as ADDITIONS to `blocks/`. Done and PROVED, see the next section.

## Additions to `blocks/` for callers that know nodes by address (NOT from std; PROVED, no axioms)
Files: `blocks/src/by_address.rt`, `blocks/specs/Apart.antt`, `blocks/proofs/ByAddress.antt`. std's ten functions and
their proofs are untouched. Each new function's body is the body of std's function, so the generated code is the same.
- `specs.apart.AreApart entries`: the entries' addresses (as numbers) are pairwise distinct. `IsNew a entries`: no entry
  is at address `a`. Both are recursive on the list.
- `Blocks<Node<Links, T>>::apart(&mut self)`: an empty function (a no-op lemma, like std's `take_from`) with
  `ensures same { self.new ≡ self.old }` and `ensures apart { AreApart self.old }`. Its by-hand proof opens the `&mut`,
  and for each pair of blocks shows that equal addresses are impossible: each block owns `raw_bytes p (1 + n)` (a node
  has at least a pointer's bytes, std's own `has_size`), and core's `bytes_exclusive` turns two of those at one address
  into `never`. So distinctness holds of every `Blocks` of nodes at any time; a caller calls `apart()` (free at run
  time) after `insert` to learn it for the new list. It is for `Node<Links, T>` only: a zero-sized `T` could share
  addresses.
- `get_at`, `get_mut_at`, `remove_at` (on `Blocks<T>`) and `Lent::take_at`: std's `get`, `get_mut`, `remove`, `take`
  without the index argument. Each has `requires held { (index : ℕ) × IsAt self index at }` and
  `requires apart { AreApart self }`, and each ensures clause is std's, for EVERY index at which the address is:
  `(index : ℕ) → IsAt self.old index at → ..std's clause..`. So a caller that keeps a ghost index for a node gets std's
  contract at that index. The by-hand proofs are std's with the index taken from the `held` witness, and one pure lemma
  (`at_same`: under `AreApart`, two indices with one address are equal).

## Layer 2: the tree's node in std's layout (code done; checksums and fuzz pass)
- `flash_radix_tree` depends on `//blocks`. Its own copy of `Blocks` (`src/blocks.rt`, `specs/Linked*.antt`) is deleted.
- A node is `blocks::Node<Links, TreeNode<V>>`: `links.previous`/`links.next` are the word list's `prev`/`next`, and
  `TreeNode { value, prefix, parent, children }` is the rest. One heap block per node, as before.
- Calls are `insert(0, ..)` (a new block goes to the front of the model list), `get_at`, `get_mut_at`, `remove_at`.
- std's `Node` has no `Drop`, so a removed node is taken apart by pattern (`let Node { links: _, value } = ..`). In
  `erase` the removed leaf is dropped in a block of its own, so it is freed where it was before.
- `flash_radix_tree/BUILD.bazel` has `proved = False` again so that bench and fuzz build; layers 3-6 will remove it.
- `flash_radix_tree/specs/Lib.antt` and `proofs/` are still the previous attempt's (unchecked, written for the old
  node record `NodeM`); they will be rewritten with layers 3-6.

## Negative tests of the `blocks/` additions (each one REFUSED, then restored; rows in PROOF_TIMES.md)
| function | deliberate wrong change | result |
|---|---|---|
| `apart` | `ensures same { self.new ≡ [] }` | refused |
| `get_at` | `Has self.now (index + 1) ..` | refused |
| `get_mut_at` | `requires apart` removed | refused |
| `remove_at` | `without self.old (index + 1)` | refused |
| `take_at` | `self.new ≡ self.old` | refused |

## Layer 3: `Edge`, PROVED (crate `edge/`, no `proved = False`, no `unproved`, no axioms)
- `flash_radix_tree/src/edge.rt` moved to its own crate `edge/` (`edge/src/lib.rt`), so it is proved on its own. The
  executable code is the same text; `flash_radix_tree` now depends on `//edge`.
- Model: `ghost Value = { List ℕ }`, the bytes: `cond (leb len 15) (take len inline) heap` (`edge/specs/Lib.antt`).
- Invariant (ghost field `stored`): `len ≤ 15 → length heap ≡ 0` and `15 < len → length heap ≡ len`.
- Contracts: `new` gives `[]`; `from(bytes)` gives `bytes.now`; `len` is `length`; `as_slice` gives the bytes;
  `first` requires `0 < length` and gives `item_at self.now 0`; `append` gives `self.old ++ other.now`.
- Memory safety comes with the proof: every index (`inline[i]`, `bytes[i]`, `heap[0]`, `inline[..len]`) and the
  `len + other.len` sum are goals, all discharged. Two loop invariants (`edge/proofs/Invariants.antt`) and three
  answers (`edge/proofs/Lib.antt`).
- Negative test: `append` with `other.now ++ self.old` is refused.
- Code changes: none to executable code (added `#![targets("x86_64-linux")]`, the ghost field, the model and the
  contracts; the tree's `use` line changed from the module to the crate).

## Layer 4: the word-list operations, PROVED against `Blocks`' contracts (no axioms)
Files: `flash_radix_tree/src/words.rt` (code, contracts, claims), `specs/Words.antt` (what a contract sees),
`proofs/Chain.antt` (pure lemmas, about 900 lines), `proofs/Words.antt` (the answers to the goals).

- **Model.** The word list is `order : List Pointer`, the addresses of its nodes from the first.
  `WordList nodes first_word order` says: `first_word` points to `order[0]` (or is null if `order` is empty); the
  addresses in `order` are pairwise distinct; and each `order[i]` is a non-null address of a block in `nodes` whose
  `links.previous` points to `order[i-1]` (null for `i = 0`) and whose `links.next` points to `order[i+1]` (null at
  the end). Nodes outside `order` are not constrained (their links are never read).
- **Functions and contracts** (each also ensures `AreApart nodes.new` and `SameValues nodes.old nodes.new`: the same
  blocks at the same indexes with the same values; only links differ):

| function | C++ | requires | ensures: how the order changes | state |
|---|---|---|---|---|
| `unlink(nodes, first_word, node)` | `_unlinkWord` | `order[i] = node` | `WordList new (without order i)` | PROVED |
| `link_after(nodes, first_word, node, prev)` | `_linkWord` after `_prevWordNode` | `prev` is `order[i-1]` (null if `i = 0`), `node` is a held block outside `order`, not null | `WordList new (with_one order i node)` | PROVED |
| `take_place(nodes, first_word, node, child)` | the relinking in `_absorbOnlyChild` | `order[i] = child`, `node` a held block outside `order`, not null | `WordList new (set order i node)` | PROVED |
| `prev_word_node` | `_prevWordNode` | | | NOT in this layer: it walks `parent` and `children`, so its contract needs the tree's shape (layer 5) |

- As in `by_address.rt`, the ghost `order` and `i` are the witness of a `requires` clause, and each `ensures` holds
  for every `order` and `i` that fit.
- Each function body has `prove!` claims (never run, no part of the contract) that name the state after each
  `if`, so that later goals share it.
- Negative tests, each REFUSED (rows in PROOF_TIMES.md): `unlink` ensuring `without order (i + 1)`; `link_after`
  storing `prev` instead of `node` in the next node; `unlink` setting `first_word` to `prev`; a lemma
  (`without_high`) stating the wrong index; `link_after` without `requires CanLink`; `take_place` ensuring
  `set order (i + 1) node`.
- The tree's `link_word`, `unlink_word` and `absorb_only_child` call these (they are proved too, in `lib.rt`).

## Layer 5: shape invariant and memory safety (all PROVED, the destructor too)

### Per-function proof state
| Function | State | Contract proved |
|---|---|---|
| `tree_node` | PROVED | `result.value ≡ fresh value prefix parent` |
| `len`, `is_empty` | PROVED | `result ≡ size`, `result ≡ eqb size 0`; layer 6: `length es`, `eqb (length es) 0` |
| `last_child` | PROVED (free function over `nodes`) | `IsLastChild`: null and no children, or a child of the node |
| `last_in_subtree` | PROVED (free) | `IsLastBelow`: a childless block at or below the node (by keys) |
| `prev_sibling` | PROVED (free) | `IsSiblingBefore`: null, or a child of `parent` under another byte |
| `prev_word_node` | PROVED (free) | `IsWordBefore`: null, or another block, which has a value |
| `link_word` | PROVED (free, takes `nodes` and `first_word`) | given `CanThread` (the node is the one word the list lacks), the list has every word afterwards; values unchanged |
| `new` | PROVED | establishes `IsTree` |
| `insert` | PROVED | memory safety, `size + 1` cannot overflow, and `IsTree` is kept on both returns. Layer 6: `added`, `adds` |
| `find_exact`, `get_prefix` | PROVED: memory safety and no overflow | layer 6: `find_exact` is `lookup`; `get_prefix` has `hit` and `stored` |
| `words`, `Words::next`, `Words::key` | PROVED: memory safety. `Words` has the ghost invariant `IsCursor` | layer 6: `IsAtEntry`, `value_at`, `key_at` |
| `words::link_after`, `unlink`, `take_place` | PROVED (layer 4) | see "Layer 4" |
| `unlink_word` | PROVED (free, takes `nodes` and `first_word`) | `words::unlink`'s contract: values unchanged, the list is the old one without the node |
| `absorb_only_child` | PROVED (free, takes `nodes` and `first_word`) | given `IsLone` (a tree, but that `node` has no value, a parent and one child), `IsTree` afterwards with the same root and size |
| `erase` | PROVED | memory safety, `size - 1` cannot underflow, and `IsTree` is kept on every return. Layer 6: `without`, `has` |
| `free_all` | PROVED (free, takes `nodes` and `root`): the loop of `clear` | given `IsTree`, every `remove_at` is of a block that is still there (no double free, no read of a freed block), and `ensures freed { nodes.new ≡ [] }`: no block is left |
| `clear` | PROVED | `ensures cleared { IsCleared .. }`: no root, no first word, size 0, no blocks; keeps `IsWhole` |
| `insert` (the null test) and `insert_rooted` (the rest of C++ `_insert`) | PROVED | `insert` gives a cleared tree a root again, which is `IsTree`; `insert_rooted` requires a root |
| `drop` | PROVED: `self.clear()` | keeps `IsWhole` at its return. A `Drop` impl cannot carry an `ensures` of its own (see "The destructor") |

The read-only results rest on `IsWhole` on entry: cleared, or `IsTree`. `new`, `clear`, `insert` and `erase` are
shown to give it.

### The destructor and `clear` (changed 2026-12-19: the port had deviated from the C++ here)
What the C++ does: `~FlashRadixTree() { clear(); }` (FlashRadixTree.hpp:421-423), and `clear()` frees the nodes and
then sets `_root = nullptr`, `_size = 0`, `_firstWord = nullptr` (hpp:605-611). Every member tolerates a null root:
`_insert` makes a root again (hpp:623-626), `_erase` returns false (hpp:908), `_findExact` and `_findPrefix` loop
`while (currentNode != nullptr)` (hpp:785, 831). So the C++ class invariant is "a tree, or cleared".

The deviation: the port had no `clear`, its destructor freed every node and left `root` pointing at a freed block,
its `insert`, `find_exact` and `get_prefix` had no null test, and its invariant was `IsTree` alone. Rattle asks for a
struct's invariant at the return of `fn drop(&mut self)`, and a tree whose root has been freed is not `IsTree`, so
the destructor had one goal that could not be proved and was kept as an `unproved` line. An earlier version of
these notes called that goal unavoidable and dismissed the invariant "a tree, or torn down" as not viable. Both
were wrong: the null tests that the C++ has turn "cleared" back into "a tree" wherever a tree is needed. (The
earlier note that this had been approved came from a misread message and is withdrawn.)

The fix (all like for like with the C++; see "Code changes the proofs need"):
- Invariant `IsWhole root first size ms = IsCleared root first size ms ⊎ IsTree root first size ms`, with
  `IsCleared = (root.address ≡ 0) × (first.address ≡ 0) × (size ≡ 0) × (ms ≡ [])`. Null is stated as address 0, as
  everywhere in these specs (`is_null` promises that and no more).
- `pub fn clear(&mut self)`: `if !self.root.is_null() { free_all(&mut self.nodes, self.root); }`, then
  `self.root = null; self.size = 0; self.first_word = null`, in the C++'s order. `drop` is `self.clear()`, in
  `lib.rt`. `src/pending.rt` and the `unproved` line are gone.
- `insert` starts with `if self.root.is_null() { self.root = self.nodes.insert(0, tree_node(None, Edge::new(),
  null)); self.nodes.apart(); }` (what `new` does), `erase` returns false on `key.is_empty() || self.root.is_null()`,
  and the loops of `find_exact` and `get_prefix` are `while !current.is_null() { .. } None`. `words`, `Words::next`
  and `Words::key` already tested for null; `len` and `is_empty` read only `size`.
- `free_all` has `ensures freed { nodes.new ≡ [] }`, so the destructor leaks nothing. `nodes ≡ []` is NOT obtained
  from `self.nodes = Blocks::new()`: it is proved of the blocks that `free_all` leaves. `IsDropping` gained
  `AllReached ms stack left`: for some ghost `depth`, every block is on the stack, or waits to be pushed, or has a
  parent that is a block, has it in its map of children, and is less deep. At the start `depth` is the length of the
  node's key. Freeing a block moves its children from the third case to the second (they are the entries of its
  map), pushing moves one from the second to the first. With the stack empty and nothing waiting, every block would
  have a strictly shallower parent block, so there is none (`drop_done`, by induction on the depth).
- How the proofs use `IsWhole`: `rooted_tree` (a root that is not null gives `IsTree`), `found_tree`/`held_tree` (a
  block gives `IsTree`), `whole_list` (either way there is a list of words), `unrooted` (a null root gives
  `IsCleared`), in `proofs/Whole.antt`. The loops of `find_exact` and `get_prefix` keep
  `current.address ≢ 0 → Found (heap ..) current`.

A limit that remains, stated exactly: Rattle takes the contract of an impl's method from its trait ("an impl's method
takes its `ghost`, `requires` and `ensures` clauses from its trait"), and `Drop::drop`'s is `ensures { dropped self }`
on the value as it was. So "no block is left" is proved as a contract of `clear` and of `free_all`, and `drop` is
the one call `self.clear()`; it cannot be written as a contract of `drop`. A destructor with an EMPTY body would
also pass the proofs (it keeps the invariant; `Blocks`, like std's, frees nothing when dropped). The mutation was
run and it passes: see the table below. Leak-freedom of the destructor therefore rests on reading that one line.
A `prove!` claim in `drop` could say it, but `self` cannot be named in a claim there without a new `let`, which
would be executable text; not done.

The ways out that were weighed before (kept for the record, corrected):
1. Leave `drop` as one unproved line. Was taken, now undone.
2. Change the type so that the destructor consumes the tree's parts by value. `std::slot::Slot<T>` has `take()`
   with no flag ("Room for values, with no flag that says whether it is full"), so this would not have cost a
   discriminant; the earlier note that it needs an `Option` field was inaccurate. Not needed now.
3. TAKEN: "a tree, or cleared", with the C++'s null tests.
4. A change in Rattle so that a destructor need not leave the invariant true. Not needed now.

Code mutations and negatives for this change (2026-12-19; each restored, then BUILD OK; outputs in
`results/mutations_cleared/`, lists in `tools/mutations/mut6.py` and `neg6.py`):
| Mutation | Result | Refused by |
|---|---|---|
| `clear`: skips the freeing | REFUSED | goals `invariant_of-self` and `returns-clause-cleared` unproved (`nodes = args.self.old.nodes`) |
| `clear`: frees without the null test | REFUSED | goal `free_all-requires-clause-whole` unproved |
| `clear`: leaves the root pointing at the freed block | REFUSED | goals `invariant_of-self`, `returns-clause-cleared` |
| `clear`: leaves the size | REFUSED | same two goals |
| `clear`: leaves the first word | REFUSED | same two goals |
| `drop`: `free_all(&mut self.nodes, self.root)` (the old destructor) | REFUSED | goals `free_all-requires-clause-whole` and `invariant_of-self` of `drop` |
| `drop`: empty body (leaks every block) | PASSES | nothing: see the limit above |
| `free_all`: frees the root only (does not push the children) | REFUSED, weak | written answers no longer fit (2 type errors); no goal of its own is listed |
| `free_all`: `break` after one block | REFUSED, weak | names changed (2 errors) |
| `insert`: does not make a root again | REFUSED | goal `insert_rooted-requires-clause-rooted` unproved |
| `insert`: makes a root when there is one already (`!` on the test) | REFUSED | goal `insert_rooted-requires-clause-rooted` unproved (and one renamed field) |
| `erase`: reads the root in the branch for no root | REFUSED | goal `get_at-_stale-requires-clause-held` unproved |
| `find_exact`: reads `current` after the loop, where it is null | REFUSED | goal `get_at-_stale-requires-clause-held` unproved |
| `find_exact`: reads the root before the null test | REFUSED | goal `get_at-_first-requires-clause-held` unproved (and 2 renumbered answers) |
| `get_prefix`: reads the root before the null test | REFUSED | goal `get_at-_first-requires-clause-held` unproved |
| `words`: reads the root, which may be null | REFUSED | goal `get_at-_root-requires-clause-held` unproved |
| NEGATIVE: invariant `IsTree` only, as before | REFUSED | `clear`'s goal `invariant_of-self` unproved (and the answers that give `inr`) |
| NEGATIVE: `free_all` ensures `nodes.new ≡ nodes.old` | REFUSED | type error in `free_all`'s answer (`[]` is not `nodes.old`), and `clear`'s two goals unproved |
| NEGATIVE: `clear` ensures `IsTree` | REFUSED | goal `returns-clause-cleared` unproved |
| NEGATIVE: `IsCleared` without `ms ≡ []` | REFUSED | answers no longer fit, and five `get_at .. requires apart` goals of `find_exact`, `get_prefix`, `Words::key` unproved |
| NEGATIVE: `insert_rooted` without `requires rooted` | REFUSED | goal `loop-remaining-init` unproved |
`erase` without its new null test would still be memory-safe (its loop already tests `current`, as the C++'s does),
so that removal is not a mutation the safety proof can refuse; the test is there to match hpp:908.
The `free_all` mutations are refused only because the written answers stop fitting: its goals all have written
answers, so a changed body shows up as a type error in an answer before any goal is listed.

### The invariant (`specs/Tree.antt`), a ghost field of `FlashRadixTree`
The blocks are read as a heap `heap ms : address → Option entry` (the links left out). `IsTree root first size ms` =
- `AreApart ms`: no two blocks share an address;
- some ghost `key : address → bytes` with `IsShape (heap ms) root key`: nothing is at null; the root is a block with
  no parent; for every block, each `(k, c)` of its map is a block whose parent is this one and whose edge starts
  with `k` (`ChildOk`); a null parent means it is the root; otherwise its parent is a block that has it in its map
  under its edge's first byte (`ParentOk`), and `key node = key parent ++ edge`. The keys rule out cycles;
- `AreFull (heap ms) 0`: a non-root node without a value has two children or more;
- some `order` with layer 4's `WordList ms first order` and `Threaded`: the list's members are blocks with a value,
  and every block with a value is in the list;
- `size ≡ count (values ms)`: the number of blocks with a value.

`insert`'s loop invariant is `IsInserting`: still looking (`IsTree`, the loop's node is a block, nothing inserted,
the value not taken); or under a split's new node (`IsPending`: all of `IsTree` but that this node has no value and
may have one child, and has none at the key's next byte); or done (`IsTree` with `size + 1`, `inserted` not null,
nothing left of the key). Three `prove!` claims in `insert` state the summary that the next step uses: `IsSplit`
after the four writes of a split, `IsGrown` before `link_word` in the other two paths.

`absorb_only_child` requires `IsLone root first size ms node`: all of `IsTree`, but that `AreFull` skips `node`,
which is a block with no value, a parent, and exactly one child. Its `for` loop over the child's children has the
invariant `Reparenting start now kids left node`: `left` is `kids` from some index `j` on; the first `j` children
have `node` for a parent; every other block has the parent, value, edge and children it had at the loop's start;
the list of words and the count are as they were. `absorbed` (`proofs/Absorb.antt`) puts the steps together:
`take_place` (when the child had a value), `remove_at(child)`, the loop, the write of the merged node. The new
`key` is the old one with `node`'s key replaced by the child's.

`erase`'s loop invariant is `IsErasing`: `current` is a block, and either nothing of the key has been used, or
`parent` is a block and is `current`'s parent. Two `prove!` claims state the summary the next step uses:
`IsUnmarked` after the value is cleared and `size` lowered (all of `IsTree`, but that `AreFull` skips `current`,
which has no value and has `parent` for its parent), and `IsPruned` after a leaf is freed (the same for `parent`,
which keeps at least one child if it has no value and is not the root). From these: more than one child gives
`IsTree`; one child gives `IsLone current`; a freed leaf gives `IsTree` when the parent is the root, has a value or
has not exactly one child, and `IsLone parent` otherwise. `size - 1` cannot underflow because the node being
unmarked has a value, so the count is at least one.

`size + 1` cannot overflow: `count ≤ number of blocks`, and the blocks are at distinct non-null addresses below
2^64, so there are at most 2^64 - 1 (`proofs/Bound.antt`, a pigeonhole by induction on the bound). std's own
`LinkedList` checks its count at run time instead; this needs no saturating arithmetic and no run-time check.

### Proof files (`flash_radix_tree/proofs/`)
- `Heap.antt`: the heap view (`find`, a write, a new block). `Shape.antt`: the helpers' lemmas. `Thread.antt`,
  `Lists.antt`: the list of words. `Writes.antt`: `Wrote` (a `get_mut_at` write) and `Added` (`insert(0, ..)` and
  `apart()`): what each does to the heap, `AreApart`, `Held`, `WordList` and the count. `Maps.antt`: what
  `BTreeMap::insert` does to the entries (`PutIn`), unique keys. `Grow.antt`: `tree_new`, `marked_shape`,
  `leaf_shape/full/thread`, `split_shape/full/threaded`, on abstract heaps. `Insert.antt`: `marked`, `leafed`,
  `split_done`, `linked_tree`, the loop-state lemmas. `Bound.antt`: the count fits. `Tree.antt`: the answers.
  `Invariants.antt`: the loop invariants.
- Layer 6: `Model.antt` (the entries), `Find.antt`, `Order.antt`, `Place.antt`, `Put.antt` (`insert`), `Out.antt`
  (`erase`), `Walk.antt` (iteration), `Count.antt` (`len`), `Prefix.antt` (`get_prefix`).
- Added for `erase`: `Writes.antt` gained `Removed` (a `remove_at`): the heap without that address, `AreApart`,
  `WordList` when the block is not in the list, the count. `Maps.antt` gained `TakenOut` (what `BTreeMap::remove`
  does to the entries); `Writes.antt` also has `removed_gone` (a freed block is not `Held`). `Absorb.antt`: `lone_at`, `lone_apart`, `merged_shape/full/placed/kept`, the loop lemmas
  `reparent_start/held/step`, `absorbed`. `Erase.antt`: `erasing_word`, `unmarked`, `leaf_gone`, `filled`,
  `unmarked_tree/lone`, `pruned_tree/lone`.

### Supporting changes in the other crates (contracts only, no executable change)
- `blocks/`: `apart()` also ensures `real { AreReal self.old }` (no block at null) and
  `in_space { AreBelow (2 ^ 64) self.old }` (every block's address is in the address space). Both proved with no
  axiom from the allocator's fact for an owned block (`points_place` gives `IsPlace`, with `not_null` and
  `in_space`), in `blocks/proofs/ByAddress.antt`. The by-hand proof is target-generic, so it shows
  `address_space ≤ 2^64` for both pointer sizes.
- `edge/`: `Edge::len` also ensures `fits { 2 * result < 2 ^ 64 }`.

### Negative tests of contracts (each REFUSED, then restored; rows in PROOF_TIMES.md)
- `blocks`: `AreReal` as "no block at address 1"; `AreBelow (2 ^ 63)`: refused.
- `IsGrown` with the count unchanged: refused, `omega` reports the goal does not follow.
- `IsInserting`'s done state with the old size; `AreFull` without the parent test (so the root too must be full);
  the leaf path claiming `IsGrown` of `current`: refused, by proof terms that no longer fit (weaker evidence).
- `erase`/`absorb` (2026-12-19): `absorb_only_child` promising `IsTree` with the old first word; `absorb_only_child`
  without `requires lone`; `unlink_word` promising the list without entry `i + 1`; the `IsUnmarked` claim with the
  size not lowered; the `IsPruned` claim of the freed leaf; `IsErasing` with `parent` and `current` swapped: all
  refused, by proof terms that no longer fit (weaker evidence; the code mutations below give the stronger kind).
- From milestone 1 (older invariant): `is_empty` ensuring `eqb size 1`, `last_in_subtree` without `requires`,
  `ensures Held` for `MaybeHeld`: refused.

### Code-mutation tests (2026-12-19, on the current proofs; each REFUSED, then restored and rebuilt OK)
Strong: the goal itself has no proof (the tactic or `omega` reports it).
| Function | Mutation | How refused |
|---|---|---|
| `is_empty` | `== 1` | goal unproved |
| `tree_node` | parent written as null | goal unproved |
| `find_exact` | `>=` in the length check | goal unproved |
| `Words::key` | loop while `at` IS null | goal unproved (`get_at` of null) |
| `insert` | split when `common <= edge_len` | `omega`: goal does not follow (`first()` of an empty suffix) |
| `insert` | `size += 1` removed | goals unproved (invariant on return) |
| `insert` | null check of `inserted` removed | goals unproved |
| `unlink_word` | unlinks the null node | goals unproved |
| `absorb_only_child` | the merged node does not take the child's value | `grind` cannot show the block written is the merged one |
| `erase` | `size -= 2` | `omega`: goal does not follow (underflow), and `1` expected where `2` is |
| `erase` | the walk does not check that the key starts with the edge | goals unproved (the slice index) |
Weaker: the build fails because a written answer no longer fits the changed goal (a type mismatch at the fact the
proof relied on, or a goal that changed its name), which shows the proof depends on the line but not that no other
proof exists.
| Function | Mutation | Where it fails |
|---|---|---|
| `last_child`, `prev_sibling` | read the block at null | `Held` is of the argument, not null |
| `last_in_subtree` | return the null child | result is not the loop's node |
| `prev_word_node` | descend into a null sibling | goals renamed |
| `link_word` | link after the node itself | `CanLink` is for `prev`, not `node` |
| `new` | `size: 1` | `IsTree .. 1` expected `0` |
| `insert` | leaf not linked; leaf's parent is the root; split leaves the child's parent; split keeps the child's whole edge; new node put under the adopted byte; mark without the `is_none` check; inner loop without the length test | mismatches in `leafed` / `split_done` / `marked` hypotheses, or goals renamed |
| `words`, `Words::next` | null checks flipped or removed | goals renamed |
| `absorb_only_child` | grandchildren get the freed child as parent; `remove_at(node)` in place of the child | the loop lemma expects `node`; `Held` is of the child |
| `erase` | the leaf's byte read from the parent's edge; `remove_at(parent)` in place of the leaf | reads and `Held` are of `current` |

### Goal-level code mutations for the functions that had only the weaker kind (2026-12-19)
One mutation each, chosen to change what is read: the function follows a pointer in the branch where it is null,
or after the loop that may leave it null. Each build was REFUSED with "has goals that its tactic doesn't prove", and
the goal named is `get_at`'s `requires held` (some block is at that address) for the pointer in question, which no
proof here answers and which does not hold. Then restored; the build passes. Outputs: `results/mutations_goal_level/`.
| Function | Mutation | Goal left unproved | Other errors in that build |
|---|---|---|---|
| `last_child` | with no child, reads the block at null | `get_at-in-None-requires-clause-held`, `at = null_mut.result` | 1 (the result's answer no longer fits) |
| `last_in_subtree` | reads the null last child | `get_at-requires-clause-held`, `at = last_child-last.result` | 1 (term mismatch) |
| `prev_sibling` | with no sibling, reads the block at null | `get_at-in-None-requires-clause-held`, `at = null_mut.result` | 1 |
| `prev_word_node` | reads the block of a null parent | `get_at-_up-requires-clause-held`, `at = fields_of-value.value.parent` | none |
| `link_word` | reads the previous word's link with no null check | `get_at-_next-requires-clause-held`, `at = prev_word_node-prev.result` | none |
| `new` | reads the first word of the empty tree (null) | `get_at-_first-requires-clause-held`, `at = null_mut-2.result` | 1 (term mismatch) |
| `words` | reads the node after the loop with no null check | `get_at-_next-requires-clause-held`, `at = loop-node.node` | none |
| `Words::next` | reads the next node after the loop with no null check | `get_at-_next-requires-clause-held`, `at = loop-at.at` | none |
| `len` (not mutated before) | `self.size + 1` | `returns` (`result ≡ self.now.size`) and `overflow_add-result` | none |
| `get_prefix` (not mutated before) | `>=` in the length check | `in_bounds-key-2` : `seen.result < length args.key.now` | 1 (`grind_qf` finds no proof) |
| `free_all` | reads the block it has just freed | `get_at-_stale-requires-clause-held`, `at = in-Some.field-0` on `borrow-remove_at.new` | none |
| `free_all` | pushes the freed node again (double free) | none: refused by a term mismatch only (weaker) | 1 |
`insert` already has three of the stronger kind above. Not mutated: the layer-4 `words::` functions.

### Replay of the old erase bug
The C++ fixed in FlashRadixTree commit 2c4d480 had, in `_erase`, after
`parentNode->children.erase(currentNode->prefix[0])` (which frees the leaf):
`else if(currentNode->children.size() == 1 && !currentNode->isEndOfWord)`, a read of the freed node.

Replayed on 2026-12-19 in the port's `erase`, on a build that passed just before (`erase` proved, only `drop` still
in `pending.rt`). One line was added, a read of the leaf's block after `self.nodes.remove_at(current)`:
`let _stale = self.nodes.get_at(current).value.children.len();`. Then the build was run and the line removed; the
build passes again. Full outputs are in `results/replay_erase_bug/`; rows are in PROOF_TIMES.md.

**Result: refused, by a goal that is left unproved (not by a proof term that no longer fits).**

1. Read placed where the C++ read it, after the parent test (end of the `children == 0` block). The build has one
   error, and it is this:
   ```
   error: `impl-FlashRadixTree-V-2-erase` has goals that its tactic doesn't prove
      --> flash_radix_tree/src/lib.rt:345:5
       goal get_at-then-children-eq0-2-requires-clause-held, line 410 : ⟦(index : ℕ) × specs.linked.IsAt self.now index at⟧ where self = { now = if-not-eq.self-nodes; }, at = loop-current.current
       goal get_at-then-children-eq0-2-requires-clause-apart, line 410 : ⟦specs.apart.AreApart self.now⟧ where self = { now = if-not-eq.self-nodes; }
   found 1 error
   ```
   The first goal is `get_at`'s `requires held`: "some block of `self.nodes` is at the address `current`". Nothing
   in `proofs/` answers it, and it is false here. The second (`get_at`'s `requires apart`) is true but was not
   answered, since the line is not in the proved code.
2. Read placed straight after the `remove_at` (and the `prove!` claim). The same goal is unproved, now said of the
   blocks as `remove_at` left them:
   ```
   goal get_at-then-children-eq0-2-requires-clause-held, line 402 : ⟦(index : ℕ) × specs.linked.IsAt self.now index at⟧ where self = { now = borrow-remove_at.new; }, at = loop-current.current
   ```
   This build has two more errors, which are term mismatches and are NOT the evidence: the added read renumbers the
   later reads (`fields_of-value-7` becomes `-8`), so two written answers name facts that moved.

That the goal is false, and not merely unanswered: `removed_gone` in `proofs/Writes.antt` proves, with no axiom,
`AreApart ms → Removed ms ms' at r → Held ms' at → ⊥`: after `remove_at(at)` no block is at `at`, so `get_at(at)`'s
precondition cannot be met. What the proof does not say: it is about the port's `Blocks` (blocks found by address,
`remove_at` taking the block out of the list a contract sees), not about the C++ text; the C++ bug is the same read
in the same place.

### What is left in layer 5
Nothing. `pending.rt` and the `unproved` line are gone.

## Layer 6: functional contracts (ALL PROVED 2026-12-19: `new`, `clear`, `insert`, `erase`, `find_exact`, `get_prefix`, `words`, `Words::next`, `Words::key`, `len`, `is_empty`)

### `find_exact`: PROVED
```
ensures found {
    (es : specs.model.Entries V) → specs.tree.Represents self.now.root self.now.first_word self.now.nodes es
    → elim result [ Some it ↦ Some it.now | None ↦ None ] ≡ specs.model.lookup key.now es
}
```
In words: whatever sorted entries the tree represents, the result is the model's look-up of the key in them.
- `Represents root first ms es` = cleared (`root`, `first` null, no blocks, `es ≡ []`) ⊎ `Stands root first ms es`
  (the tree case, below). The contract is a statement about every `es` that the tree represents; that `new`,
  `insert`, `erase` and `clear` keep the tree representing SOME `es` is what the next milestones must prove. Until
  then the contract is true but is used by nobody.
- `Stands` has two facts beyond the list of words being the entries in order: the root has no value, and
  `AreSorted` (every node's map of children has increasing keys). std keeps the second of every map, but
  `BTreeMap::get` does not repeat it and `find_exact` calls nothing else, so it has to come from the tree's own
  invariant. `new`, `insert` and `erase` will have to give both.
- The idea of the proof: `up h n a` is the block `n` parent-steps above `a`. The loop keeps `IsSeeking`: for every
  `key` that fits the shape, "the word is `key current` then what remains, and every block whose key is the word
  is some steps below `current`". A step down keeps it because a map has one child per byte (`seek_child`). Each
  `return None` then has no block with the word's key and a value (`seek_none`, `seek_ends`, `empty_unheld`, or the
  edge is not a prefix), so no entry has it (`unlisted`, `lookup_miss`); the hit is the block with that key, which
  is an entry (`listed`, `lookup_hit`). No one-to-one lemma on keys was needed.
- The loop's first invariant part is `(current null × root null) ⊎ Found current`: the `while` test rules the first
  out in the body, and after the loop only the first is left, where a tree that `Stands` has a root, so the tree is
  cleared and `es ≡ []`. That last goal (`returns-clause-found`, the `None` after the loop) has no written answer;
  the default tactic proves it.
- Files: `specs/Model.antt`, `specs/Tree.antt` (`Stands`, `Represents`, `AreSorted`, `parent_at`, `up`,
  `IsSeeking`), `proofs/Model.antt`, `proofs/Find.antt`, answers in `tools/tree_answers/find_answers.py`.
- No executable change for this contract (the `while` loop came with the cleared-tree change).

Negatives and code mutations (2026-12-19; `tools/mutations/neg7.py`, outputs in `results/mutations_find/`; each
restored, then BUILD OK):
| Change | Result | Refused by |
|---|---|---|
| NEGATIVE: a cleared tree may stand for any entries (`es ≡ []` dropped) | REFUSED | goal `returns-clause-found` (the `None` after the loop) unproved, and patterns that no longer fit |
| NEGATIVE: contract says `≡ None` always | REFUSED | the hit's answer: `grind` fails; misses: type errors |
| NEGATIVE: contract says `≡ lookup [] es` | REFUSED | type errors in the answers, `grind` fails on the hit |
| NEGATIVE: `Stands` with `Ascending es` replaced by a trivial fact | REFUSED, weak | `expected type Ascending es` where `lookup_hit` uses it |
| NEGATIVE: `Stands` with `AreSorted` replaced by a trivial fact | REFUSED, weak | `expected type AreSorted ..` at the four uses |
| NEGATIVE: `Stands` with `Threaded` replaced by a trivial fact | REFUSED, weak | `expected type Threaded ..` where `listed` uses it |
| NEGATIVE: `Stands` without "the root has no value" | REFUSED, weak | patterns no longer fit |
| CODE: returns the value without `remaining == edge` | REFUSED | goal `returns-then-is_some-clause-found` unproved (the contract itself), plus renamed fields |
| CODE: `key.len() <= 1` in place of `key.is_empty()` | REFUSED | goal `returns-then-len-le1-clause-found` unproved (the contract itself) |
| CODE: no `starts_with` check | REFUSED, weak | names changed |
| CODE: `key_prefix = key[0]` in place of `key[seen]` | REFUSED, weak | names changed |
"weak" as before: every goal here has a written answer, so the change shows as an answer that no longer fits.

### `insert`, `new`, `clear`: PROVED (2026-12-19)
With these, the chain from construction is whole for `insert`: `new` represents `[]`, `clear` leaves `[]`, each
`insert` takes `es` to `added key value es`, and `find_exact` reads `lookup key es`.
```
new:    ensures empty { Represents result.root result.first_word result.nodes [] }
clear:  ensures empty { Represents self.new.root self.new.first_word self.new.nodes [] }
insert: ensures put  { (es) → Represents old es → Represents new (specs.model.added key.now value es) }
        ensures told { (es) → Represents old es → result ≡ specs.model.adds key.now es }
insert_rooted: the same two, with `Stands` in place of `Represents` (it requires a root).
link_word: ensures placed { (root) (es) (word) (v) → Awaits root first_word.old nodes.old node es word v
                            → Stands root first_word.new nodes.new (specs.model.put word v es) }
```
`added key v es` is `put` unless the key is empty; `put` keeps the OLD value of a key that is there (C++ `insert`).
`adds key es` = the key is not empty and `es` lacks it. Relational, with no second ghost field: every statement is
"for every `es` that the tree stood for".

How it is proved, bottom-up (no axioms, no `unproved`, no executable change):
1. Order of keys (`proofs/Order.antt`): list lemmas about `text_cmp` (`joined`, `parted`, `before_longer`,
   `less_kept`, `outside`, `starts_or_not`, `not_before_start`), sorted-map lemmas (`last_greatest`, `below_all`,
   `greatest_before`, `none_before`), and `below_block`: a block whose key starts with `a`'s key is at or below `a`.
2. Stronger contracts of the helpers, each "for every `key` that fits the shape, with sorted maps":
   `last_child ensures greatest` (`IsGreatest`: the child under the greatest byte), `prev_sibling ensures greatest`
   (`IsGreatestBefore`), `last_in_subtree ensures last` (`IsLastOf`: no block at or below the node has a key after
   the result's; loop invariant `IsLastSoFar`), `prev_word_node ensures before` (`IsJustBefore`: the result is
   before the node and no word before the node is after the result; null means no word is before it; loop invariant
   `NoneBefore`). The old clauses stay under the names `child`, `sibling`, `below`, `word`.
3. `link_word ensures placed` (`proofs/Place.antt`): `Awaits` is a tree that stands for `es` but for one word node
   that the list lacks, whose key `es` lacks. `put_at` shows that inserting between the entries before and after the
   word is `put`; `placed` joins it to `prev_word_node`'s `before` and `link_after`'s `linked`.
4. `insert_rooted` (`proofs/Put.antt`, answers in `tools/tree_answers/put_answers.py` and `insert_answers.py`):
   the outer loop's invariant gains `IsPutting`: for every `es` that the tree stood for at entry, either the value
   is not taken, the tree still stands for `es`, the word is `key current ++ remaining` and every block with the
   word's key is at or below `current` (`Seeks`), and if nothing remains then nothing was inserted and the key is
   empty or `es` has it; or a node was inserted, nothing remains, and the tree stands for `put word v es`, which
   `es` lacked. The inner loop's invariant gains `common ≤ length edge` and
   `take common remaining ≡ take common edge`. `seeks_child` moves `Seeks` down an edge; `mark_put`, `leaf_put` and
   `split_put` give `Awaits` after each of the three writes (the split, when the key goes on below the new node,
   gives `Seeks` at the new node instead). `ended_out` and `ended_in` turn `IsPutting` into the two `ensures` at the
   two returns (`added_same`, `added_new`, `put_same` in Place.antt).
5. `insert`: if the tree was cleared, `es` is `[]` and the new root stands for `[]` (`stands_new`); then
   `insert_rooted`'s contract.
Proof annotations added to the code (ghost, never run; logged under "Code changes the proofs need"): three `prove!`
claims in `insert_rooted`, one before each `link_word` path: `IsSplitPut` after the split, `IsAwaited` after the
marking of an interior node and after the new leaf. They carry "for every `es` at entry" to `link_word`'s `placed`.

Per-function state (layer 6): `new` PROVED, `clear` PROVED, `insert` PROVED, `insert_rooted` PROVED, `link_word`
PROVED, `prev_word_node`, `last_in_subtree`, `prev_sibling`, `last_child` PROVED (stronger contracts), `find_exact`
PROVED, `erase` PROVED, `absorb_only_child` PROVED (see the next section), `words`, `Words::next`, `Words::key`,
`len`, `is_empty`, `get_prefix` PROVED (see "Iteration, `len`, `is_empty`, `get_prefix`"). Nothing is left to do.

Negatives and code mutations (`tools/mutations/neg8.py`; outputs in `results/mutations_insert/`; rows in
PROOF_TIMES.md). Each was REFUSED, then the file was restored and the crate rebuilt OK.
| Change | Result | Where it was refused |
|---|---|---|
| CONTRACT: `insert` `result ≡ true` | REFUSED | `insert`'s `told` answer: has `≡ adds key es` |
| CONTRACT: `insert` leaves `es` as it was | REFUSED | `insert`'s `put` answer |
| CONTRACT: `insert_rooted` gives `put` (not `added`) | REFUSED | both of its return answers |
| CONTRACT: `insert_rooted` `result ≡ false` | REFUSED, goal | goal `returns-clause-told` (`true ≡ false`) |
| CONTRACT: `link_word` leaves `es` as it was | REFUSED | `placed` answer, and `insert_rooted`'s loop answer |
| MODEL: `adds` without the empty-key test | REFUSED | Place.antt, `added_same` (`false` wanted) |
| MODEL: `added` stores the empty key | REFUSED | Place.antt, `added_same` |
| SPEC: `IsGreatest` with `k' ≤ k` (least child) | REFUSED | Order.antt, `last_child_greatest` |
| SPEC: `IsGreatestBefore` with `k0 ≤ k'` | REFUSED | Order.antt, `sibling_greatest` |
| SPEC: `IsLastOf` with `≢ Less` (first node) | REFUSED | Order.antt, `last_of` and a lemma that uses it |
| SPEC: `IsJustBefore` with strict `Less` | REFUSED | Order.antt, the lemmas for `prev_word_node` |
| INVARIANT: inner loop without the equal starts | REFUSED | three `grind` calls that read it |
| CODE `insert`: `!self.insert_rooted(..)` | REFUSED | `told`: `not result` against `result` |
| CODE `insert_rooted`: `return true` when nothing was inserted | REFUSED | `returns-then-is_null-clause-told` answer |
| CODE `insert_rooted`: `false` at the end, after an insert | REFUSED | `returns-clause-told` answer |
| CODE `insert_rooted`: inner loop compares with `edge[0]` | REFUSED | `loop-common-preserved`, and the split's two claims |
| CODE `insert_rooted`: `if true` in place of `value.is_none()` (overwrite) | REFUSED, goal | goals `prove-then`, `prove-then-2`, `get_mut_at` |
| CODE `insert_rooted`: leaf's edge is the whole key | REFUSED | answers of `prove-in-None` and `prove-in-None-2` |
| CODE `insert_rooted`: leaf not linked | REFUSED | loop answer (no `link_word` fact) |
| CODE `link_word`: always links at the front | REFUSED | `linked` and `placed` answers (`null` against `prev`) |
| CODE `prev_word_node`: `if false` for the sibling test | REFUSED, weak | names changed |
| CODE `prev_word_node`: returns the sibling itself | REFUSED, weak | names changed |
| CODE `last_in_subtree`: `if true` (returns the node) | REFUSED, weak | names changed (no loop left) |
| CODE `prev_sibling`: `range(..=key)` | REFUSED | `Less` wanted of the range's bound (2 errors) |
| CODE `last_child`: `first_key_value()` | REFUSED, weak | names changed |
| CODE `new`: `first_word: root` | REFUSED, weak | names changed |
| CODE `clear`: `first_word` not cleared | REFUSED, goal | goals `invariant_of-self`, `returns-clause-cleared`, `returns-clause-empty` |
"weak" as before: the change renames the facts that a written answer reads, so the answer no longer fits; it does
not show which goal would fail. "goal": the build listed the goal itself as unproved.

### `erase`: PROVED (2026-12-19)
```
erase: ensures gone { (es) → Represents old es → Represents new (specs.model.without key.now es) }
       ensures told { (es) → Represents old es → result ≡ specs.model.has key.now es }
absorb_only_child: ensures same { (root) (size) (es) → IsLone root first_word.old size nodes.old node
                                  → Stands root first_word.old nodes.old es → Stands root first_word.new nodes.new es }
```
`without key es` takes out the entry with that key, if there is one. `unlink_word` needs no new contract: its
`unlinked` (the list without the node at `i`) is what the proof uses.

How it is proved (no axioms, no `unproved`, no executable change):
1. Model (`proofs/Model.antt`): `without_lacks` (a key that is not there: nothing changes), `without_at` (the key of
   the entry at `i` of a sorted list: the list without that entry), `ascending_without`.
2. The walk (`proofs/Out.antt`): the loop's invariant gains `IsSought`: for every `es` that the tree stands for,
   `Seeks` at `current` with what is left of the key (the same `Seeks` as `insert`'s walk; `seeks_child` makes the
   step). Each `return false` shows `Lacks key es`: `lacks_empty` (the empty key: only the root has it, and the
   root has no value), `seeks_missed` (no child at the byte), `seeks_off` (the rest does not start with the edge),
   `seeks_unvalued` (the key ends at a node with no value). `erase_out` turns `Lacks` into the two `ensures`.
3. The word's node loses its place and its value: `unmark_out` gives `Stands .. (without key es)` and
   `has key es ≡ true`. The node is at some `i` of the list, `es[i]` is `(key, v)`, and the list and the entries both
   lose index `i`. `Stands` does not ask that a node without a value has two children, so it holds at once.
4. The leaf is freed: `leaf_out` keeps `Stands` for the same entries. Its shape is layer 5's (`IsPruned`), moved to
   the old keys by `rekey` (a block that was a block with the same parent and edge has the same key).
5. `absorb_only_child ensures same` (`absorbed_stands` in `proofs/Absorb.antt`): the merged node takes its child's
   key, and its place in the list if the child was a word, so the entries are the same. Layer 5's `absorbed` was
   split for this: `absorb_merged` gives the merged heap for any keys, and both `absorbed` and `absorbed_stands`
   call it (a change to proofs only).
Proof annotations added to the code (ghost, never run): two `prove!` claims in `erase`, `IsErased` after the node is
unmarked and again after the leaf is freed (the tree stands for the entries without the key, which they had).
Answers: `tools/tree_answers/out_answers.py` (runs right after `erase_answers.py`) and the end of
`absorb_answers.py`. The `told` goals of the two `return true` and the `gone` goal of the first need no written
answer: the claim `IsErased` gives them.

Negatives and code mutations (`tools/mutations/neg9.py`; outputs in `results/mutations_erase/`; rows in
PROOF_TIMES.md). Each was REFUSED, then the file was restored and the crate rebuilt OK.
| Change | Result | Where it was refused |
|---|---|---|
| CONTRACT: `erase` leaves `es` as it was | REFUSED, goal | goal `returns-then-children-gt1-clause-gone`, and 5 answers |
| CONTRACT: `erase` `result ≡ false` | REFUSED, goal | goals `returns-then-children-gt1-clause-told`, `returns-clause-told` (`true ≡ false`) |
| CONTRACT: `erase` `result ≡ true` | REFUSED | the four `return false` answers (`false ≡ true` wanted) |
| CONTRACT: `absorb_only_child` leaves `[]` | REFUSED, goal | goal `returns-in-None-clause-same`, and the `same` answer |
| MODEL: `without` takes nothing out | REFUSED | Model.antt, `without_at` |
| MODEL: `without` drops the entries after the key | REFUSED | Model.antt, `without_at` |
| SPEC: `IsErased` with `has word es ≡ false` | REFUSED, goal | the claim's answer, and both `told` goals |
| INVARIANT: loop without `IsSought` | REFUSED | 9 answers |
| CODE `erase`: `return true` when the node has no value | REFUSED | `returns-then-is_none-clause-told` answer (`true` wanted, `false` given) |
| CODE `erase`: `return true` when no child has the byte | REFUSED | `returns-in-None-clause-told` answer |
| CODE `erase`: `return false` after the erase (children > 1) | REFUSED, goal | goal `returns-then-children-gt1-clause-told` |
| CODE `erase`: `false` at the end | REFUSED, goal | goal `returns-clause-told` |
| CODE `erase`: tests the edge's length, not its bytes | REFUSED, goal | goals `returns-then-len-len-clause-gone`/`-told` (new names), and renamed facts |
| CODE `erase`: no test for the empty key | REFUSED, weak | names changed |
| CODE `erase`: `unlink_word` left out | REFUSED, weak | names changed |
| CODE `absorb_only_child`: the child's value dropped | REFUSED | `whole` and `same` answers |
| CODE `absorb_only_child`: `if false` for `take_place` | REFUSED, weak | names changed |
| CODE `absorb_only_child`: `merged.prefix = prefix` | REFUSED, weak | names changed |
| CODE `link_word`: `link_after(.., node, node)` | REFUSED | `link_after`'s `listed`, `linked`, `placed` answers (`args.node` against `prev`) |
| CODE `prev_word_node`: sibling before the PARENT's byte | REFUSED | 6 answers, the two `before` ones among them |
| CODE `prev_sibling`: `range(key..)` | REFUSED | `sibling` and `greatest` answers |

### Replays: wrong-neighbour mutants of `link_word` and `prev_word_node`, with the other answers adapted
A goal that has a written answer is never listed as "unproved": a mutant only makes the answer stop fitting. To see
the ordering goal itself fail, `tools/mutations/replay_order.py` applies the mutant, ADAPTS the written answers of
the other goals to it (in the generated `proofs/Tree.antt`, restored afterwards), and leaves the ordering goal with
no answer. Outputs: `results/replay_order/`; rows in PROOF_TIMES.md ("REPLAY").
| Mutant | Other goals | Left unproved |
|---|---|---|
| `link_word` always links at the front (`prev` = null) | all proved (memory safety, a well-formed list that has every word: layer 5 accepts this mutant) | `link_word` `returns-clause-placed`, and nothing else |
| the same, with the `placed` answer adapted too | all proved | one error in that answer: the `before` fact is about `prev_word_node`'s result, and null is what was linked after |
| `prev_word_node` stops climbing (`return null` where it went on to the parent) | all proved, `word` (null or a word) too | `prev_word_node` `returns-clause-before` (`IsJustBefore .. node null`), and nothing else |
| `prev_sibling` takes the FIRST sibling below the byte (`next()` for `next_back()`) | not fully adapted: the layer-5 `sibling` answer needs another lemma for `next`, so it is one mismatch | `prev_sibling` `returns-clause-greatest` |
So the list's order rests on `before` and `placed` alone: layer 5 cannot tell these mutants from the real code.

### Iteration, `len`, `is_empty`, `get_prefix`: PROVED (2026-12-19)
```
words:      ensures first   { (es) → Represents self es → IsAtEntry result.tree result.node result.last es 0 }
Words::next ensures step    { (es) (i) → IsAtEntry self.old es i
                              → (seen result ≡ value_at es i) × IsAtEntry self.new es (after es i) }
Words::key  ensures named   { (es) (i) → IsAtEntry self.now es (i + 1) → key_at es i ≡ Some result }
len:        ensures counted { (es) → Represents self es → result ≡ length es }
is_empty:   ensures counted { (es) → Represents self es → result ≡ eqb (length es) 0 }
get_prefix: ensures hit     { (es) → Represents self es → (v) → lookup key.now es ≡ Some v → seen result ≡ Some v }
            ensures stored  { (es) → Represents self es → (v) → seen result ≡ Some v → Holds es v }
```
(`seen result` is `elim result [ Some it ↦ Some it.now | None ↦ None ]`; `IsAtEntry` is written here without the
tree's three fields.) `len` and `is_empty` keep their layer-5 lines (`result ≡ size`, `eqb size 0`).
- `IsAtEntry root first ms node last es i` (`specs/Tree.antt`): the cursor's tree stands for `es` (it has every part
  of `Stands`, so `es` is in strictly increasing key order), `node` is the list's node at `i`, or null at the end,
  and `last` is the node at `i - 1`, or null at the start. A cleared tree: `es ≡ []`, both null, `i ≡ 0`.
- Model (`specs/Model.antt`): `value_at es i` and `key_at es i` are the value and key of `es[i]`, `none` past the end;
  `after es i` is `i + 1` if `es[i]` is there and `i` otherwise; `Holds es v`: some entry has the value `v`.
- So a walk from `words()` gives `es[0]`, `es[1]`, .. and then `None` for ever, and after each value `key()` gives
  that entry's key. Iteration is in key order because `es` is.

How it is proved (no axioms, no `unproved`, no executable change):
1. `words` and `next` (`proofs/Walk.antt`): `at_first` (the first word is the node at 0), `at_valued` (the node at
   `i` holds `es[i]`'s value), `at_next` (its `next` link is the node at `i + 1`), `at_end` (null: no entry at `i`).
   The loops that skip nodes with no value never run their body in a tree: the invariant (`IsFirstEntry`,
   `IsStepping`) says where the walk is, the node there has a value, and the body's test says it has none.
2. `key`: the first loop's invariant `IsClimbing` says that the key of `last` is the key of `at` and then the edges
   collected, joined last first (`joined_back`); `climb_step` is one step up. The root's edge is pushed too, so
   `Stands` had to say that THE ROOT'S EDGE IS EMPTY: `IsBare` (was: the root has no value) now says both. This
   was true all along but unstated; `stands_new`, `leaf_put`, `split_put`, `unmark_out`, `leaf_out`,
   `absorbed_stands` and `placed` were extended to carry it (proofs only). The second loop's invariant is
   `key ≡ joined_back (drop i edges)`.
3. `len`, `is_empty` (`proofs/Count.antt`): `counted`, by induction on the blocks: with distinct addresses in the
   blocks (`AreApart`) and in the list (`AreDistinct`), every list node a block with a value and every such block in
   the list, the list is as long as `count`. A block with a value takes its pointer out of the list
   (`less_one`); one without leaves the list as it is. `size_counted` joins the struct invariant
   (`size ≡ count (values ms)`) with `Stands` (`length es ≡ length order`), for a cleared tree too.
4. `get_prefix` (`proofs/Prefix.antt`): the loop's invariant gains `IsTracing`: IF some block has the word for its
   key, the word is `current`'s key and then `drop seen word`, that block is at or below `current`, and `current` is
   not null. `trace_step` is the step down (from `find_exact`'s `seek_child`, which already shows that the child's
   edge starts what is left). `trace_at`: the block is the child itself if the child has no children (`leaf_top`)
   or the word ends within its edge. `hit_block` gives the block of an entry that `lookup` found (`lookup_some`, new
   in `proofs/Model.antt`). Each `return None` contradicts `hit`; the returned value is the child's, which `listed`
   finds in `es` (`stored`).
Answers: `tools/tree_answers/walk_answers.py` (iteration, `len`, `is_empty`) and `prefix_answers.py` (`get_prefix`).
Seven answers moved there from `base.antt`, because their loop invariants gained a part. Invariants changed in
`proofs/Invariants.antt`: `words` `loop-node`, `next` `loop-at`, `key` `loop-at` and `loop-i`, `get_prefix`
`loop-current` (which also gained `get_elem? key seen ≡ Some key_prefix`, as `find_exact` has).
Code: contracts only (no `prove!` claim was needed). Checksums and fuzz were run after and match.

Negatives and code mutations (`tools/mutations/neg10.py`; outputs in `results/mutations_walk/`; rows in
PROOF_TIMES.md). Each was REFUSED, then the file was restored and the crate rebuilt OK. All these contract goals
have written answers, so a refusal is an error INSIDE the answer named (the goal that the changed code or contract
makes no longer fits the lemma that proved it), not a goal listed as unproved, except where a goal is named.
| Change | Result | Where it was refused |
|---|---|---|
| CONTRACT `words`: at index 1 | REFUSED | `words` `returns-clause-first` |
| CONTRACT `next`: `value_at es (i + 1)` | REFUSED | both `next` `step` answers |
| CONTRACT `next`: the index stays (`es i`) | REFUSED | both `next` `step` answers |
| CONTRACT `key`: `key_at es (i + 1)` | REFUSED | `key` `returns-clause-named` |
| CONTRACT `len`: `length es + 1` | REFUSED | `len` `returns-clause-counted` |
| CONTRACT `is_empty`: `eqb (length es) 1` | REFUSED | `is_empty` `returns-clause-counted` |
| CONTRACT `get_prefix`: `seen result ≡ lookup key es` (as `find_exact`) | REFUSED | all five `hit` answers |
| CONTRACT `get_prefix` `stored`: `lookup key es ≡ Some v` | REFUSED | `returns-then-len-remaining_size-clause-stored` |
| MODEL: `after` never moves | REFUSED | Walk.antt `ended`, `stepped` |
| SPEC: `joined_back` in the order collected | REFUSED | Walk.antt `joined_push`, `joined_drop` |
| SPEC: `IsBare` without the root's empty edge | REFUSED | Walk.antt `climb_step` (and `unmark_out`, `leaf_out`, which give it) |
| SPEC: `IsAtEntry` with `last` at `i`, not `i - 1` | REFUSED | Walk.antt `at_first`, `at_next`, `key_named` |
| CODE `words`: `let mut node = self.root` | REFUSED | `words` `loop-node-init` |
| CODE `next`: `self.last = self.node` left out | REFUSED | `next` `returns-clause-step`, `invariant_of-self` |
| CODE `next`: `node.links.previous` | REFUSED | `next` `loop-at-init` |
| CODE `key`: `let mut at = self.node` | REFUSED | `key` `loop-at-init` |
| CODE `key`: joins the edges leaf first (`i` from 0 up) | REFUSED, goal | goal `loop-i-init` unproved; `loop-i-preserved`, `returns-clause-named` |
| CODE `len`: `self.size + 1` | REFUSED, goal | goals `returns`, `overflow_add-result` unproved; `returns-clause-counted` |
| CODE `is_empty`: `self.size == 1` | REFUSED, goal | goal `returns` unproved; `returns-clause-counted` |
| CODE `get_prefix`: `prefix.len() <= remaining_size` | REFUSED | `hit` at the value's return and at `else-len-seen` (names unchanged) |
| CODE `get_prefix`: `return None` where it found the word | REFUSED | `returns-then-len-remaining_size` `hit` and `stored` |
| CODE `get_prefix`: `seen += 1` | REFUSED, goal | goal `in_bounds-key-2` unproved; `loop-current-preserved` |

### What layer 6 does NOT say (limits)
- `get_prefix` is weak on purpose: for a key that no entry has, it may give `None` or any entry's value (see the C++
  run below). `hit` and `stored` are all that is true of the code.
- The contracts are relational: "for every `es` that the tree represents". A caller carries `Represents` from `new`
  through each call. That a tree represents ONE list only is not stated or proved (it is not needed for the above).
- `Words::key` is specified after a `next` that gave a value (`i + 1`). At the start, where `last` is null, the code
  gives the empty key; no contract says so.
- `Words` borrows the tree, so the tree cannot change during a walk; the contracts are about one unchanged tree.
- The destructor: `clear` is proved to leave no block and to represent `[]`; `drop` is `self.clear()` and cannot
  repeat an `ensures` of its own (see "The destructor and `clear`").
- Mutation evidence: where the table says only "REFUSED", the goal has a written answer and the refusal is a
  mismatch inside it. The replays (previous section) show the ordering goals themselves unproved for `link_word`,
  `prev_word_node` and `prev_sibling`; no such replay was made for iteration, `len` or `get_prefix`.

### The abstract model (`flash_radix_tree/specs/Model.antt`; used by `find_exact`, `insert`, `new`, `clear`)
A caller sees a tree as `Entries V = List (List ℕ × V)`: its entries, keys in strictly increasing bytewise order.
Plain functions on lists, with `text_cmp` (core's lexicographic order on byte lists) as the order:
- `lookup key es : Option V`; `has key es`;
- `put key value es`: the entry goes where its key belongs; if the key is there the OLD value stays (C++ `insert`);
  `added key value es`: `put`, but the empty key is never stored; `adds key es`: whether `insert` adds (the key is
  not empty and `es` lacks it); `Lacks key es`: `lookup key es ≡ none`;
- `without key es` (`erase`);
- `Ascending es`: each key is `Less` than every later one.

### The representation relation (`specs/Tree.antt`)
`Represents root first ms es` = the tree is cleared and `es ≡ []`, or `Stands root first ms es`: for some ghost
`key` and `order`:
`IsShape (heap ms) root key` × `key root.address ≡ []` × `WordList ms first order` × `Threaded (heap ms) order 0`
× `Listed (heap ms) key order es` × `Ascending es`, where `Listed` says `es` has the length of `order` and its
`j`th entry is `(key p.address, v)` for the `j`th word node `p` and its value `v`. In words: the entries are the
list of words read off in list order, each with its node's whole key, and they are sorted. Iteration follows the
list, so "iteration is in key order" is `Ascending es` plus a cursor contract on `Words`.

### Contracts planned (relational: no `impl Model`, so no function from blocks to entries is needed)
Each is "for every `es` that the tree represents". Checked on 2026-12-19 that Rattle accepts this form: with the
`new` and `find_exact` lines below added, the build listed exactly their goals as unproved (then restored).
- `new`: `Represents result.root result.first_word result.nodes []`.
- `find_exact`: `Represents .. es → seen result ≡ lookup key.now es`.
- `insert`: `Represents old es → Represents new (added key.now value es)`, and `result ≡ adds key.now es`. (PROVED)
- `erase`: `Represents old es → Represents new (without key.now es)`, and `result ≡ has key.now es`. (PROVED)
- `len`: `result ≡ length es`. `is_empty`: `eqb (length es) 0`. (PROVED)
- `words`, `Words::next`: the cursor is at an index `j` of `es`; `next` gives `es[j]`'s value and moves to `j + 1`,
  and `None` at the end. `Words::key`: the key of the entry given last. (PROVED)
- `get_prefix`: only a hit (`lookup key.now es ≡ Some v → seen result ≡ Some v`) and that any result is some
  entry's value. The C++ `_findPrefix` trusts the edges' other bytes, so for a key that is not stored it may give
  another entry; a stronger contract would be false. (PROVED)

### What the C++ prefix mode returns for keys that were never inserted (run 2026-12-19)
`results/get_prefix_demo/prefix_demo.cpp` includes `FlashRadixTree.hpp` unchanged (g++ -std=c++20 -O1, run on the
compact cores; output in `results/get_prefix_demo/output.txt`). `get` in `MatchMode::Prefix`:
- tree `{"hello"->1}`: `get("help")`, `get("h")`, `get("hxyzw")` and `get("hello world")` all return 1;
  `get("world")` is not found. (`MatchMode::Exact` finds only `"hello"`.)
- tree `{"hello"->1, "help"->2}`: `get("hexp")` = 2, `get("hxxlo")` = 1, `get("helpful")` = 2, `get("hel")` not found.
Why: `_findPrefix` picks a child by the first byte of its edge and never compares the edge's other bytes, and it
takes a word node with no children as the answer whatever is left of the key. So "the stored key is a prefix of the
lookup key" holds for some answers (`"hello world"`, `"helpful"`) and not for others (`"help"` and `"h"` on
`{"hello"}`, `"hexp"`, `"hxxlo"`). The port's `get_prefix` has the same steps, which is why its contract can only
promise a hit for a stored key. Whether this is the intended prefix semantics is Matt's call.

### What the invariant must gain, and the lemmas this needs
`IsTree` does not say these, and every writer (`new`, `insert`'s three paths, `erase`'s paths, `absorb_only_child`)
must be shown to keep them:
1. `key root.address ≡ []`, and the root has no value (else `erase(b"")`, which returns false, would differ from
   `without []`).
2. Sorted: for `i < j`, `text_cmp (key order[i]) (key order[j]) ≡ Less`.
Lemmas, bottom-up:
- keys are one-to-one on blocks (shape, non-empty edges, a map's keys unique): so a key names at most one node;
- descent: a node whose key is `key n ++ r`, `r` non-empty, is at or below `n`'s child under `r[0]`, whose edge is a
  prefix of `r`. With the first, `find_exact`'s misses and hit follow, and `lookup` on a sorted `es` is "the node
  with that key has that value";
- order: `last_in_subtree` gives the greatest key at or below a node, `prev_sibling` the greatest lower byte,
  so `prev_word_node` gives the greatest word below the node in key order (today's `IsWordBefore` says only that it
  is a word or null). Then `words::link_after` puts the node where `put` puts the entry;
- `erase`: `unlink` removes one entry of a sorted list; `absorb_only_child` gives the node its child's key and
  list place, so `es` does not change.

### Decisions (taken unless told otherwise)
- Relational contracts through `Represents`, not `impl Model`: the entries are not a function of the fields that
  can be written without fuel (keys are not stored; they follow parent links).
- NO second ghost field (changed 2026-12-19, approved): `FlashRadixTree` keeps the one ghost field `shaped`. The
  layer-6 facts (the root's key is empty and it has no value, sorted child maps, the entries listed in order) are
  inside `Stands`/`Represents`, which each contract takes as a hypothesis "for every `es`" and gives back. So a
  caller carries `Represents` from `new` through each call; the struct invariant is not needed for it.
- `get_prefix` gets the weak contract above.

## Layers 4-6: how the tree crate is staged
- `flash_radix_tree/BUILD.bazel` has neither `proved = False` nor `unproved`: every build proves the whole crate.
- `proofs/Tree.antt` is GENERATED: `python3 tools/gen_tree_answers.py` writes it from `tools/tree_answers/`
  (`base.antt`: the hand-written answers for the helpers, `new` and the read-only functions; `*_answers.py`: the
  answers for `insert_rooted`, `absorb_only_child`, `erase`, `free_all` and the cleared tree, as templates, since
  they share long preambles; `find_answers.py` has `find_exact`'s). `--check` compares without writing; it reports the file up to date.
- The previous attempt's unchecked contracts were removed from the functions in `pending.rt` (they were written for
  the old node record). They are kept in `results/previous_attempt_specs/`.

## Code changes the proofs need
- `blocks/` (layer 1): `retype` -> `core::operations::transmute` at two places, `intrinsics::load/store` ->
  `core::operations::load/store`. Same machine code intent (a no-op retyping); forced by std's private intrinsics.
  See "Layer 1", item 4.
- `flash_radix_tree/` (layer 2): node layout `Node<Links, TreeNode<V>>`; `Blocks` calls go to `//blocks`
  (`insert(0, ..)`, `get_at`, `get_mut_at`, `remove_at`). Same operations in the same order. See "Layer 2".

- `edge/` (layer 3): `Edge` is a crate of its own, same code.
- Layer 5, read-only functions: `is_empty`, `last_child`, `last_in_subtree`, `prev_sibling`, `prev_word_node`,
  `find_exact`, `get_prefix`, `words`, `Words::next`, `Words::key` moved from `src/pending.rt` to `src/lib.rt` with
  their bodies unchanged; only `requires`/`ensures` lines and the two ghost invariant fields were added. No
  executable change.
- `flash_radix_tree/src/words.rt` (layer 4): the writes to `next`/`prev` links moved out of the methods `link_word`,
  `unlink_word` and `absorb_only_child` into the `#[inline]` functions `words::link_after`, `words::unlink` and
  `words::take_place`, which take `&mut self.nodes` and `&mut self.first_word` in place of `&mut self`. Same reads
  and writes in the same order. Reason: a struct's invariant is asked whenever the struct is used whole (a `&mut self`
  call), and the list is not a list between the writes; a function that takes the two fields can state what it
  needs. `link_word` is now `let prev = self.prev_word_node(node); words::link_after(.., node, prev)`.
  Checksums and fuzz pass after the change.
- `prove!` claims in `words.rt`: ghost statements, never run.
- Layer 5, helpers as free functions: `last_child`, `last_in_subtree`, `prev_sibling`, `prev_word_node` take
  `nodes: &Blocks<..>` and `link_word` takes `nodes` and `first_word`, in place of `&self` / `&mut self`. Same
  operations in the same order. Reason: `insert` calls `link_word` while the struct's invariant does not hold (the
  new word is not yet in the list), and a `&mut self` call asks for the invariant. Approved by the coordinator.
- Layer 5, `nodes.apart()` calls: one in `new` and two in `insert` after each `nodes.insert(0, ..)`, and one in
  `insert` before `self.size += 1`. `apart` is an empty `#[inline]` function (does nothing when run). Reason: it
  gives the proof that the new block's address is not null and differs from the others, and at the end that all
  blocks are below 2^64, which bounds the count.
- Layer 5, `tree_node` gained `ensures { result.value ≡ specs.tree.fresh value prefix parent }` (contract only).
- Layer 5, three `prove!` claims in `insert` (`IsSplit`, `IsGrown` twice): ghost statements, never run.
- Layer 5, `insert` moved from `src/pending.rt` to `src/lib.rt`; apart from the lines above its body is unchanged.
  Checksums and fuzz pass after these changes (2026-12-19).
- Layer 5, `unlink_word` and `absorb_only_child` are free functions that take `nodes` and `first_word` in place of
  `&mut self` (same reason as `link_word`: `erase` calls them while the struct's invariant does not hold). Same
  operations in the same order; `erase` calls `unlink_word(&mut self.nodes, &mut self.first_word, current)` and
  `absorb_only_child(&mut self.nodes, &mut self.first_word, ..)`. They gained `requires`/`ensures` lines.
- Layer 5, two `prove!` claims in `erase` (`IsUnmarked`, `IsPruned`): ghost statements, never run.
- Layer 6 (insert, 2026-12-19): three more `prove!` claims in `insert_rooted` (`IsSplitPut` after the split's
  writes, `IsAwaited` after the interior node is marked and after the new leaf), each next to the layer-5 claim at
  the same place: ghost statements, never run. New `ensures` lines on `new`, `clear`, `insert`, `insert_rooted`,
  `link_word`, `last_child`, `last_in_subtree`, `prev_sibling`, `prev_word_node` (contracts only). No executable
  line changed. Checksums (`-m 1`, `-m 17`, first and sorted) and the three fuzz passes were run after it and match.
- Layer 6 (erase, 2026-12-19): two `prove!` claims in `erase` (`IsErased`, after the layer-5 claims `IsUnmarked` and
  `IsPruned`): ghost statements, never run. New `ensures` lines on `erase` (`gone`, `told`) and on
  `absorb_only_child` (`same`). No executable line changed. Checksums and fuzz were run after it and match.
- Layer 6 (iteration, `len`, `is_empty`, `get_prefix`, 2026-12-19): new `ensures` lines only: `words` (`first`),
  `Words::next` (`step`), `Words::key` (`named`), `len` and `is_empty` (`counted`), `get_prefix` (`hit`, `stored`).
  No `prove!` claim and no executable line changed. Checksums and fuzz were run after it and match.
- Layer 5, `erase`, `unlink_word`, `absorb_only_child` moved from `src/pending.rt` to `src/lib.rt`; apart from the
  lines above their bodies are unchanged. No `apart()` call was needed in them.
  Checksums and fuzz pass after these changes (2026-12-19).
- Layer 5, `drop`: its loop moved, unchanged, into the `#[inline]` free function
  `free_all(nodes, root)`, and `drop` is `free_all(&mut self.nodes, self.root)`. Same operations in the same
  order. Reason: the loop can then be proved (it needs `IsTree` on entry and promises nothing), apart from the
  destructor's false goal. Approved (2026-12-19).
  Checksums and fuzz pass after the change (2026-12-19).
- The cleared tree (2026-12-19), to match the C++ (see "The destructor and `clear`"). These DO change what runs, and
  each is what the C++ has:
  - `clear()` added (hpp:605-611); `drop` is `self.clear()` (hpp:421-423) and lives in `lib.rt`; `pending.rt` gone.
  - `insert`: `if self.root.is_null() { make a root, as new does }` first (hpp:623-626). The rest of `_insert` is the
    `#[inline]` method `insert_rooted(&mut self, key, value)` with `requires rooted { self.old.root.address ≢ 0 }`,
    its body unchanged, called as `self.insert_rooted(key, value)`. Same operations in the same order. Reason for
    the split: the body's hundred-odd answers name the tree's root and blocks as the values at entry, and a root
    assigned in the same function would rename them all.
  - `erase`: `if key.is_empty() || self.root.is_null() { return false; }` (hpp:908).
  - `find_exact`, `get_prefix`: `loop { .. }` became `while !current.is_null() { .. } None` (hpp:785, 831, 864).
  - `free_all` gained `ensures freed { nodes.new ≡ [] }`, `clear` `ensures cleared { IsCleared .. }` (contracts).
  - `fuzz/src/main.rs` gained `run_clear` (100 seeds x 400 ops: `clear` at random points, then every member on the
    cleared tree, then inserts again; half the trees are dropped cleared). The other two passes are unchanged.
  Checksums (all four, `-m 1` and `-m 17`) and fuzz pass after the change: `fuzz tree ok 120000 ops`,
  `fuzz clear ok 40000 ops`, `fuzz walk ok 120000 ops`.

Only in `flash_radix_tree_walk_mem/` (the walk crate with contracts and ghost invariants stripped, memory safety only):
- `insert_below` and `erase_below` gained `requires { 0 < length key.now }` (contract only, no executable change).
- `FlashRadixTree::{insert,erase}`: `self.size += 1` / `-= 1` became `saturating_add(1)` / `saturating_sub(1)`. Reason: the
  unchecked `+`/`-` create overflow goals, and no invariant of `size` can discharge them without the functional proof
  (size <= entries length, and entries length < 2^64, which needs a memory-bound argument). Behaviour is identical for any
  reachable size. Revert if the functional stage proves `size = length entries` and a length bound.
- Loop invariants in `flash_radix_tree_walk_mem/proofs/Invariants.antt`: `common <= len key, common <= len edge` (insert_below),
  `seen < len key` (find_exact, get_prefix).

## Checks
- `-m 1 -r 10 -c 10`: first: find 5731570 / iterate 9137482432728104422; sorted: find 19019150 / iterate
  415421632364992848, all four impls.
- `-m 3` and `-m 17` (keys > 15 bytes use the Edge heap path) match the C++ (`-r 2 -c 3`): first 1146314 / 9137482432728104422,
  sorted 3803830 / 415421632364992848.
- Fuzz: `fuzz tree ok 120000 ops`, `fuzz clear ok 40000 ops`, `fuzz walk ok 120000 ops` (fuzz keys are at most 7 bytes: the heap Edge path is
  covered by bench -m 17 checksums only).
