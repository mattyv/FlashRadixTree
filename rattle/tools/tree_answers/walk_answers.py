# Iteration (layer 6): `words`, `Words::next` and `Words::key` against the entries.
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Walk use at_end, at_first, at_next, at_valued, ended, stepped
from Rattle.flash_radix_tree.specs.Tree use IsAtEntry, IsClimbing, MaybeHeld
from Rattle.flash_radix_tree.crate.proofs.Walk use climb_start, climb_step, joined_drop, key_named
from Prim.Native.Nat use suc
'''
WT='known.args.self.now.root known.args.self.now.first_word known.args.self.now.nodes'
WL='known.args.self.now.nodes known.args.self.now.first_word'
ans('@impl-FlashRadixTree-V-2-words-loop-node-init', f'''    ( first_in_list {WL} (whole_list known.args.self.now.root known.args.self.now.first_word known.args.self.now.size known.args.self.now.nodes known.ranges.self-invariant.shaped)
    , λ es stands last null. at_first {WT} es last stands null )''')
ans('@impl-FlashRadixTree-V-2-words-loop-node-preserved', f'''    let real = not_null_of known.is_null.result known.loop-node.node known.is_null.ensures.value known.if-not-is_null.is in
    ( in_list_next {WL} known.loop-node.node known.is_null.result
        known.get_at-node.result.now known.fields_of-value-2.links known.fields_of-value-2.value
        known.fields_of-value-links.previous known.fields_of-value-links.next known.loop-node.invariant.0
        known.is_null.ensures.value known.if-not-is_null.is known.get_at-node.ensures.value known.fields_of-value-2.is
        known.fields_of-value-links.is
    , λ es stands last null.
        let (v, k, valued, _) =
            at_valued {WT} known.loop-node.node last es 0 known.get_at.result.now known.fields_of-value.links
              known.fields_of-value.value (known.loop-node.invariant.1 es stands last null) real
              known.get_at.ensures.value known.fields_of-value.is in
        absurd (grind only (valued, known.is_none.ensures.value, known.if-is_none.is)) )''')
ans('@impl-FlashRadixTree-V-2-words-returns-clause-first', f'''    λ es stands. known.loop-node.invariant.1 es stands known.null_mut.result known.null_mut.ensures.value''')
NT='known.args.self.old.tree.now.root known.args.self.old.tree.now.first_word known.args.self.old.tree.now.nodes'
NL='known.args.self.old.tree.now.nodes known.args.self.old.tree.now.first_word'
NREAL='(not_null_of known.is_null.result known.args.self.old.node known.is_null.ensures.value known.if-is_null.is)'
NREAD='known.get_at-node.result.now known.fields_of-node.links known.fields_of-node.value'
ans('@impl-Words-a-V-next-loop-at-init', f'''    ( in_list_next {NL} known.args.self.old.node known.is_null.result
        {NREAD}
        known.fields_of-node-links.previous known.fields_of-node-links.next known.ranges.self-invariant.at_word.0
        known.is_null.ensures.value known.if-is_null.is known.get_at-node.ensures.value known.fields_of-node.is
        known.fields_of-node-links.is
    , λ es i at.
        at_next {NT} known.args.self.old.node known.args.self.old.last es i {NREAD}
          known.fields_of-node-links.previous known.fields_of-node-links.next at {NREAL}
          known.get_at-node.ensures.value known.fields_of-node.is known.fields_of-node-links.is )''')
ans('@impl-Words-a-V-next-loop-at-preserved', f'''    let real = not_null_of known.is_null-2.result known.loop-at.at known.is_null-2.ensures.value known.if-not-is_null.is in
    ( in_list_next {NL} known.loop-at.at known.is_null-2.result
        known.get_at-at.result.now known.fields_of-value-2.links known.fields_of-value-2.value
        known.fields_of-value-links.previous known.fields_of-value-links.next known.loop-at.invariant.0
        known.is_null-2.ensures.value known.if-not-is_null.is known.get_at-at.ensures.value known.fields_of-value-2.is
        known.fields_of-value-links.is
    , λ es i at.
        let (v, k, valued, _) =
            at_valued {NT} known.loop-at.at known.args.self.old.node es (suc i) known.get_at.result.now
              known.fields_of-value.links known.fields_of-value.value (known.loop-at.invariant.1 es i at) real
              known.get_at.ensures.value known.fields_of-value.is in
        absurd (grind only (valued, known.is_none.ensures.value, known.if-is_none.is)) )''')
ans('@impl-Words-a-V-next-returns-then-is_null-clause-step', f'''    λ es i at.
      let none_i =
          at_end {NT} known.args.self.old.node known.args.self.old.last es i at
            (null_of known.is_null.result known.args.self.old.node known.is_null.ensures.value known.if-is_null.is) in
      let (no_value, stays) = ended es i none_i in
      let there =
          subst (λ (j : ℕ). IsAtEntry {NT} known.args.self.old.node known.args.self.old.last es j) (sym stays) at in
      (sym no_value, grind only (known.end-self, there))''')
ans('@impl-Words-a-V-next-returns-clause-step', f'''    λ es i at.
      let (v, k, valued, entry_i) =
          at_valued {NT} known.args.self.old.node known.args.self.old.last es i {NREAD} at {NREAL}
            known.get_at-node.ensures.value known.fields_of-node.is in
      let (value_is, moves) = stepped es i k v entry_i in
      let there =
          subst (λ (j : ℕ). IsAtEntry {NT} known.loop-at.at known.args.self.old.node es j) (sym moves)
            (known.loop-at.invariant.1 es i at) in
      (grind only (known.as_ref-value.ensures.value, valued, value_is), grind only (known.end-self, there))''')
KEYHELD='''    let h = heap known.args.self.now.tree.now.nodes in
    let held : Held known.args.self.now.tree.now.nodes known.loop-at.at =
        elim known.loop-at.invariant.0 [
          | inl null ↦
              absurd
                (not_null_of known.is_null.result known.loop-at.at known.is_null.ensures.value known.loop-at-test.is
                  null)
          | inr it ↦ it
        ] in
    let (apart, (key, shape), _, _, _) =
        held_tree known.args.self.now.tree.now.root known.args.self.now.tree.now.first_word known.args.self.now.tree.now.size
          known.args.self.now.tree.now.nodes known.ranges.self-tree-invariant.shaped known.loop-at.at held in
    let found = held_found known.args.self.now.tree.now.nodes apart known.loop-at.at held.0 held.1 in
    elim (parent_maybe h (known.args.self.now.tree.now.root, key, shape) known.loop-at.at known.fields_of-value.value found
          (read_at known.args.self.now.tree.now.nodes known.loop-at.at found known.get_at-node.result.now known.get_at-node.ensures.value
            known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is)) [
      | inl null ↦ inl null
      | inr above ↦ inr (found_held known.args.self.now.tree.now.nodes known.fields_of-value.value.parent above)
    ]
