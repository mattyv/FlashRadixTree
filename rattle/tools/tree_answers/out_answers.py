# `erase` on the entries (layer 6). Uses erase_answers.py's names, so it runs right after it.
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Out use
    erase_out, lacks_empty, leaf_out, seeks_missed, seeks_off, seeks_unvalued, sought_start, stands_to, unmark_out
from Rattle.flash_radix_tree.specs.Tree use IsSought
'''
OU8='(cmp-scalars-impl-PartialEq-for-u8-eq {𝓁})'
REM_='known.loop-current.remaining.now'; KEY_='known.args.key.now'
SOUGHT='known.loop-current.invariant.1'
def out(lacks):
    # a return of `false`: no entry has the word
    return f'''erase_out {R} {F0} {A0} es {KEY_} rep
          (λ stands.
{lacks})'''
def both(name, pre, lacks):
    o=out(lacks)
    ans(E+name+'-clause-gone', pre+f"    λ es rep.\n      let (same, _) =\n        {o} in\n      grind only (known.end-self, same)")
    ans(E+name+'-clause-told', pre+f"    λ es rep.\n      let (_, told) =\n        {o} in\n      told")
both('returns-then-is_null', '', f'''            elim known.after-if-is_empty-2.branch [
              | inl way ↦
                  lacks_empty {R} {F0} {A0} es {KEY_}
                    (grind only (known.is_empty.ensures.value, way.if-is_empty.is)) stands
              | inr way ↦
                  let (key, _, shape, _, _, _, _, _, _, _) = stands in
                  let (re, r_found, _) = root_found (heap {A0}) {R} key shape in
                  absurd
                    (found_real (heap {A0}) {R} key shape {R}.address re r_found
                      (null_of way.is_null.result {R} way.is_null.ensures.value way.if-is_null.is))
            ]''')
ans(E+'loop-current-init', HEAD.replace("    let inv = known.loop-current.invariant.0 in\n","")+f'''    ( (root_found (heap {A0}) {R} key shape, inl refl)
    , sought_start {R} {F0} {A0} {KEY_} )''')
# In the loop's body.
OREAD=HEAD+f'''    let read =
        read_at {A0} {CUR} inv.0 known.get_at.result.now known.get_at.ensures.value known.fields_of-value.links
          known.fields_of-value.value known.fields_of-value.is in
'''
OGOT=OREAD+f'''    let child = known.in-Some.field-0.now in
    let got : lookup (nat_cmp known.element-remaining.value) (entries known.fields_of-value.value.children) ≡ some child =
        grind only (known.get.ensures.value, known.in-Some.is) in
    let (k, ok, ties) =
        got_child (heap {A0}) ({R}, key, shape) {CUR} known.fields_of-value.value inv.0 read _ known.get.result
          known.in-Some.field-0 known.get.ensures.value known.in-Some.is in
    let kid : ChildOk (heap {A0}) {CUR}.address known.element-remaining.value child =
        subst (λ (b : ℕ). ChildOk (heap {A0}) {CUR}.address b child) (tied known.element-remaining.value k ties) ok in
    let read_child =
        read_at {A0} child (child_found (heap {A0}) {CUR}.address k child ok) known.get_at-then-not-is_empty.result.now
          known.get_at-then-not-is_empty.ensures.value known.fields_of-value-2.links known.fields_of-value-2.value
          known.fields_of-value-2.is in
'''
both('returns-in-None', OREAD, f'''            seeks_missed {R} {F0} {A0} es {CUR} {KEY_} {REM_} known.element-remaining.value ({SOUGHT} es stands) inv.0
              known.element-remaining.is known.fields_of-value.value read
              (grind only (known.get.ensures.value, known.in-None.is))''')
both('returns-then-not-starts_with', OGOT, f'''            seeks_off {R} {F0} {A0} es {CUR} child {KEY_} {REM_} known.element-remaining.value ({SOUGHT} es stands) inv.0
              known.element-remaining.is known.fields_of-value.value read got
              (λ e at_e rest left.
                let same = read_child e at_e in
                let starts = starts_joined {OU8} (λ x. grind) known.fields_of-value-2.value.prefix rest in
                absurd
                  (grind only
                    ( starts, left, same, known.starts_with.ensures.value, known.if-not-starts_with.is
                    , known.as_slice-edge.ensures.value )))''')
# The loop's step: the old answer's first half, and the walk on the entries.
old=[b for g,b in answers if g==E+'loop-current-preserved'][0]
answers[:]=[(g,b) for g,b in answers if g!=E+'loop-current-preserved']
ONEW='known.index-remaining.result.now'
ans(E+'loop-current-preserved', OGOT+f'''    let (ce, c_found, c_is, c_parent, _) = ok in
    let starts :
        list_eq {OU8} known.fields_of-value-2.value.prefix
          (take (length known.fields_of-value-2.value.prefix) {REM_}) ≡ true =
        grind only (known.starts_with.ensures.value, known.if-not-starts_with.is, known.as_slice-edge.ensures.value) in
    let split = starts_split {OU8} (λ x y is. grind only is) known.fields_of-value-2.value.prefix {REM_} starts in
    let rest : {REM_} ≡ known.fields_of-value-2.value.prefix ++ {ONEW} =
        grind only
          ( split, known.index-remaining.ensures.value, known.len-edge_len.ensures.value
          , known.as_slice-edge.ensures.value ) in
    ( ((ce, c_found, c_is), inr (inv.0, λ e at_e. grind only (at_e, c_found, c_parent)))
    , λ es stands.
        (seeks_child {R} {F0} {A0} es {CUR} child {KEY_} {REM_} {ONEW} known.element-remaining.value
          ({SOUGHT} es stands) inv.0 known.element-remaining.is known.fields_of-value.value read got kid
          known.fields_of-value-2.value read_child rest).0 )''')
OEND=f'''    let real = found_real (heap {A0}) {R} key shape {CUR}.address inv.0.0 inv.0.1 in
    let at_end : length {REM_} ≡ 0 =
        elim known.not-then-not-is_null.branch [
          | inl way ↦
              absurd (real (null_of known.is_null-2.result {CUR} known.is_null-2.ensures.value way.if-not-is_null.is))
          | inr way ↦ grind only (way.is_empty-then-not-is_null.ensures.value, way.if-not-is_empty.is)
        ] in
