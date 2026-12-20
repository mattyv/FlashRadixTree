# Contract negatives for the cleared tree: each makes a contract or the invariant false, and must be refused.
import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'; T='flash_radix_tree/specs/Tree.antt'
c='flash_radix_tree'; sv=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','results','mutations_cleared')
N=[
("NEGATIVE invariant is IsTree only, as before: clear and drop can't keep it", L, "    ghost shaped: { specs.tree.IsWhole root first_word size nodes },", "    ghost shaped: { specs.tree.IsTree root first_word size nodes },"),
("NEGATIVE free_all ensures the blocks are as they were", L, "    ensures freed { nodes.new ≡ [] }", "    ensures freed { nodes.new ≡ nodes.old }"),
("NEGATIVE clear ensures a tree is left", L, "        ensures cleared { specs.tree.IsCleared self.new.root self.new.first_word self.new.size self.new.nodes }", "        ensures cleared { specs.tree.IsTree self.new.root self.new.first_word self.new.size self.new.nodes }"),
("NEGATIVE IsCleared allows blocks: insert's new root is then not a tree", T, "  IsCleared root first size ms = (root.address ≡ 0) × (first.address ≡ 0) × (size ≡ 0) × (ms ≡ [])", "  IsCleared root first size ms = (root.address ≡ 0) × (first.address ≡ 0) × (size ≡ 0)"),
("NEGATIVE insert_rooted without its requires: the body has no tree", L, "        requires rooted { self.old.root.address ≢ 0 }\n", ""),
]
only=sys.argv[1:]
for n,f,o,w in N:
    if only and not any(x in n for x in only): continue
    mut(n,f,o,w,crate=c,save=sv)
