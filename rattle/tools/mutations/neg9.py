# erase's functional contract (with absorb_only_child): contract negatives and code mutations, and two mutations of
# the ordering helpers that change no name (so the refusal is in the `before`/`placed` answers). Each must be refused.
import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'; T='flash_radix_tree/specs/Tree.antt'; M='flash_radix_tree/specs/Model.antt'
I='flash_radix_tree/proofs/Invariants.antt'
c='flash_radix_tree'; sv=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','results','mutations_erase')
REP="            → specs.tree.Represents self.old.root self.old.first_word self.old.nodes es\n"
N=[
("NEGATIVE erase leaves the entries as they were", L, "self.new.nodes (specs.model.without key.now es)\n", "self.new.nodes es\n"),
("NEGATIVE erase always says the key was not there", L, REP+"            → result ≡ specs.model.has key.now es\n", REP+"            → result ≡ false\n"),
("NEGATIVE erase always says the key was there", L, REP+"            → result ≡ specs.model.has key.now es\n", REP+"            → result ≡ true\n"),
("NEGATIVE without takes nothing out", M, "  without key (e ∷ rest) = by (text_cmp key e.0) (e ∷ without key rest) rest (e ∷ without key rest)", "  without key (e ∷ rest) = by (text_cmp key e.0) (e ∷ without key rest) (e ∷ rest) (e ∷ without key rest)"),
("NEGATIVE without takes out the entries after the key too", M, "  without key (e ∷ rest) = by (text_cmp key e.0) (e ∷ without key rest) rest (e ∷ without key rest)", "  without key (e ∷ rest) = by (text_cmp key e.0) (e ∷ without key rest) [] (e ∷ without key rest)"),
("NEGATIVE IsErased says the entries lacked the word", T, "      → Stands root first ms (without word es) × (has word es ≡ true)", "      → Stands root first ms (without word es) × (has word es ≡ false)"),
("NEGATIVE absorb_only_child leaves no entries", L, "        → specs.tree.Stands root first_word.new nodes.new es\n    }", "        → specs.tree.Stands root first_word.new nodes.new []\n    }"),
("NEGATIVE erase's loop without the walk on the entries", I, "      × IsSought now.self.old.root now.self.old.first_word now.self.old.nodes now.current now.key.now\n          now.remaining.now;", "      × (now.current ≡ now.current);"),
("erase: says the key was there when its node has no value", L, "        if current.is_null() || self.nodes.get_at(current).value.value.is_none() {\n            return false;", "        if current.is_null() || self.nodes.get_at(current).value.value.is_none() {\n            return true;"),
("erase: says the key was not there after taking it out (node with children)", L, "        if children > 1 {\n            return true;", "        if children > 1 {\n            return false;"),
("erase: says the key was not there after taking it out (last return)", L, "            absorb_only_child(&mut self.nodes, &mut self.first_word, current);\n        }\n        true\n    }", "            absorb_only_child(&mut self.nodes, &mut self.first_word, current);\n        }\n        false\n    }"),
("erase: says the key was there when no child has the next byte", L, "                Some(&child) => child,\n                None => return false,\n            };\n            let edge_len", "                Some(&child) => child,\n                None => return true,\n            };\n            let edge_len"),
("erase: checks the edge's length but not its bytes", L, "                if !remaining.starts_with(edge) {\n                    return false;\n                }\n                edge.len()", "                if remaining.len() < edge.len() {\n                    return false;\n                }\n                edge.len()"),
("erase: takes the empty key's node (the root) for a word", L, "        if key.is_empty() || self.root.is_null() {\n            return false;\n        }\n\n        // Step 1", "        if self.root.is_null() {\n            return false;\n        }\n\n        // Step 1"),
("erase: leaves the node in the list of words", L, "        unlink_word(&mut self.nodes, &mut self.first_word, current);\n", ""),
("absorb_only_child: drops the child's value", L, "    merged.value = value;\n", "    let _ = value;\n"),
("absorb_only_child: the merged node does not take the child's place in the list", L, "    if nodes.get_at(child).value.value.is_some() {\n        words::take_place(nodes, first_word, node, child);", "    if false {\n        words::take_place(nodes, first_word, node, child);"),
("absorb_only_child: keeps only the child's edge", L, "    merged.prefix.append(&prefix);\n", "    merged.prefix = prefix;\n"),
("link_word: links the node after itself", L, "    words::link_after(nodes, first_word, node, prev);", "    let _ = prev;\n    words::link_after(nodes, first_word, node, node);"),
("prev_word_node: looks before the parent's byte, not the node's", L, "        let sibling = prev_sibling(nodes, parent, nodes.get_at(current).value.prefix.first());", "        let sibling = prev_sibling(nodes, parent, nodes.get_at(parent).value.prefix.first());"),
("prev_sibling: the greatest sibling at or after the byte", L, "children.range(..key).next_back()", "children.range(key..).next_back()"),
]
only=sys.argv[1:]
for n,f,o,w in N:
    if only and not any(x in n for x in only): continue
    mut(n,f,o,w,crate=c,save=sv)
