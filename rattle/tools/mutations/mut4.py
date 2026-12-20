import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'; I='flash_radix_tree/proofs/Invariants.antt'
c='flash_radix_tree (pending unproved)'
M=[
("unlink_word unlinks the null node",L,"    words::unlink(nodes, first_word, node);","    words::unlink(nodes, first_word, ptr::null_mut());"),
("absorb_only_child: the merged node keeps its own (null) value",L,"    merged.value = value;\n","    drop(value);\n"),
("absorb_only_child: grandchildren keep the freed child as parent",L,"        nodes.get_mut_at(grandchild).value.parent = node;","        nodes.get_mut_at(grandchild).value.parent = child;"),
("absorb_only_child: frees the node, not the child",L,"= nodes.remove_at(child);","= nodes.remove_at(node);"),
("erase: size goes down by 2",L,"        self.size -= 1;\n        prove! {\n            specs.tree.IsUnmarked","        self.size -= 2;\n        prove! {\n            specs.tree.IsUnmarked"),
("erase: the leaf's byte is read from the parent's edge",L,"let first = self.nodes.get_at(current).value.prefix.first();","let first = self.nodes.get_at(parent).value.prefix.first();"),
("erase: the walk does not check the edge",L,"                if !remaining.starts_with(edge) {\n                    return false;\n                }\n                edge.len()\n            };\n            remaining = &remaining[edge_len..];\n            current = child;","                edge.len()\n            };\n            remaining = &remaining[edge_len..];\n            current = child;"),
("erase: frees the parent, not the leaf",L,"let Node { links: _, value: _leaf } = self.nodes.remove_at(current);","let Node { links: _, value: _leaf } = self.nodes.remove_at(parent);"),
("[contract] absorb_only_child promises the old first word",L,"        → specs.tree.IsTree root first_word.new size nodes.new\n    }\n{\n    let child = match","        → specs.tree.IsTree root first_word.old size nodes.new\n    }\n{\n    let child = match"),
("[contract] absorb_only_child needs no lone node",L,"    requires lone {\n        (root : specs.words.Pointer) × (size : ℕ) × specs.tree.IsLone root first_word.old size nodes.old node\n    }\n",""),
("[contract] unlink_word promises the list without the entry after",L,"specs.words.WordList nodes.new first_word.new (specs.linked.without order i)\n    }\n{\n    words::unlink","specs.words.WordList nodes.new first_word.new (specs.linked.without order (i + 1))\n    }\n{\n    words::unlink"),
("[contract] erase claims IsUnmarked with the size not lowered",L,"            specs.tree.IsUnmarked self.old.root self.old.first_word self.old.size self.old.nodes current parent","            specs.tree.IsUnmarked self.old.root self.old.first_word (self.old.size + 1) self.old.nodes current parent"),
("[contract] erase claims IsPruned of the freed leaf",L,"specs.tree.IsPruned self.old.root self.old.first_word self.old.size self.old.nodes parent","specs.tree.IsPruned self.old.root self.old.first_word self.old.size self.old.nodes current"),
("[contract] erase's loop invariant with parent and current swapped",I,"now.current now.parent now.key.now now.remaining.now","now.parent now.current now.key.now now.remaining.now"),
]
only=sys.argv[1:]
for n,f,o,w in M:
    if only and not any(x in n for x in only): continue
    mut(n,f,o,w,crate=c)
