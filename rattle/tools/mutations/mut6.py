import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'
c='flash_radix_tree'
FREE="        if !self.root.is_null() {\n            free_all(&mut self.nodes, self.root);\n        }\n        self.root = ptr::null_mut();\n"
M=[
("clear: skips the freeing", FREE, "        self.root = ptr::null_mut();\n"),
("clear: frees without the null test", FREE, "        free_all(&mut self.nodes, self.root);\n        self.root = ptr::null_mut();\n"),
("clear: leaves the root pointing at the freed block", FREE, "        if !self.root.is_null() {\n            free_all(&mut self.nodes, self.root);\n        }\n"),
("clear: leaves the size", "        self.root = ptr::null_mut();\n        self.size = 0;\n", "        self.root = ptr::null_mut();\n"),
("clear: leaves the first word", "        self.size = 0;\n        self.first_word = ptr::null_mut();\n", "        self.size = 0;\n"),
("drop: frees through free_all and keeps the root (the old destructor)", "    fn drop(&mut self) {\n        self.clear();\n", "    fn drop(&mut self) {\n        free_all(&mut self.nodes, self.root);\n"),
("drop: does nothing (leaks every block)", "    fn drop(&mut self) {\n        self.clear();\n", "    fn drop(&mut self) {\n"),
("free_all: frees the root only", "            pending.push(child);\n        }\n    }\n}\n", "            let _ = child;\n        }\n    }\n}\n"),
("free_all: stops after one block", "        for (_, &child) in node.children.iter() {\n            pending.push(child);\n        }\n    }\n}\n", "        for (_, &child) in node.children.iter() {\n            pending.push(child);\n        }\n        break;\n    }\n}\n"),
("insert: does not make a root again", "        if self.root.is_null() {\n            // If the root doesn't exist, create it.\n            self.root = self.nodes.insert(0, tree_node(None, Edge::new(), ptr::null_mut()));\n            // Does nothing when run: it tells the proof that the root's block is not at null.\n            self.nodes.apart();\n        }\n        self.insert_rooted", "        self.insert_rooted"),
("insert: makes a second root when there is one", "        if self.root.is_null() {\n            // If the root doesn't exist, create it.", "        if !self.root.is_null() {\n            // If the root doesn't exist, create it."),
("erase: reads the root in the branch for no root", "        if key.is_empty() || self.root.is_null() {\n            return false;", "        if key.is_empty() || self.root.is_null() {\n            let _stale = self.nodes.get_at(self.root).links.next;\n            return false;"),
("find_exact: reads the node after the loop (null)", "                // The key ends on a node that is not a word.\n                return None;\n            }\n        }\n        None\n    }\n\n    /// C++ `_findPrefix`", "                // The key ends on a node that is not a word.\n                return None;\n            }\n        }\n        let _stale = self.nodes.get_at(current).links.next;\n        None\n    }\n\n    /// C++ `_findPrefix`"),
("find_exact: reads the root before the null test", "        let mut remaining = key;\n        let mut seen = 0;\n        while !current.is_null() {", "        let mut remaining = key;\n        let mut seen = 0;\n        let _first = self.nodes.get_at(current).links.next;\n        while !current.is_null() {"),
("get_prefix: reads the root before the null test", "        let mut key_prefix = key[0];\n        let mut seen = 0;\n        while !current.is_null() {", "        let mut key_prefix = key[0];\n        let mut seen = 0;\n        let _first = self.nodes.get_at(current).links.next;\n        while !current.is_null() {"),
("words: reads the root, which may be null", "        let mut node = self.first_word;\n", "        let mut node = self.first_word;\n        let _root = self.nodes.get_at(self.root).links.next;\n"),
]
only=sys.argv[1:]
for n,o,w in M:
    if only and not any(x in n for x in only): continue
    mut(n,L,o,w,crate=c,save=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','results','mutations_cleared'))
