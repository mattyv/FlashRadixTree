EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Erase use
    erasing_word, leaf_gone, pruned_found, pruned_lone, pruned_tree, unmarked, unmarked_found, unmarked_lone,
    unmarked_tree
from Rattle.flash_radix_tree.crate.proofs.Shape use found_real
from Rattle.flash_radix_tree.specs.Tree use IsPruned, IsUnmarked
from std.Path use ap
'''
E='@impl-FlashRadixTree-V-2-erase-'
A0='known.args.self.old.nodes'; R='known.args.self.old.root'; F0='known.args.self.old.first_word'; SZ='known.args.self.old.size'
CUR='known.loop-current.current'; PAR='known.loop-current.parent'
N1='known.borrow-unlink_word.new'; F1='known.borrow-unlink_word-2.new'; N2='known.borrow-get_mut_at.new'
NODES='List (Entry (Node Links (TreeNode generics.V.Value)))'
ENT='Entry (TreeNode generics.V.Value)'
HEAD=f'''    let tree = rooted_tree {R} known.args.self.old.first_word known.args.self.old.size {A0} known.ranges.self-invariant.shaped
          (not_null_of known.is_null.result {R} known.is_null.ensures.value known.if-is_null.is) in
    let (_, (key, shape), _, _, _) = tree in
    let inv = known.loop-current.invariant.0 in
'''
CHILD=HEAD+f'''    let (k, ok, _) =
        got_child (heap {A0}) ({R}, key, shape) {CUR} known.fields_of-value.value inv.0
          (read_at {A0} {CUR} inv.0 known.get_at.result.now known.get_at.ensures.value known.fields_of-value.links
            known.fields_of-value.value known.fields_of-value.is)
          _ known.get.result known.in-Some.field-0 known.get.ensures.value known.in-Some.is in
    let child = known.in-Some.field-0.now in
'''
ans(E+'get_at-requires-clause-held', f"    found_held {A0} {CUR} known.loop-current.invariant.0.0")
ans(E+'get_at-then-not-is_empty-requires-clause-held', CHILD+f"    found_held {A0} child (child_found (heap {A0}) {CUR}.address k child ok)")
ans(E+'loop-current-preserved', CHILD+f'''    let (ce, c_found, c_is, c_parent, _) = ok in
    ((ce, c_found, c_is), inr (inv.0, λ e at_e. grind only (at_e, c_found, c_parent)))''')
ans(E+'get_at-else-is_null-requires-clause-held', f"    found_held {A0} {CUR} known.loop-current.invariant.0.0")
WORD=HEAD+f'''    let read =
        read_at {A0} {CUR} inv.0 known.get_at-else-is_null.result.now known.get_at-else-is_null.ensures.value
          known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is in
    let has_value : (e : {ENT}) → heap {A0} {CUR}.address ≡ some e → e.value.value ≢ none =
        λ e at_e. grind only (read e at_e, known.is_none.ensures.value, known.if-is_none.is) in
'''
ans(E+'unlink_word-requires-clause-listed', WORD+f"    erasing_word {R} {F0} {SZ} {A0} {CUR} tree inv.0 has_value")
HELD1=f'''    let same1 = values_same {A0} {N1} known.unlink_word.ensures.kept in
    let held1 =
        found_held {N1} {CUR}
          (inv.0.0, ap (λ (vs : List ({ENT})). find vs {CUR}.address) same1 ∙ inv.0.1, inv.0.2) in
'''
ans(E+'get_mut_at-requires-clause-held', HEAD+HELD1+"    held1")
UNM=WORD+HELD1+f'''    let real = found_real (heap {A0}) {R} key shape {CUR}.address inv.0.0 inv.0.1 in
    let at_end : length known.loop-current.remaining.now ≡ 0 =
        elim known.not-then-not-is_null.branch [
          | inl way ↦
              absurd (real (null_of known.is_null-2.result {CUR} known.is_null-2.ensures.value way.if-not-is_null.is))
          | inr way ↦ grind only (way.is_empty-then-not-is_null.ensures.value, way.if-not-is_empty.is)
        ] in
    let has_key : 0 < length known.args.key.now = grind only (known.is_empty.ensures.value, known.if-is_empty.is) in
    let put = known.get_mut_at in
    let w = wrote {N1} {N2} {CUR} put.result.old put.result.new held1 put.ensures.value put.ensures.writes_back in
    let (n, is, state) =
        unmarked {R} {F0} {F1} {SZ} {A0} {N1} {N2} {CUR} {PAR} known.args.key.now known.loop-current.remaining.now
          put.result.old put.result.new known.fields_of-value-2.links known.fields_of-value-2.value _ tree inv has_key
          at_end has_value same1 known.unlink_word.ensures.apart known.unlink_word.ensures.unlinked w
          known.fields_of-value-2.is known.end-value refl refl refl refl in
