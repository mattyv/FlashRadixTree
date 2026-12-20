# `insert` on the entries (layer 6): the loop keeps `IsPutting`, and the three claims before `link_word`.
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Put use
    ended_in, ended_out, leaf_put, mark_put, not_start_differs, not_start_short, putting_seeks, putting_start, seeks_child, split_put, stands_as, whole_edge
'''
EXTRA_IMPORTS+='''from Rattle.core.specs.Lemmas.Unsafe.Elements use take_next
from native.List use take
'''
ans('loop-remaining-init', """    let tree =
        rooted_tree known.args.self.old.root known.args.self.old.first_word known.args.self.old.size
          known.args.self.old.nodes known.ranges.self-invariant.shaped known.requires.rooted in
    let (_, (key, shape), _, _, _) = tree in
    ( inl
        ( tree
        , root_found (heap known.args.self.old.nodes) known.args.self.old.root key shape
        , known.null_mut-inserted.ensures.value
        , λ is. absurd (grind only is) )
    , putting_start known.args.self.old.root known.args.self.old.first_word known.args.self.old.nodes
        known.args.self.old.root _ known.null_mut-inserted.result known.args.key.now known.args.value refl refl
        known.null_mut-inserted.ensures.value )""")
ans('loop-common-preserved', f"""    let rem_at = known.element-remaining-2.is in
    let edge_at = known.element-edge.is in
    let edge = known.as_slice-edge.result.now in
    ( grind only (at_bound {REM} {COMMON} rem_at, known.common.is)
    , grind only (at_bound edge {COMMON} edge_at, known.common.is)
    , grind only
        ( take_next {REM} {COMMON} rem_at, take_next edge {COMMON} edge_at, known.loop-common.invariant.2
        , known.if-remaining-edge.is, known.common.is ) )""")

PUTARGS=f"known.args.self.old.root known.args.self.old.first_word known.loop-remaining.self-first_word known.args.self.old.nodes {MS} {CUR} known.loop-remaining.value known.loop-remaining.inserted known.args.key.now {REM} known.args.value known.element-remaining.value"
SEEKS=f"""      let (value_is, seeks) =
          putting_seeks {PUTARGS}
            known.loop-remaining.invariant.1 known.element-remaining.is es stands in
"""
ans('prove-in-None-2', LEAF1+f"""    let read =
        read_at {MS} {CUR} found known.get_at.result.now known.get_at.ensures.value
          known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is in
    let missed =
        copied_none known.get.result known.copied-found.result _ known.get.ensures.value
          known.copied-found.ensures.value known.in-None.is in
    let put = known.get_mut_at-in-None in
    let w =
        wrote {MS1} known.borrow-get_mut_at-in-None.new {CUR} put.result.old put.result.new held1
          put.ensures.value put.ensures.writes_back in
    λ es stands.
"""+SEEKS+f"""      leaf_put known.args.self.old.root known.loop-remaining.self-first_word {MS} {MS1}
        known.borrow-get_mut_at-in-None.new {CUR} {LEAF} known.element-remaining.value known.tree_node-in-None.result
        put.result.old put.result.new known.fields_of-value-2.links known.fields_of-value-2.value
        known.borrow-insert-in-None-2.new known.take.result known.from-in-None.result known.args.value es
        known.args.key.now {REM} apart seeks found a known.tree_node-in-None.ensures.value
        (grind only (value_is, known.take.ensures.value))
        (grind only (known.from-in-None.ensures.value, known.element-remaining.is))
        (grind only known.from-in-None.ensures.value) w known.fields_of-value-2.is
        known.end-value known.insert-in-None.ensures.value.1
        (λ e at_e. grind only (read e at_e, missed))""")
ans('prove-then-is_none-2', MARK+R2+R3+f"""    λ es stands.
"""+SEEKS+f"""      mark_put known.args.self.old.root known.loop-remaining.self-first_word {MS}
        known.borrow-get_mut_at-then-is_none.new {CUR} {CHILD} mark.result.old mark.result.new
        known.fields_of-value-5.links known.fields_of-value-5.value known.take-value.result known.args.value es
        known.args.key.now {REM} known.element-remaining.value tree.0 seeks found known.element-remaining.is
        known.fields_of-value.value read got kid w known.fields_of-value-5.is known.end-value
        (grind only (old, at_child, read_4, seen_none, known.fields_of-value-5.is))
        (grind only (value_is, known.take-value.ensures.value))
        (let all_rem : {COMMON} ≡ length {REM} =
             grind only (known.if-whole-else-common-edge_len.is, known.whole.is, known.len-in-Some.ensures.value) in
         let all_edge : {COMMON} ≡ length che.value.prefix =
             grind only
               ( known.if-common-edge_len-in-Some.is, known.len-edge_len.ensures.value, read_2, read_3
               , known.as_slice-edge.ensures.value, known.loop-common.invariant.1 ) in
         let same =
             whole_edge {REM} che.value.prefix {COMMON} all_rem all_edge
               (grind only (known.loop-common.invariant.2, known.as_slice-edge.ensures.value, read_3)) in
         grind only (same, old, at_child, known.fields_of-value-5.is))""")
# The split's claim shares the preamble of layer 5's `prove` answer (all that comes before `split_done`).
SPLIT_PRE=[b for g,b in answers if g=='prove'][0].split("    split_done ")[0]
ans('prove-then-common-edge_len', SPLIT_PRE+f"""    let read =
        read_at {MS} {CUR} found known.get_at.result.now known.get_at.ensures.value
          known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is in
    λ es stands.
"""+SEEKS+f"""      split_put known.args.self.old.root known.loop-remaining.self-first_word {MS} {M1} {M2}
        {M3} {M4} {M5} {CUR} {CHILD} {U} known.element-remaining.value known.first-adopted.result {COMMON}
        known.whole.result known.args.key.now {REM} {N} g2.result.old g2.result.new g3.result.old g3.result.new
        g4.result.old g4.result.new g5.result.old g5.result.new known.fields_of-value-5.links
        known.fields_of-value-6.links known.fields_of-value-7.links known.fields_of-value-8.links
        known.fields_of-value-5.value known.fields_of-value-6.value known.fields_of-value-7.value
        known.fields_of-value-8.value known.borrow-insert-then-common-edge_len.new
        known.borrow-insert-then-common-edge_len-2.new known.if-whole.upper_value known.from.result
        known.from-then-common-edge_len.result known.args.value es tree.0 seeks found kid member a
        known.tree_node.ensures.value w2 known.fields_of-value-5.is known.end-value known.insert.ensures.value.1 w3
        known.fields_of-value-6.is known.end-value-2 w4 known.fields_of-value-7.is known.end-value-3 w5
        known.fields_of-value-8.is known.end-value-4 known.insert-then-common-edge_len.ensures.value.1
        (λ e at_e.
          let same : e ≡ che = grind only (at_e, at_child) in
          ( grind only
              ( same, read_4, known.from.ensures.value, known.index.ensures.value
              , known.as_slice-edge-then-common-edge_len.ensures.value )
          , grind only (same, suffix_is)
          , grind only (same, adopted_is) ))
        some_common known.element-remaining.is known.fields_of-value.value read got
        (λ e at_e.
          let same : e ≡ che = grind only (at_e, at_child) in
          grind only (same, known.loop-common.invariant.2, known.as_slice-edge.ensures.value, read_3))
        (λ e at_e rest starts.
          let same : e ≡ che = grind only (at_e, at_child) in
          elim known.not-then-common-len.branch [
            | inl way ↦
                not_start_short {REM} e.value.prefix rest
                  (grind only
                    ( same, way.if-common-len.is, known.len.ensures.value, known.loop-common.invariant.0
                    , known.if-common-edge_len-in-Some.is, known.len-edge_len.ensures.value, read_2 ))
                  starts
            | inr later ↦
                elim later [
                  | inl way ↦
                      absurd (omega only (way.if-common-edge_len.is, known.if-common-edge_len-in-Some.is))
                  | inr way ↦
                      not_start_differs {REM} e.value.prefix rest {COMMON} way.element-remaining-2.value
                        way.element-edge.value way.element-remaining-2.is
                        (grind only (same, way.element-edge.is, known.as_slice-edge.ensures.value, read_3))
                        (λ eq. way.if-remaining-edge.is (grind only eq)) starts
                ]
          ])
        (λ is_whole.
          ( elim known.if-whole.branch [
              | inl way ↦ grind only (way.upper_value-is, way.take-upper_value.ensures.value, value_is)
              | inr way ↦ absurd (grind only (is_whole, way.if-whole.is))
            ]
          , grind only (is_whole, known.whole.is, known.len-in-Some.ensures.value) ))
        (λ not_whole.
          elim known.if-whole.branch [
            | inl way ↦ absurd (grind only (not_whole, way.if-whole.is))
            | inr way ↦ way.upper_value-is
          ])""")

EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Find use empty_if_short
'''
ENDARGS=f"known.args.self.old.root known.args.self.old.first_word known.loop-remaining.self-first_word known.args.self.old.nodes {MS} {CUR} known.loop-remaining.value known.loop-remaining.inserted known.args.key.now {REM} known.args.value known.loop-remaining.invariant.1 (empty_if_short {REM} (grind only (known.is_empty.ensures.value, known.loop-remaining-test.is)))"
OUT=f"(ended_out {ENDARGS} (null_of known.is_null.result known.loop-remaining.inserted known.is_null.ensures.value known.if-is_null.is) es stands)"
ans('returns-then-is_null-clause-put', f"    λ es stands. grind only (known.end-self, {OUT}.0)")
ans('returns-then-is_null-clause-told', f"    λ es stands. grind only ({OUT}.1)")
IN_=f"(ended_in {ENDARGS} (λ null. absurd (grind only (null, known.is_null.ensures.value, known.if-is_null.is))) es stands)"
ans('returns-clause-put', f"    λ es stands. grind only (known.end-self, known.apart-2.ensures.same, {IN_}.0)")
ans('returns-clause-told', f"    λ es stands. grind only ({IN_}.1)")

