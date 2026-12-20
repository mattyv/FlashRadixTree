EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Absorb use
    absorb_listed, absorbed, child_held, empty_of, mid_found, reparent_found, reparent_held, reparent_start,
    reparent_step
from Rattle.flash_radix_tree.crate.proofs.Writes use Removed, removed
from Rattle.flash_radix_tree.specs.Tree use IsLone, Reparenting, values
from Rattle.blocks.specs.Apart use AreApart
from Rattle.blocks.specs.Linked use Entry, Links, Node
from Rattle.flash_radix_tree.types use TreeNode
from Rattle.core.specs.Lemmas.Unsafe.Elements use has_some
from Rattle.core.specs.Traits.Iterator.Counted use Counted
from RattleLanguage.Value use Pointer
'''
A0='known.args.nodes.old'; AN='known.args.node'; AF='known.args.first_word.old'
ACH='known.in-Some.field-0.1.now'
N1='known.if-is_some.nodes'; MID='known.borrow-remove_at.new'
# from a lone (root size lone in scope): found, read, kid
def LONE(ch):
    return f'''    let (_, _, _, _, _, (ne, at_node, n_is, _, _, n_one)) = lone in
    let read =
        read_at {A0} {AN} (ne, at_node, n_is) known.get_at.result.now known.get_at.ensures.value
          known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is in
'''
KID=f'''    let first_kid : get_elem? (entries known.fields_of-value.value.children) 0 ≡ some (known.in-Some.field-0.0.now, {ACH}) =
        grind only (known.first_key_value.ensures.value, known.in-Some.is) in
    let kid : (e : Entry (TreeNode generics.V.Value)) → heap {A0} {AN}.address ≡ some e
        → (k : ℕ) × (get_elem? (entries e.value.children) 0 ≡ some (k, {ACH})) =
        λ e at_e. (known.in-Some.field-0.0.now, grind only (read e at_e, first_kid)) in
'''
REQ="    let (root, size, lone) = known.requires.lone in\n"
ans('@absorb_only_child-get_at-requires-clause-held', REQ+f"    let (_, _, _, _, _, (ne, at_node, n_is, _, _, _)) = lone in\n    found_held {A0} {AN} (ne, at_node, n_is)")
ans('@absorb_only_child-returns-in-None-clause-whole', f'''    λ root size lone.
'''+LONE(0)+f'''    let (x, at_x) = has_some (entries ne.value.children) 0 (omega only n_one) in
    absurd (grind only (at_x, read ne at_node, known.first_key_value.ensures.value, known.in-None.is))''')
ans('@absorb_only_child-get_at-2-requires-clause-held', REQ+LONE(0)+KID+f"    (child_held root {AF} size {A0} {A0} {AN} {ACH} lone kid refl).0")
VALUED=f'''    let (_, (che, at_child)) = child_held root {AF} size {A0} {A0} {AN} {ACH} lone kid refl in
    let (apart0, _, _, _, _, _) = lone in
    let read_2 =
        read_at {A0} {ACH} (found_child che at_child) known.get_at-2.result.now known.get_at-2.ensures.value
          known.fields_of-value-2.links known.fields_of-value-2.value known.fields_of-value-2.is in
'''
ans('@absorb_only_child-take_place-requires-clause-listed', REQ+LONE(0)+KID+f'''    let (held, (che, at_child)) = child_held root {AF} size {A0} {A0} {AN} {ACH} lone kid refl in
    let (apart0, _, _, _, _, _) = lone in
    let read_2 =
        read_at {A0} {ACH} (held_found {A0} apart0 {ACH} held.0 held.1) known.get_at-2.result.now
          known.get_at-2.ensures.value known.fields_of-value-2.links known.fields_of-value-2.value
          known.fields_of-value-2.is in
    absorb_listed root {AF} size {A0} {AN} {ACH} lone kid
      (λ e at_e. grind only (read_2 e at_e, known.is_some.ensures.value, known.if-is_some.is))''')
# stage after the branch: values and apart of N1
STAGE=f'''    let (apart0, _, _, _, _, _) = lone in
    let stage : (values {N1} ≡ values {A0}) × AreApart {N1} =
        elim known.if-is_some.branch [
          | inl way ↦
              subst (λ (l : List (Entry (Node Links (TreeNode generics.V.Value)))). (values l ≡ values {A0}) × AreApart l)
                (sym way.nodes-is)
                ( values_same {A0} way.borrow-take_place-then-is_some.new way.take_place.ensures.kept
                , way.take_place.ensures.apart )
          | inr way ↦
              subst (λ (l : List (Entry (Node Links (TreeNode generics.V.Value)))). (values l ≡ values {A0}) × AreApart l)
                (sym way.nodes-is) (refl, apart0)
        ] in
    let held_child = (child_held root {AF} size {A0} {N1} {AN} {ACH} lone kid stage.0).0 in