'''
ans(E+'overflow_sub-size', UNM+"    omega only is")
ans(E+'prove', UNM+f'''    let less : n ≡ {SZ} - 1 = omega only is in
    subst (λ (m : ℕ). IsUnmarked {R} {F1} m {N2} {CUR} {PAR}) less state''')
S1=f'{SZ} - 1'
def FACTS(k='known'):
    return f'''    let (apart2, found_cur, found_par, has_edge) = unmarked_found {R} {F1} ({S1}) {N2} {CUR} {PAR} {k}.prove in
'''
def READ3(k='known'):
    return f'''    let read3 =
        read_at {N2} {CUR} found_cur {k}.get_at-2.result.now {k}.get_at-2.ensures.value {k}.fields_of-value-3.links
          {k}.fields_of-value-3.value {k}.fields_of-value-3.is in
    let kids : (e : {ENT}) → heap {N2} {CUR}.address ≡ some e
        → length (entries e.value.children) ≡ {k}.len-children.result =
        λ e at_e. grind only (read3 e at_e, {k}.len-children.ensures.value) in
'''
ans(E+'get_at-2-requires-clause-held', FACTS()+f"    found_held {N2} {CUR} found_cur")
ans(E+'invariant_of-self', FACTS()+READ3()+f'''    record {{
      shaped =
          inr
            (unmarked_tree {R} {F1} ({S1}) {N2} {CUR} {PAR} known.prove
              (λ e at_e. omega only (kids e at_e, known.if-children-gt1.is)));
    }}''')
ans(E+'get_at-then-children-eq0-requires-clause-held', FACTS()+f"    found_held {N2} {CUR} found_cur")
def READ4(w='known'):
    return f'''    let read4 =
        read_at {N2} {CUR} found_cur {w}.get_at-then-children-eq0.result.now
          {w}.get_at-then-children-eq0.ensures.value {w}.fields_of-value-4.links {w}.fields_of-value-4.value
          {w}.fields_of-value-4.is in
'''
ans(E+'first-first-requires', FACTS()+READ4()+f'''    let (e, at_e, _) = found_cur in
    let same = read4 e at_e in
    let has = has_edge e at_e in
    grind only (same, has)''')
ans(E+'get_mut_at-then-children-eq0-requires-clause-held', FACTS()+f"    found_held {N2} {PAR} found_par")
def LEAF(w='known'):
    N3=f'{w}.borrow-get_mut_at-then-children-eq0.new'
    return FACTS()+f'''    let put3 = {w}.get_mut_at-then-children-eq0 in
    let w3 =
        wrote {N2} {N3} {PAR} put3.result.old put3.result.new (found_held {N2} {PAR} found_par) put3.ensures.value
          put3.ensures.writes_back in
    let held3 = wrote_held {N2} {N3} {PAR} put3.result.old put3.result.new w3 {CUR} (found_held {N2} {CUR} found_cur) in
'''
N3='known.borrow-get_mut_at-then-children-eq0.new'; N4='known.borrow-remove_at.new'
ans(E+'remove_at-_leaf-requires-clause-held', LEAF()+"    held3")
ans(E+'remove_at-_leaf-requires-clause-apart', LEAF()+f"    wrote_apart {N2} {N3} {PAR} put3.result.old put3.result.new apart2 w3")
ans(E+'prove-then-children-eq0', LEAF()+READ3()+READ4()+f'''    let rm =
        removed {N3} {N4} {CUR} known.remove_at-_leaf.result held3 known.remove_at-_leaf.ensures.value
          known.remove_at-_leaf.ensures.rest in
    leaf_gone {R} {F1} ({S1}) {N2} {N3} {N4} {CUR} {PAR} put3.result.old put3.result.new known.remove_at-_leaf.result
      known.fields_of-value-5.links known.fields_of-value-5.value _ known.first-first.result known.prove
      (λ e at_e.
        ( omega only (kids e at_e, known.if-children-eq0.is)
        , grind only (read4 e at_e, known.first-first.ensures.value) ))
      w3 known.fields_of-value-5.is known.end-value-2 refl refl refl known.remove.ensures.removes.1
      (grind only known.remove.ensures.gone) rm''')
def PRUNED(w='known', r='known', short=False):
    n4=f'{w}.borrow-remove_at.new'
    return f'''    let pruned = {w}.prove-then-children-eq0 in
    let (apart4, found4) = pruned_found {R} {F1} ({S1}) {n4} {PAR} pruned in