# `insert`: the tree that `insert_rooted` is given stands for the same entries, whether or not the root was made here.
IR='known.args.self.old.root'; IF='known.args.self.old.first_word'; IS='known.args.self.old.size'; IN='known.args.self.old.nodes'
ROOTED=f"""    let stands' : Stands known.if-is_null.self-root {IF} known.if-is_null.self-nodes es =
        elim known.if-is_null.branch [
          | inl way ↦
              let (_, no_first, no_size, empty) =
                  unrooted {IR} {IF} {IS} {IN} known.ranges.self-invariant.shaped
                    (null_of known.is_null.result {IR} known.is_null.ensures.value way.if-is_null.is) in
              let root = way.insert-root.result in
              let is : way.borrow-apart.new ≡ [ entry root way.tree_node.result ] =
                  grind only (way.apart.ensures.same, way.insert-root.ensures.value, empty) in
              let real : root.address ≢ 0 =
                  (subst (λ (ms : _). AreReal ms) (sym way.apart.ensures.same ∙ is) way.apart.ensures.real).0 in
              elim rep [
                | inl cleared ↦
                    stands_as known.if-is_null.self-root root {IF} known.if-is_null.self-nodes
                      [ entry root way.tree_node.result ] es [] way.self-root-is (way.self-nodes-is ∙ is) cleared.3
                      (stands_new root {IF} way.tree_node.result way.new.result way.null_mut.result real
                        (grind only (way.tree_node.ensures.value, way.new.ensures.value)) way.new.ensures.value way.null_mut.ensures.value
                        no_first)
                | inr stands ↦
                    let (key, _, shape, _, _, _, _, _, _, _) = stands in
                    let (re, found, _) = root_found (heap {IN}) {IR} key shape in
                    absurd (grind only (found, empty))
              ]
          | inr way ↦
              elim rep [
                | inl cleared ↦ absurd (grind only (cleared.0, known.is_null.ensures.value, way.if-is_null.is))
                | inr stands ↦
                    stands_as known.if-is_null.self-root {IR} {IF} known.if-is_null.self-nodes {IN} es es
                      way.self-root-is way.self-nodes-is refl stands
              ]
        ] in
"""
ans('@impl-FlashRadixTree-V-2-insert-returns-clause-put', "    λ es rep.\n"+ROOTED.replace("\n    ","\n  ")[2:].replace("    let stands'","  let stands'") if False else "    λ es rep.\n"+ROOTED+"    inr (grind only (known.end-self, known.insert_rooted.ensures.put es stands'))")
ans('@impl-FlashRadixTree-V-2-insert-returns-clause-told', "    λ es rep.\n"+ROOTED+"    known.insert_rooted.ensures.told es stands'")