'''
KT='known.args.self.now.tree.now.nodes'
KLETS,KELIM=KEYHELD.split("    elim (parent_maybe",1)
ans('@impl-Words-a-V-key-loop-at-preserved', KLETS+f"    let kept : MaybeHeld {KT} known.fields_of-value.value.parent =\n        elim (parent_maybe"+KELIM.rstrip().replace("\n","\n    ")+" in\n"+f'''    let (e, e_found, e_is) = found in
    let read =
        read_at {KT} known.loop-at.at found known.get_at-node.result.now known.get_at-node.ensures.value
          known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is e e_found in
    let real = not_null_of known.is_null.result known.loop-at.at known.is_null.ensures.value known.loop-at-test.is in
    let step =
        climb_step h known.args.self.now.last known.loop-at.at known.loop-at.edges known.as_slice.result e
          known.loop-at.invariant.1 real e_found (grind only (known.as_slice.ensures.value, read)) in
    ( kept
    , subst (λ (l : _). IsClimbing h known.args.self.now.last known.fields_of-value.value.parent l)
        (sym known.push.ensures.value)
        (subst (λ (n : _). IsClimbing h known.args.self.now.last n.parent (known.loop-at.edges ++ [ known.as_slice.result ]))
          read step) )''')
ans('@impl-Words-a-V-key-loop-at-init', f'''    ( known.ranges.self-invariant.at_word.1
    , subst (λ (l : _). IsClimbing (heap {KT}) known.args.self.now.last known.args.self.now.last l)
        (sym known.new-edges.ensures.value) (climb_start (heap {KT}) known.args.self.now.last) )''')
ans('@impl-Words-a-V-key-loop-i-preserved', """    let (inside, key_is) = known.loop-i.invariant in
    let at_i : get_elem? known.loop-at.edges known.i.result ≡ some known.element-value.value =
        grind only (known.element-value.is, known.deref.ensures.value) in
    let more = joined_drop known.loop-at.edges known.i.result known.element-value.value at_i in
    let down : suc known.i.result ≡ known.loop-i.i = omega only (known.i.is, known.loop-i-test.is) in
    ( omega only (inside, down)
    , grind only (known.extend_from_copies.ensures.value, key_is, more, down) )""")
ans('@impl-Words-a-V-key-returns-clause-named', f"""    λ es i at.
      let named =
          key_named known.args.self.now.tree.now.root known.args.self.now.tree.now.first_word {KT}
            known.args.self.now.node known.args.self.now.last known.loop-at.at es i known.loop-at.edges at
            known.loop-at.invariant.1
            (null_of known.is_null.result known.loop-at.at known.is_null.ensures.value known.loop-at-test.is) in
      let done : known.loop-i.i ≡ 0 = omega only known.loop-i-test.is in
      grind only (named, known.loop-i.invariant.1, done)""")
# `len` and `is_empty` (layer 6): `size` is the number of entries.
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Count use size_counted
from RattleGenerated.Prelude use eqb
'''
SIZED='''      let sized =
          size_counted known.args.self.now.root known.args.self.now.first_word known.args.self.now.size
            known.args.self.now.nodes es known.ranges.self-invariant.shaped stands in
'''
ans('@impl-FlashRadixTree-V-len-returns-clause-counted', "    λ es stands.\n"+SIZED+"      sized")
ans('@impl-FlashRadixTree-V-is_empty-returns-clause-counted', "    λ es stands.\n"+SIZED+"      ap (λ (n : ℕ). eqb n 0) sized")
