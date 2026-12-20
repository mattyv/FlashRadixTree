# insert's functional contract (with link_word and the helpers under it, new and clear): contract negatives and code
# mutations. Each must be refused.
import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'; T='flash_radix_tree/specs/Tree.antt'; M='flash_radix_tree/specs/Model.antt'
c='flash_radix_tree'; sv=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','results','mutations_insert')
REP="            → specs.tree.Represents self.old.root self.old.first_word self.old.nodes es\n"
STA="            (es : specs.model.Entries V) → specs.tree.Stands self.old.root self.old.first_word self.old.nodes es\n"
N=[
("NEGATIVE insert always says it added", L, REP+"            → result ≡ specs.model.adds key.now es\n", REP+"            → result ≡ true\n"),
("NEGATIVE insert leaves the entries as they were", L, "                (specs.model.added key.now value es)\n", "                es\n"),
("NEGATIVE insert_rooted puts the value even if the key is there or empty", L, "self.new.nodes (specs.model.added key.now value es)\n", "self.new.nodes (specs.model.put key.now value es)\n"),
("NEGATIVE insert_rooted never says it added", L, STA+"            → result ≡ specs.model.adds key.now es\n", STA+"            → result ≡ false\n"),
("NEGATIVE link_word leaves the entries as they were", L, "        → specs.tree.Stands root first_word.new nodes.new (specs.model.put word v es)\n", "        → specs.tree.Stands root first_word.new nodes.new es\n"),
("NEGATIVE adds: the empty key counts as added", M, "  adds key entries = cond (is_empty key) false (cond (has key entries) false true)", "  adds key entries = cond (has key entries) false true"),
("NEGATIVE added: the empty key is stored", M, "  added key value entries = cond (is_empty key) entries (put key value entries)", "  added key value entries = put key value entries"),
("NEGATIVE last_child gives the least child", T, "      → (k' : ℕ) × Member (entries e.value.children) (k', result) × (k ≤ k')\n", "      → (k' : ℕ) × Member (entries e.value.children) (k', result) × (k' ≤ k)\n"),
("NEGATIVE prev_sibling gives the least child below the byte", T, "            → k' ≤ k0))\n", "            → k0 ≤ k'))\n"),
("NEGATIVE last_in_subtree gives the first node of the subtree", T, "h x ≡ some xe → AtOrBelow h node.address x\n      → text_cmp (key x) (key result.address) ≢ Greater\n", "h x ≡ some xe → AtOrBelow h node.address x\n      → text_cmp (key x) (key result.address) ≢ Less\n"),
("NEGATIVE prev_word_node: every word before the node is strictly before the result", T, "          → (result.address ≢ 0) × (text_cmp (key x) (key result.address) ≢ Greater))\n", "          → (result.address ≢ 0) × (text_cmp (key x) (key result.address) ≡ Less))\n"),
("NEGATIVE insert's inner loop without the equal starts", 'flash_radix_tree/proofs/Invariants.antt', "      × (take now.common now.remaining.now ≡ take now.common now.edge.now);", "      × (now.common ≡ now.common);"),
("insert: says the opposite of insert_rooted", L, "        self.insert_rooted(key, value)\n    }", "        !self.insert_rooted(key, value)\n    }"),
("insert_rooted: says it added when it did not", L, "        if inserted.is_null() {\n            return false;\n        }", "        if inserted.is_null() {\n            return true;\n        }"),
("insert_rooted: says it did not add when it did", L, "        self.size += 1;\n        true\n    }", "        self.size += 1;\n        false\n    }"),
("insert_rooted: the inner loop compares with the edge's first byte", L, "remaining[common] == edge[common] {", "remaining[common] == edge[0] {"),
("insert_rooted: overwrites the value of a key that is there", L, "                            if self.nodes.get_at(current).value.value.is_none() {\n                                // An interior node that was not a word becomes one.", "                            if true {\n                                // An interior node that was not a word becomes one."),
("insert_rooted: the leaf's edge is the whole key", L, "tree_node(value.take(), Edge::from(remaining), current)", "tree_node(value.take(), Edge::from(key), current)"),
("insert_rooted: does not link the leaf into the list", L, "                    link_word(&mut self.nodes, &mut self.first_word, leaf);\n", ""),
("link_word: always links at the front", L, "    words::link_after(nodes, first_word, node, prev);", "    let _ = prev;\n    words::link_after(nodes, first_word, node, ptr::null_mut());"),
("prev_word_node: ignores the previous sibling", L, "        if !sibling.is_null() {\n            return last_in_subtree(nodes, sibling);", "        if false {\n            return last_in_subtree(nodes, sibling);"),
("prev_word_node: returns the sibling, not the last node below it", L, "            return last_in_subtree(nodes, sibling);", "            return sibling;"),
("last_in_subtree: returns the node itself", L, "        let last = last_child(nodes, node);\n        if last.is_null() {", "        let last = last_child(nodes, node);\n        if true {"),
("prev_sibling: the range includes the byte itself", L, "children.range(..key).next_back()", "children.range(..=key).next_back()"),
("last_child: returns the first child", L, "children.last_key_value()", "children.first_key_value()"),
("new: the list of words starts at the root", L, "        FlashRadixTree { root, first_word: ptr::null_mut(), size: 0, nodes }", "        FlashRadixTree { root, first_word: root, size: 0, nodes }"),
("clear: keeps the first word", L, "        self.size = 0;\n        self.first_word = ptr::null_mut();\n    }", "        self.size = 0;\n    }"),
]
only=sys.argv[1:]
for n,f,o,w in N:
    if only and not any(x in n for x in only): continue
    mut(n,f,o,w,crate=c,save=sv)
