import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'
c='flash_radix_tree (pending unproved)'
M=[
("is_empty compares with 1","        self.size == 0","        self.size == 1"),
("tree_node drops the parent","value: TreeNode { value, prefix, parent, children: BTreeMap::new() },","value: TreeNode { value, prefix, parent: ptr::null_mut(), children: BTreeMap::new() },"),
("last_child reads the null block","    match nodes.get_at(node).value.children.last_key_value() {","    match nodes.get_at(ptr::null_mut()).value.children.last_key_value() {"),
("last_in_subtree returns the null child","        if last.is_null() {\n            return node;","        if last.is_null() {\n            return last;"),
("prev_sibling reads the null block","    match nodes.get_at(parent).value.children.range(..key).next_back() {","    match nodes.get_at(ptr::null_mut()).value.children.range(..key).next_back() {"),
("prev_word_node descends into a null sibling","        if !sibling.is_null() {\n            return last_in_subtree(nodes, sibling);","        if sibling.is_null() {\n            return last_in_subtree(nodes, sibling);"),
("link_word links after the node itself","    words::link_after(nodes, first_word, node, prev);","    words::link_after(nodes, first_word, node, node);"),
("new: size starts at 1","FlashRadixTree { root, first_word: ptr::null_mut(), size: 0, nodes }","FlashRadixTree { root, first_word: ptr::null_mut(), size: 1, nodes }"),
("insert: leaf not linked","                    inserted = leaf;\n                    prove! { specs.tree.IsGrown self.old.root self.old.first_word self.old.size self.old.nodes leaf };\n                    link_word(&mut self.nodes, &mut self.first_word, leaf);","                    inserted = leaf;\n"),
("insert: leaf's parent is the root","tree_node(value.take(), Edge::from(remaining), current)","tree_node(value.take(), Edge::from(remaining), self.root)"),
("insert: split leaves the child's parent","                        self.nodes.get_mut_at(child).value.parent = upper;\n",""),
("insert: split keeps the child's whole edge","                        self.nodes.get_mut_at(child).value.prefix = suffix_edge;\n","                        drop(suffix_edge);\n"),
("insert: split puts the new node under the adopted byte","self.nodes.get_mut_at(current).value.children.insert(first, upper);","self.nodes.get_mut_at(current).value.children.insert(adopted, upper);"),
("insert: split with common >= edge_len allowed","                    if common < edge_len {\n                        // Split","                    if common <= edge_len {\n                        // Split"),
("insert: mark without the null-value check","                            if self.nodes.get_at(current).value.value.is_none() {","                            if true {"),
("insert: size not counted","        self.size += 1;\n        true","        true"),
("insert: counts when nothing went in","        if inserted.is_null() {\n            return false;\n        }\n        // Does","        // Does"),
("insert: inner loop reads past the key","while common < remaining.len() && common < edge_len && remaining[common] == edge[common] {","while common < edge_len && remaining[common] == edge[common] {"),
("find_exact: >= in the length check","} else if key.len() > seen + edge.len() {","} else if key.len() >= seen + edge.len() {"),
("words steps while the node IS null","        while !node.is_null() && self.nodes.get_at(node).value.value.is_none() {\n            node = self.nodes.get_at(node).links.next;\n        }\n        Words","        while node.is_null() && self.nodes.get_at(node).value.value.is_none() {\n            node = self.nodes.get_at(node).links.next;\n        }\n        Words"),
("Words::next skips its null check","        if self.node.is_null() {\n            return None;\n        }\n        let tree = self.tree;",  "        let tree = self.tree;"),
("Words::key walks while at IS null","        while !at.is_null() {\n            let node = &tree.nodes.get_at(at).value;","        while at.is_null() {\n            let node = &tree.nodes.get_at(at).value;"),
]
only=sys.argv[1:] 
for n,o,w in M:
    if only and not any(x in n for x in only): continue
    mut(n,L,o,w,crate=c)