'''
both('returns-then-is_none', HEAD+OEND, f'''            elim known.after-if-is_null-2.branch [
              | inl way ↦
                  absurd (real (null_of known.is_null-3.result {CUR} known.is_null-3.ensures.value way.if-is_null-2.is))
              | inr way ↦
                  let read =
                      read_at {A0} {CUR} inv.0 way.get_at-else-is_null.result.now way.get_at-else-is_null.ensures.value
                        way.fields_of-value.links way.fields_of-value.value way.fields_of-value.is in
                  seeks_unvalued {R} {F0} {A0} es {CUR} {KEY_} {REM_} ({SOUGHT} es stands) at_end inv.0.0 inv.0.1
                    (grind only (read inv.0.0 inv.0.1, way.is_none.ensures.value, way.if-is_none.is))
            ]''')
ans(E+'prove-2', UNM.split("    let (n, is, state) =")[0]+f'''    λ es stands.
      unmark_out {R} {F0} {F1} {A0} {N1} {N2} {CUR} put.result.old put.result.new known.fields_of-value-2.links
        known.fields_of-value-2.value _ es {KEY_} {REM_} ({SOUGHT} es stands) at_end inv.0 has_value same1
        known.unlink_word.ensures.apart known.unlink_word.ensures.unlinked w known.fields_of-value-2.is known.end-value
        refl refl refl refl''')
ans(E+'prove-then-children-eq0-2', LEAF()+f'''    let rm =
        removed {N3} {N4} {CUR} known.remove_at-_leaf.result held3 known.remove_at-_leaf.ensures.value
          known.remove_at-_leaf.ensures.rest in
    λ es stands.
      let (st, hit) = known.prove-2 es stands in
      ( leaf_out {R} {F1} ({S1}) {N2} {N3} {N4} {CUR} {PAR} put3.result.old put3.result.new known.remove_at-_leaf.result
          known.fields_of-value-5.links known.fields_of-value-5.value _ known.first-first.result _ known.prove
          known.prove-then-children-eq0 w3 known.fields_of-value-5.is known.end-value-2 refl refl refl
          known.remove.ensures.removes.1 rm st
      , hit )''')
# The last return: the leaf was pruned (and its parent perhaps merged with its only child), or the node was merged.
def gone_tree():
    return f'''    λ es rep.
      elim rep [
        | inl cleared ↦
            absurd (not_null_of known.is_null.result {R} known.is_null.ensures.value known.if-is_null.is cleared.0)
        | inr stands ↦
            let fit =
                λ (first : Pointer) (ms : {NODES}) (same_first : {OUT_F} ≡ first) (same_nodes : {OUT_N} ≡ ms)
                  (it : Stands {R} first ms _).
                  stands_to {R} {OUT_F} first {OUT_N} ms _ same_first same_nodes it in
            let at_end : Stands {R} {OUT_F} {OUT_N} _ =
                elim known.if-children-eq0.branch [
                  | inl way ↦
                      let (st, _) = way.prove-then-children-eq0-2 es stands in
                      elim way.if-not-eq.branch [
                        | inl r ↦
'''+'\n'.join('    '*5+l for l in PRUNED('way','r').splitlines())+f'''
                            elim r.after-if-is_none.branch [
                              | inl q ↦
                                  fit q.borrow-absorb_only_child-then-len-eq1.new q.borrow-absorb_only_child.new
                                    (way.self-first_word-is ∙ r.self-first_word-is ∙ q.self-first_word-is)
                                    (way.self-nodes-is ∙ r.self-nodes-is ∙ q.self-nodes-is)
                                    (q.absorb_only_child.ensures.same {R} ({S1}) _
                                      ({LONE_PAR('way','r','q')})
                                      st)
                              | inr q ↦
                                  fit {F1} way.borrow-remove_at.new
                                    (way.self-first_word-is ∙ r.self-first_word-is ∙ q.self-first_word-is)
                                    (way.self-nodes-is ∙ r.self-nodes-is ∙ q.self-nodes-is) st
                            ]
                        | inr r ↦
                            fit {F1} way.borrow-remove_at.new (way.self-first_word-is ∙ r.self-first_word-is)
                              (way.self-nodes-is ∙ r.self-nodes-is) st
                      ]
                  | inr way ↦
                      fit way.borrow-absorb_only_child-else-children-eq0-2.new
                        way.borrow-absorb_only_child-else-children-eq0.new way.self-first_word-is way.self-nodes-is
                        (way.absorb_only_child-else-children-eq0.ensures.same {R} ({S1}) _
                          ({LONE_CUR()})
                          (known.prove-2 es stands).0)
                ] in
            inr (grind only (known.end-self, at_end))
      ]'''
ans(E+'returns-clause-gone', FACTS()+READ3()+gone_tree())