'''
ans('@absorb_only_child-remove_at-value-requires-clause-held', REQ+LONE(0)+KID+STAGE+"    held_child")
RM=STAGE+f'''    let rm =
        removed {N1} {MID} {ACH} known.remove_at-value.result held_child known.remove_at-value.ensures.value
          known.remove_at-value.ensures.rest in
    let kids_is : entries known.fields_of-value-3.value.children ≡ entries known.remove_at-value.result.value.children =
        grind only known.fields_of-value-3.is in
    let (apart_mid, node_mid, kids_mid) =
        mid_found root {AF} size {A0} {N1} {MID} {AN} {ACH} known.remove_at-value.result lone kid stage.0 stage.1
          rm in
'''
KIDS='known.fields_of-value-3.value.children'
ans('@absorb_only_child-loop-grandchild-init', REQ+LONE(0)+KID+RM+f'''    subst
      (λ (it : Counted (ℕ × Pointer)).
        Reparenting {MID} {MID} {KIDS} it.left {AN} × (it.len ≡ length it.left))
      (sym known.iter.ensures.all)
      ( reparent_start {MID} {KIDS} {AN} apart_mid
          (λ i k c at_i. kids_mid i k c (grind only (at_i, kids_is)))
      , refl )''')
NOW='known.loop-grandchild.nodes'
STEP=f'''    let (inv, counted) = known.loop-grandchild.invariant in
    let step = (rw known.in-Some-next.is at known.next.ensures.value).lower in
    let g = known.in-Some-next.field-0.1.now in
    let held =
        reparent_held {MID} {NOW} {KIDS} known.loop-grandchild.grandchild-iterator.left known.borrow-next.new.left
          {AN} g known.in-Some-next.field-0.0.now inv step.0 in
