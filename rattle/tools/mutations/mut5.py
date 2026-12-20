import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'
c='flash_radix_tree (drop unproved)'
M=[
("last_child: with no child, reads the block at null","        None => ptr::null_mut(),\n    }\n}\n\n/// C++ `_lastInSubtree`","        None => nodes.get_at(ptr::null_mut()).links.next,\n    }\n}\n\n/// C++ `_lastInSubtree`"),
("last_in_subtree: reads the null last child","        if last.is_null() {\n            return node;","        if last.is_null() {\n            return nodes.get_at(last).value.parent;"),
("prev_sibling: with no sibling, reads the block at null","        None => ptr::null_mut(),\n    }\n}\n\n/// C++ `_prevWordNode`","        None => nodes.get_at(ptr::null_mut()).links.next,\n    }\n}\n\n/// C++ `_prevWordNode`"),
("prev_word_node: reads the parent of a null parent","        if parent.is_null() {\n            return ptr::null_mut();","        if parent.is_null() {\n            let _up = nodes.get_at(parent).links.next;\n            return ptr::null_mut();"),
("link_word: reads the previous word's link without a null check","    let prev = prev_word_node(nodes, node);\n","    let prev = prev_word_node(nodes, node);\n    let _next = nodes.get_at(prev).links.next;\n"),
("new: reads the first word of the empty tree","        nodes.apart();\n        FlashRadixTree { root,","        nodes.apart();\n        let _first = nodes.get_at(ptr::null_mut()).links.next;\n        FlashRadixTree { root,"),
("words: reads the node after the loop without a null check","        Words { tree: self, node, last: ptr::null_mut() }","        let _next = self.nodes.get_at(node).links.next;\n        Words { tree: self, node, last: ptr::null_mut() }"),
("Words::next: reads the next node after the loop without a null check","        self.node = at;\n        value","        let _next = tree.nodes.get_at(at).links.next;\n        self.node = at;\n        value"),
("len: one more than the size","        self.size\n","        self.size + 1\n"),
("get_prefix: >= in the length check","} else if key.len() > seen + node.prefix.len() {","} else if key.len() >= seen + node.prefix.len() {"),
("free_all: reads the block it has just freed","        let Node { links: _, value: node } = nodes.remove_at(at);\n","        let Node { links: _, value: node } = nodes.remove_at(at);\n        let _stale = nodes.get_at(at).links.next;\n"),
("free_all: pushes the freed node again (double free)","            pending.push(child);\n        }\n    }\n}\n","            pending.push(at);\n        }\n    }\n}\n"),
]
only=sys.argv[1:]
for n,o,w in M:
    if only and not any(x in n for x in only): continue
    mut(n,L,o,w,crate=c,save=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','results','mutations_goal_level'))
