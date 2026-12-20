# Iteration (`words`, `Words::next`, `Words::key`), `len`, `is_empty` and `get_prefix` against the entries (layer 6):
# contract, model and spec negatives, and code mutations. Each must be refused.
import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'; T='flash_radix_tree/specs/Tree.antt'; M='flash_radix_tree/specs/Model.antt'
c='flash_radix_tree'; sv=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','results','mutations_walk')
SEEN="elim result [ Some it ↦ Some it.now | None ↦ None ]"
N=[
("NEGATIVE words begins at the second entry", L, "                result.last es 0\n", "                result.last es 1\n"),
("NEGATIVE next gives the value of the entry after", L, "≡ specs.model.value_at es i)\n", "≡ specs.model.value_at es (i + 1))\n"),
("NEGATIVE next does not move", L, "self.new.node self.new.last es (specs.model.after es i)\n", "self.new.node self.new.last es i\n"),
("NEGATIVE key names the entry that next gives next", L, "            → specs.model.key_at es i ≡ Some result\n", "            → specs.model.key_at es (i + 1) ≡ Some result\n"),
("NEGATIVE len is one more than the entries", L, "            → result ≡ length es\n", "            → result ≡ length es + 1\n"),
("NEGATIVE is_empty says that one entry is none", L, "            → result ≡ eqb (length es) 0\n", "            → result ≡ eqb (length es) 1\n"),
("NEGATIVE get_prefix is an exact lookup (find_exact's contract)", L, f"            → (v : V) → specs.model.lookup key.now es ≡ Some v\n            → {SEEN} ≡ Some v\n", f"            → {SEEN} ≡ specs.model.lookup key.now es\n"),
("NEGATIVE get_prefix gives only the key's own value", L, "            → specs.model.Holds es v\n", "            → specs.model.lookup key.now es ≡ Some v\n"),
("NEGATIVE after never moves", M, "  after es i = elim (get_elem? es i) [ none ↦ i | some _ ↦ suc i ]", "  after es i = elim (get_elem? es i) [ none ↦ i | some _ ↦ i ]"),
("NEGATIVE joined_back joins the edges in the order collected", T, "joined_back (x ∷ rest) = joined_back rest ++ x.now", "joined_back (x ∷ rest) = x.now ++ joined_back rest"),
("NEGATIVE IsBare without the root's empty edge", T, "(re.value.value ≡ none) × (re.value.prefix ≡ [])", "(re.value.value ≡ none) × (re.value.value ≡ none)"),
("NEGATIVE IsAtEntry with last at the same index as node", T, "PointsTo node (get_elem? order i) × PointsTo last (before order i))", "PointsTo node (get_elem? order i) × PointsTo last (get_elem? order i))"),
("words: begins at the root, not the first word", L, "        let mut node = self.first_word;\n", "        let mut node = self.root;\n"),
("next: does not record the node it gave", L, "        self.last = self.node;\n        let mut at = node.links.next;", "        let mut at = node.links.next;"),
("next: steps back, not forward", L, "        self.last = self.node;\n        let mut at = node.links.next;", "        self.last = self.node;\n        let mut at = node.links.previous;"),
("key: the key of the node next will give, not of the one it gave", L, "        let mut at = self.last;\n", "        let mut at = self.node;\n"),
("key: joins the edges leaf first", L, "        let mut i = edges.len();\n        while i > 0 {\n            i -= 1;\n            key.extend_from_copies(edges[i]);\n        }", "        let mut i = 0;\n        while i < edges.len() {\n            key.extend_from_copies(edges[i]);\n            i += 1;\n        }"),
("len: one too many", L, "        self.size\n", "        self.size + 1\n"),
("is_empty: true of one entry", L, "        self.size == 0\n", "        self.size == 1\n"),
("get_prefix: takes a word whose edge is shorter than the rest of the key", L, "node.prefix.len() == remaining_size) {", "node.prefix.len() <= remaining_size) {"),
("get_prefix: gives nothing where it found the word", L, "                // No children below, or an edge as long as the rest of the key: this is the one.\n                return node.value.as_ref();", "                return None;"),
("get_prefix: steps one byte, not the edge's length", L, "                seen += node.prefix.len();\n", "                seen += 1;\n"),
]
only=sys.argv[1:]
for n,f,o,w in N:
    if only and not any(x in n for x in only): continue
    mut(n,f,o,w,crate=c,save=sv)