'''
ans('@absorb_only_child-get_mut_at-requires-clause-held', STEP+"    held")
ans('@absorb_only_child-loop-grandchild-preserved', STEP+f'''    let put = known.get_mut_at in
    let w =
        wrote {NOW} known.borrow-get_mut_at.new g put.result.old put.result.new held put.ensures.value
          put.ensures.writes_back in
    ( reparent_step {MID} {NOW} known.borrow-get_mut_at.new {KIDS} known.loop-grandchild.grandchild-iterator.left
        known.borrow-next.new.left {AN} g known.in-Some-next.field-0.0.now put.result.old put.result.new
        known.fields_of-value-4.links known.fields_of-value-4.value inv step.0 w known.fields_of-value-4.is
        known.end-value
    , grind only (counted, step.0, step.1) )''')
ans('@absorb_only_child-get_mut_at-merged-requires-clause-held', REQ+LONE(0)+KID+RM+f'''    reparent_found {MID} {NOW} {KIDS} known.loop-grandchild.grandchild-iterator.left {AN} {AN}
      known.loop-grandchild.invariant.0 node_mid''')
LAST='known.args.nodes.new'
ans('@absorb_only_child-returns-clause-whole', f'''    λ root size lone.
'''+LONE(0)+KID+RM+f'''    let (inv, counted) = known.loop-grandchild.invariant in
    let ended = (rw known.in-None-next.is at known.next.ensures.value).lower in
    let left = known.loop-grandchild.grandchild-iterator.left in
    let none_left : left ≡ [] =
        elim ended.0 [
          | inl zero_left ↦ empty_of left (omega only (zero_left, counted))
          | inr empty ↦ empty
        ] in
    let inv' : Reparenting {MID} {NOW} {KIDS} [] {AN} =
        subst (λ (l : List (ℕ × Pointer)). Reparenting {MID} {NOW} {KIDS} l {AN}) none_left inv in
    let put = known.get_mut_at-merged in
    let w =
        wrote {NOW} {LAST} {AN} put.result.old put.result.new
          (reparent_found {MID} {NOW} {KIDS} left {AN} {AN} inv node_mid) put.ensures.value
          put.ensures.writes_back in
    let r = known.remove_at-value.result in
    let (_, (che, at_child)) = child_held root {AF} size {A0} {A0} {AN} {ACH} lone kid refl in
    let (held0, _) = child_held root {AF} size {A0} {A0} {AN} {ACH} lone kid refl in
    let read_2 =
        read_at {A0} {ACH} (held_found {A0} apart0 {ACH} held0.0 held0.1) known.get_at-2.result.now
          known.get_at-2.ensures.value known.fields_of-value-2.links known.fields_of-value-2.value
          known.fields_of-value-2.is in
    let done =
        λ (ms1 : List (Entry (Node Links (TreeNode generics.V.Value)))) (same1 : values ms1 ≡ values {A0})
          (apart1 : AreApart ms1) (rm1 : Removed ms1 {MID} {ACH} r) (linked : _).
          absorbed root {AF} known.args.first_word.new size {A0} ms1 {MID} {NOW} {LAST} {AN} {ACH} r put.result.old
            put.result.new known.fields_of-value-4.links known.fields_of-value-4.value {KIDS} lone kid same1 apart1
            linked rm1 kids_is inv' w known.fields_of-value-4.is
            (grind only
              (known.end-value, known.end-merged, known.append.ensures.value, known.fields_of-value-3.is)) in
    elim known.if-is_some.branch [
      | inl way ↦
          let new = way.borrow-take_place-then-is_some.new in
          done new (values_same {A0} new way.take_place.ensures.kept) way.take_place.ensures.apart
            (subst (λ (l : List (Entry (Node Links (TreeNode generics.V.Value)))). Removed l {MID} {ACH} r)
              way.nodes-is rm)
            (inl
              ( way.take_place.ensures.placed
              , λ e at_e. grind only (read_2 e at_e, known.is_some.ensures.value, way.if-is_some.is) ))
      | inr way ↦
          done {A0} refl apart0
            (subst (λ (l : List (Entry (Node Links (TreeNode generics.V.Value)))). Removed l {MID} {ACH} r)
              way.nodes-is rm)
            (inr
              ( refl
              , way.end-first_word
              , λ e at_e. grind only (read_2 e at_e, known.is_some.ensures.value, way.if-is_some.is) ))
    ]''')
# The same steps, for the entries (layer 6).
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Absorb use absorbed_stands
'''
ans('@absorb_only_child-returns-clause-same', f'''    λ root size es lone stands.
'''+LONE(0)+KID+RM+f'''    let (inv, counted) = known.loop-grandchild.invariant in
    let ended = (rw known.in-None-next.is at known.next.ensures.value).lower in
    let left = known.loop-grandchild.grandchild-iterator.left in
    let none_left : left ≡ [] =
        elim ended.0 [
          | inl zero_left ↦ empty_of left (omega only (zero_left, counted))
          | inr empty ↦ empty
        ] in
    let inv' : Reparenting {MID} {NOW} {KIDS} [] {AN} =
        subst (λ (l : List (ℕ × Pointer)). Reparenting {MID} {NOW} {KIDS} l {AN}) none_left inv in
    let put = known.get_mut_at-merged in
    let w =
        wrote {NOW} {LAST} {AN} put.result.old put.result.new
          (reparent_found {MID} {NOW} {KIDS} left {AN} {AN} inv node_mid) put.ensures.value
          put.ensures.writes_back in
    let r = known.remove_at-value.result in
    let (_, (che, at_child)) = child_held root {AF} size {A0} {A0} {AN} {ACH} lone kid refl in
    let (held0, _) = child_held root {AF} size {A0} {A0} {AN} {ACH} lone kid refl in
    let read_2 =
        read_at {A0} {ACH} (held_found {A0} apart0 {ACH} held0.0 held0.1) known.get_at-2.result.now
          known.get_at-2.ensures.value known.fields_of-value-2.links known.fields_of-value-2.value
          known.fields_of-value-2.is in
    let done =
        λ (ms1 : List (Entry (Node Links (TreeNode generics.V.Value)))) (same1 : values ms1 ≡ values {A0})
          (apart1 : AreApart ms1) (rm1 : Removed ms1 {MID} {ACH} r) (linked : _).
          absorbed_stands root {AF} known.args.first_word.new size {A0} ms1 {MID} {NOW} {LAST} {AN} {ACH} r
            put.result.old put.result.new known.fields_of-value-4.links known.fields_of-value-4.value {KIDS} es lone kid
            same1 apart1 linked rm1 kids_is inv' w known.fields_of-value-4.is
            (grind only
              (known.end-value, known.end-merged, known.append.ensures.value, known.fields_of-value-3.is))
            stands in
    elim known.if-is_some.branch [
      | inl way ↦
          let new = way.borrow-take_place-then-is_some.new in
          done new (values_same {A0} new way.take_place.ensures.kept) way.take_place.ensures.apart
            (subst (λ (l : List (Entry (Node Links (TreeNode generics.V.Value)))). Removed l {MID} {ACH} r)
              way.nodes-is rm)
            (inl
              ( way.take_place.ensures.placed
              , λ e at_e. grind only (read_2 e at_e, known.is_some.ensures.value, way.if-is_some.is) ))
      | inr way ↦
          done {A0} refl apart0
            (subst (λ (l : List (Entry (Node Links (TreeNode generics.V.Value)))). Removed l {MID} {ACH} r)
              way.nodes-is rm)
            (inr
              ( refl
              , way.end-first_word
              , λ e at_e. grind only (read_2 e at_e, known.is_some.ensures.value, way.if-is_some.is) ))
    ]''')
