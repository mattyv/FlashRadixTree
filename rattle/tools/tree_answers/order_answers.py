# The order of the keys (layer 6): what `_lastChild`, `_prevSibling`, `_lastInSubtree` and `_prevWordNode` promise
# of sorted maps, and `_linkWord` of the entries.
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Order use
    Climbing, before_none, before_parent, before_sibling, last_child_greatest, last_of, sibling_greatest
'''
OH="(heap known.args.nodes.now)"
OREAD="(read_at known.args.nodes.now known.loop-parent.current known.loop-parent.invariant.0 known.get_at-parent.result.now known.get_at-parent.ensures.value known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is)"
OHASP="(not_null_of known.is_null.result known.fields_of-value.value.parent known.is_null.ensures.value known.if-is_null.is)"
OSAME='''    let same : known.fields_of-value-2.value ≡ known.fields_of-value.value =
        let (e, found, _) = known.loop-parent.invariant.0 in
        sym ((read_at known.args.nodes.now known.loop-parent.current known.loop-parent.invariant.0 known.get_at.result.now known.get_at.ensures.value known.fields_of-value-2.links known.fields_of-value-2.value known.fields_of-value-2.is) e found) ∙ (read_at known.args.nodes.now known.loop-parent.current known.loop-parent.invariant.0 known.get_at-parent.result.now known.get_at-parent.ensures.value known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is) e found in
    let climbing : Climbing (heap known.args.nodes.now) known.args.node known.loop-parent.current known.fields_of-value.value known.first.result =
        ( known.loop-parent.invariant.0, (read_at known.args.nodes.now known.loop-parent.current known.loop-parent.invariant.0 known.get_at-parent.result.now known.get_at-parent.ensures.value known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is), (not_null_of known.is_null.result known.fields_of-value.value.parent known.is_null.ensures.value known.if-is_null.is)
        , subst (λ (n : _). get_elem? n.prefix 0 ≡ some known.first.result) same known.first.ensures.value
        , known.loop-parent.invariant.1, known.loop-parent.invariant.2 ) in
'''
ans('@last_child-returns-clause-greatest', '''    last_child_greatest (heap known.args.nodes.now) known.args.node known.match-last_key_value.value
      known.fields_of-value.value
      (read_at known.args.nodes.now known.args.node known.requires.held known.get_at.result.now known.get_at.ensures.value known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is)
      (elim known.match-last_key_value.branch [
        | inl way ↦
            inl
              ( way.in-Some.field-0.0.now
              , way.in-Some.field-0.1.now
              , grind only (known.last_key_value.ensures.value, way.in-Some.is)
              , way.value-is )
        | inr way ↦
            inr
              ( grind only (known.last_key_value.ensures.value, way.in-None.is)
              , grind only (way.value-is, way.null_mut.ensures.value) )
      ])''')
ans('@last_in_subtree-returns-then-is_null-clause-last', '''    last_of (heap known.args.nodes.now) known.args.node known.loop-last.node known.last_child-last.result
      known.loop-last.invariant.0 known.loop-last.invariant.2 known.last_child-last.ensures.child
      (null_of known.is_null.result known.last_child-last.result known.is_null.ensures.value known.if-is_null.is)''')
ans('@prev_sibling-returns-clause-greatest', '''    sibling_greatest (heap known.args.nodes.now) known.args.parent known.match-next_back.value known.args.key
      known.fields_of-value.value
      (read_at known.args.nodes.now known.args.parent known.requires.held known.get_at.result.now known.get_at.ensures.value known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is)
      known.range.result known.borrow-next_back.new
      (elim known.match-next_back.branch [
        | inl way ↦
            inl
              ( way.in-Some.field-0.0.now
              , way.in-Some.field-0.1.now
              , known.range.ensures.all
              , (rw way.in-Some.is at known.next_back.ensures.value).lower
              , way.value-is )
        | inr way ↦
            inr
              ( grind only (way.value-is, way.null_mut.ensures.value)
              , sym known.range.ensures.all ∙ (rw way.in-None.is at known.next_back.ensures.value).lower.0 )
      ])''')
ans('@prev_word_node-returns-then-is_null-clause-before', f'''    before_none {OH} known.args.node known.loop-parent.current known.null_mut.result known.fields_of-value.value
      known.loop-parent.invariant.0 {OREAD}
      (null_of known.is_null.result known.fields_of-value.value.parent known.is_null.ensures.value known.if-is_null.is)
      known.loop-parent.invariant.2 known.null_mut.ensures.value''')
ans('@prev_word_node-returns-then-not-is_null-clause-before', OSAME+f'''    before_sibling {OH} known.args.node known.loop-parent.current known.prev_sibling-sibling.result
      known.last_in_subtree.result known.fields_of-value.value known.first.result climbing
      known.prev_sibling-sibling.ensures.greatest
      (not_null_of known.is_null-2.result known.prev_sibling-sibling.result known.is_null-2.ensures.value known.if-not-is_null.is)
      known.last_in_subtree.ensures.below known.last_in_subtree.ensures.last''')
ans('@prev_word_node-returns-then-is_some-clause-before', OSAME+f'''    before_parent {OH} known.args.node known.loop-parent.current known.prev_sibling-sibling.result
      known.fields_of-value.value known.first.result climbing known.prev_sibling-sibling.ensures.greatest
      (null_of known.is_null-2.result known.prev_sibling-sibling.result known.is_null-2.ensures.value known.if-not-is_null.is)''')

EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Place use placed
'''
ans('@link_word-returns-clause-placed', '''    λ root es word v awaits.
      placed root known.args.first_word.old known.args.first_word.new known.args.nodes.old known.args.nodes.new
        known.args.node known.prev_word_node-prev.result es word v awaits known.prev_word_node-prev.ensures.word
        known.prev_word_node-prev.ensures.before known.link_after.ensures.kept known.link_after.ensures.linked''')