'''+('' if short else f'''    let read7 =
        read_at {n4} {PAR} found4 {r}.get_at-node.result.now {r}.get_at-node.ensures.value {r}.fields_of-value-7.links
          {r}.fields_of-value-7.value {r}.fields_of-value-7.is in
''')
def LONE_PAR(w='known', r='known', q='known'):
    n4=f'{w}.borrow-remove_at.new'
    return f'''pruned_lone {R} {F1} ({S1}) {n4} {PAR} pruned
          (λ same. absurd (grind only ({w}.eq.ensures.value, same, {r}.if-not-eq.is)))
          (λ pe at_pe.
            ( grind only (read7 pe at_pe, {r}.is_none-then-not-eq.ensures.value, {q}.if-is_none-then-not-eq.is)
            , grind only (read7 pe at_pe, {q}.len.ensures.value, {q}.if-len-eq1.is) ))'''
ans(E+'get_at-node-requires-clause-held', PRUNED(short=True)+f"    found_held {N4} {PAR} found4")
ans(E+'absorb_only_child-requires-clause-lone', PRUNED()+f'''    ( {R}
    , {S1}
    , {LONE_PAR()} )''')
def LONE_CUR():
    return f'''unmarked_lone {R} {F1} ({S1}) {N2} {CUR} {PAR} known.prove
          (λ e at_e. omega only (kids e at_e, known.if-children-gt1.is, way.if-children-eq0.is))'''
ans(E+'absorb_only_child-else-children-eq0-requires-clause-lone', FACTS()+READ3()+f'''    let way = known in
    ( {R}
    , {S1}
    , {LONE_CUR()} )''')
OUT_F='known.if-children-eq0.self-first_word'; OUT_N='known.if-children-eq0.self-nodes'
ans(E+'invariant_of-self-2', FACTS()+READ3()+f'''    let fit =
        λ (first : Pointer) (ms : {NODES}) (same_first : {OUT_F} ≡ first) (same_nodes : {OUT_N} ≡ ms)
          (it : IsTree {R} first ({S1}) ms).
          subst (λ (p : Pointer). IsTree {R} p ({S1}) {OUT_N}) (sym same_first)
            (subst (λ (l : {NODES}). IsTree {R} first ({S1}) l) (sym same_nodes) it) in
    record {{
      shaped =
          inr
          (elim known.if-children-eq0.branch [
            | inl way ↦
                elim way.if-not-eq.branch [
                  | inl r ↦
'''+'\n'.join('    '*4+l for l in PRUNED('way','r').splitlines())+f'''
                      elim r.after-if-is_none.branch [
                        | inl q ↦
                            fit q.borrow-absorb_only_child-then-len-eq1.new q.borrow-absorb_only_child.new
                              (way.self-first_word-is ∙ r.self-first_word-is ∙ q.self-first_word-is)
                              (way.self-nodes-is ∙ r.self-nodes-is ∙ q.self-nodes-is)
                              (q.absorb_only_child.ensures.whole {R} ({S1})
                                ({LONE_PAR('way','r','q')}))
                        | inr q ↦
                            fit {F1} way.borrow-remove_at.new
                              (way.self-first_word-is ∙ r.self-first_word-is ∙ q.self-first_word-is)
                              (way.self-nodes-is ∙ r.self-nodes-is ∙ q.self-nodes-is)
                              (pruned_tree {R} {F1} ({S1}) way.borrow-remove_at.new {PAR} pruned
                                (λ pe at_pe.
                                  inr
                                    (elim q.not-then-is_none-then-not-eq.branch [
                                      | inl z ↦
                                          inl
                                            (grind only
                                              ( read7 pe at_pe, r.is_none-then-not-eq.ensures.value
                                              , z.if-is_none-then-not-eq.is ))
                                      | inr z ↦
                                          inr (grind only (read7 pe at_pe, z.len.ensures.value, z.if-len-eq1.is))
                                    ])))
                      ]
                  | inr r ↦
                      fit {F1} way.borrow-remove_at.new (way.self-first_word-is ∙ r.self-first_word-is)
                        (way.self-nodes-is ∙ r.self-nodes-is)
                        (pruned_tree {R} {F1} ({S1}) way.borrow-remove_at.new {PAR} way.prove-then-children-eq0
                          (λ pe at_pe. inl (grind only (way.eq.ensures.value, r.if-not-eq.is))))
                ]
            | inr way ↦
                fit way.borrow-absorb_only_child-else-children-eq0-2.new
                  way.borrow-absorb_only_child-else-children-eq0.new way.self-first_word-is way.self-nodes-is
                  (way.absorb_only_child-else-children-eq0.ensures.whole {R} ({S1})
                    ({LONE_CUR()}))
          ]);
    }}''')
