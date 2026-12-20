# The cleared tree: `clear`, `drop`, and the root that `insert` makes again (C++ clear() and the null tests).
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.specs.Tree use IsWhole
from Rattle.flash_radix_tree.crate.proofs.Whole use unrooted, whole_as
'''
C='@impl-FlashRadixTree-V-2-'
CR='known.args.self.old.root'; CF='known.args.self.old.first_word'; CS='known.args.self.old.size'; CN='known.args.self.old.nodes'
ans(C+'insert-invariant_of-self', f'''    record {{
      shaped =
          elim known.if-is_null.branch [
            | inl way ↦
                let (_, no_first, no_size, empty) =
                    unrooted {CR} {CF} {CS} {CN} known.ranges.self-invariant.shaped
                      (null_of known.is_null.result {CR} known.is_null.ensures.value way.if-is_null.is) in
                let root = way.insert-root.result in
                let is : way.borrow-apart.new ≡ [ entry root way.tree_node.result ] =
                    grind only (way.apart.ensures.same, way.insert-root.ensures.value, empty) in
                let real : root.address ≢ 0 =
                    (subst (λ (ms : _). AreReal ms) (sym way.apart.ensures.same ∙ is) way.apart.ensures.real).0 in
                whole_as known.if-is_null.self-root root {CF} {CF} {CS} 0 known.if-is_null.self-nodes
                  [ entry root way.tree_node.result ]
                  (inr
                    (tree_new root {CF} way.tree_node.result way.new.result way.null_mut.result real
                      (grind only (way.tree_node.ensures.value, way.new.ensures.value)) way.null_mut.ensures.value
                      no_first))
                  way.self-root-is refl no_size (way.self-nodes-is ∙ is)
            | inr way ↦
                whole_as known.if-is_null.self-root {CR} {CF} {CF} {CS} {CS} known.if-is_null.self-nodes {CN}
                  known.ranges.self-invariant.shaped way.self-root-is refl refl way.self-nodes-is
          ];
    }}''')

# `new` represents no entries.
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Grow use stands_new
from Rattle.flash_radix_tree.specs.Tree use Stands
'''
ans(C+'new-returns-clause-empty', '''    let root = known.insert-root.result in
    let first = known.null_mut-2.result in
    let is : known.borrow-apart.new ≡ [ entry root known.tree_node.result ] =
        grind only
          (known.apart.ensures.same, known.insert-root.ensures.value, known.new-nodes.ensures.value) in
    let real : root.address ≢ 0 =
        (subst (λ (ms : _). AreReal ms) (sym known.apart.ensures.same ∙ is) known.apart.ensures.real).0 in
    inr
      (subst (λ (ms : _). Stands root first ms []) (sym is)
        (stands_new root first known.tree_node.result known.new.result known.null_mut.result real
          (grind only (known.tree_node.ensures.value, known.new.ensures.value)) known.new.ensures.value known.null_mut.ensures.value
          known.null_mut-2.ensures.value))''')
