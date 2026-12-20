EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Drop use drop_done, drop_freed, drop_held, drop_next, drop_pushed, drop_start
from Rattle.flash_radix_tree.specs.Tree use IsDropping
from Rattle.flash_radix_tree.crate.proofs.Shape use none_last
from Rattle.flash_radix_tree.crate.proofs.Find use empty_if_short
from Rattle.std.specs.Collections.BTree use Ascends
'''
D='@free_all-'
DN='known.loop-pending.nodes'; DS='known.loop-pending.pending'; DAT='known.in-Some.field-0'
DN2='known.borrow-remove_at.new'; DS2='known.borrow-pop.new'
POP=f'''    let last : get_elem? {DS} (length {DS} - 1) ≡ some {DAT} = grind only (known.pop.ensures.last, known.in-Some.is) in
    let (apart, held) = drop_held {DN} {DS} [] {DAT} known.loop-pending.invariant last in
'''
ans(D+'loop-pending-init', f'''    let (first, size, tree) = known.requires.whole in
    drop_start known.args.root first size known.args.nodes.old known.borrow-push.new tree
      (grind only (known.push.ensures.value, known.new-pending.ensures.value))''')
ans(D+'remove_at-node-requires-clause-held', POP+"    held")
ans(D+'remove_at-node-requires-clause-apart', POP+"    apart")
ans(D+'loop-child-init', POP+f'''    let rm =
        removed {DN} {DN2} {DAT} known.remove_at-node.result held known.remove_at-node.ensures.value
          known.remove_at-node.ensures.rest in
    let kids : entries known.fields_of-value.value.children ≡ entries known.remove_at-node.result.value.children =
        grind only known.fields_of-value.is in
    let freed =
        drop_freed {DN} {DN2} {DS} {DS2} {DAT} known.remove_at-node.result known.loop-pending.invariant last
          known.pop.ensures.rest rm
          (subst (λ (l : List (ℕ × Pointer)). Ascends nat_cmp l) kids known.iter.ensures.valid.ascends) in
    subst (λ (it : Counted (ℕ × Pointer)). IsDropping {DN2} {DS2} it.left × (it.len ≡ length it.left))
      (sym known.iter.ensures.all)
      (subst (λ (l : List (ℕ × Pointer)). IsDropping {DN2} {DS2} l) (sym kids) freed, refl)''')
ans(D+'loop-child-preserved', f'''    let step = (rw known.in-Some-next.is at known.next.ensures.value).lower in
    ( drop_pushed {DN2} known.loop-child.pending known.borrow-push-in-Some.new known.loop-child.child-iterator.left
      known.borrow-next.new.left known.in-Some-next.field-0.0.now known.in-Some-next.field-0.1.now
      known.loop-child.invariant.0 step.0 known.push-in-Some.ensures.value
    , grind only (known.loop-child.invariant.1, step.0, step.1) )''')
ans(D+'loop-pending-preserved', f'''    let none = (rw known.in-None-next.is at known.next.ensures.value).lower in
    let empty : known.loop-child.child-iterator.left ≡ [] =
        elim none.0 [
          | inl zero ↦ empty_if_short known.loop-child.child-iterator.left (grind only (zero, known.loop-child.invariant.1))
          | inr is ↦ is
        ] in
    drop_next {DN2} known.loop-child.pending known.loop-child.child-iterator.left known.loop-child.invariant.0 empty''')
ans(D+'returns-clause-freed', f"""    let no_last : get_elem? {DS} (length {DS} - 1) ≡ none = grind only (known.pop.ensures.last, known.in-None.is) in
    let empty : {DS} ≡ [] = none_last {DS} no_last in
    known.end-nodes ∙ drop_done {DN} (subst (λ (l : List Pointer). IsDropping {DN} l []) empty known.loop-pending.invariant)""")
