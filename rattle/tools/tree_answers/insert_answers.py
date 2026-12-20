EXTRA_IMPORTS='''from Rattle.flash_radix_tree.crate.proofs.Put use awaits_lacks, both, moved_put, starts_edge, word_has
from Rattle.flash_radix_tree.specs.Tree use IsPutting
from std.List use ◌++◌
from RattleGenerated.Prelude use false, true
from Rattle.flash_radix_tree.specs.Tree use IsPending
from std.Option use Option
from std.List use List
from Prim.Native.Nat use ℕ
from native.List use drop
from std.Logic use ◌⊎◌
from Rattle.flash_radix_tree.crate.proofs.Grow use dropped_first
from Rattle.core.specs.Lemmas.Unsafe.Elements use at_bound
from Rattle.flash_radix_tree.crate.proofs.Bound use count_fits
from std.Option use none
from Rattle.flash_radix_tree.crate.proofs.Writes use wrote_old
from native.List use length-drop
from Rattle.flash_radix_tree.crate.proofs.Insert use copied_none, copied_some, drop_whole, linked_tree, moved, inserted_in, inserting_found, leafed, split_done, looking, marked, seeking
from Rattle.flash_radix_tree.crate.proofs.Writes use added, added_held, added_here, wrote, wrote_apart, wrote_held
'''
ans('get_at-requires-clause-held', START+f"    found_held {MS} {CUR} found")
for g in ['get_at-in-Some','get_at-in-Some-2','get_at-then-common-edge_len','get_at-then-whole']:
    ans(g+'-requires-clause-held', SOME+f"    found_held {MS} {CHILD} child_found")
def rd(n, call):
    return f'''    let read_{n} : che.value ≡ known.fields_of-value-{n}.value =
        read_at {MS} {CHILD} child_found known.{call}.result.now known.{call}.ensures.value
          known.fields_of-value-{n}.links known.fields_of-value-{n}.value known.fields_of-value-{n}.is che at_child in
'''
CHE=SOME+"    let (che, at_child, child_is) = child_found in\n"
R2=rd(2,'get_at-in-Some'); R3=rd(3,'get_at-in-Some-2'); R4=rd(4,'get_at-then-common-edge_len')
ans('in_bounds-edge', CHE+R2+R3+'''    grind only
      (read_2, read_3, known.as_slice-edge.ensures.value, known.len-edge_len.ensures.value, known.if-common-edge_len.is)''')
EDGE4='''(read_2, read_4, known.as_slice-edge-then-common-edge_len.ensures.value, known.len-edge_len.ensures.value,
       known.if-common-edge_len-in-Some.is'''
ans('index-requires', CHE+R2+R4+f'''    grind only
      {EDGE4})''')
ans('index-then-common-edge_len-requires', CHE+R2+R4+f'''    grind only
      {EDGE4})''')
ans('first-adopted-requires', CHE+R2+R4+f'''    grind only
      {EDGE4}, known.index-then-common-edge_len.ensures.value, known.from-then-common-edge_len.ensures.value,
       length-drop known.loop-common.common known.as_slice-edge-then-common-edge_len.result.now)''')

ans('get_mut_at-then-is_none-requires-clause-held', SOME+f"    found_held {MS} {CHILD} child_found")
R4W=rd(4,'get_at-then-whole')
MARK=CHE+R4W+f"""    let mark = known.get_mut_at-then-is_none in
    let w =
        wrote {MS} known.borrow-get_mut_at-then-is_none.new {CHILD} mark.result.old mark.result.new
          (found_held {MS} {CHILD} child_found) mark.ensures.value mark.ensures.writes_back in
    let seen_none : known.fields_of-value-4.value.value ≡ none =
        grind only (known.is_none.ensures.value, known.if-is_none.is) in
    let old = wrote_old {MS} known.borrow-get_mut_at-then-is_none.new {CHILD} mark.result.old mark.result.new tree.0 w in
"""
ans('prove-then-is_none', MARK+f"""    marked known.args.self.old.root known.loop-remaining.self-first_word known.args.self.old.size {MS}
      known.borrow-get_mut_at-then-is_none.new {CHILD} mark.result.old mark.result.new known.fields_of-value-5.links
      known.fields_of-value-5.value known.take-value.result tree w known.fields_of-value-5.is known.end-value
      (grind only (old, at_child, read_4, seen_none, known.fields_of-value-5.is))
      (grind only (has_value, known.take-value.ensures.value))""")

MS1='known.borrow-apart-in-None.new'
LEAF='known.insert-leaf.result'
LEAF1=START+f"""    let a =
        added {MS} known.borrow-insert-in-None.new {MS1} {LEAF} known.tree_node-in-None.result
          known.insert-leaf.ensures.value known.apart-in-None.ensures.same known.apart-in-None.ensures.apart
          known.apart-in-None.ensures.real in
    let held1 = added_held {MS} {MS1} {LEAF} known.tree_node-in-None.result a {CUR} (found_held {MS} {CUR} found) in
"""
ans('get_mut_at-in-None-requires-clause-held', LEAF1+"    held1")
ans('prove-in-None', LEAF1+f"""    let read =
        read_at {MS} {CUR} found known.get_at.result.now known.get_at.ensures.value
          known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is in
    let missed =
        copied_none known.get.result known.copied-found.result _ known.get.ensures.value
          known.copied-found.ensures.value known.in-None.is in
    let (state, has_value) =
        looking {ARGS}
          known.loop-remaining.invariant.0 known.element-remaining.is in
    let put = known.get_mut_at-in-None in
    let w =
        wrote {MS1} known.borrow-get_mut_at-in-None.new {CUR} put.result.old put.result.new held1
          put.ensures.value put.ensures.writes_back in
    leafed known.args.self.old.root known.loop-remaining.self-first_word known.args.self.old.size {MS} {MS1}
      known.borrow-get_mut_at-in-None.new {CUR} {LEAF} known.element-remaining.value known.tree_node-in-None.result
      put.result.old put.result.new known.fields_of-value-2.links known.fields_of-value-2.value
      known.borrow-insert-in-None-2.new known.take.result known.from-in-None.result state a
      known.tree_node-in-None.ensures.value (grind only (has_value, known.take.ensures.value))
      (grind only (known.from-in-None.ensures.value, known.element-remaining.is)) w known.fields_of-value-2.is
      known.end-value known.insert-in-None.ensures.value.1
      (λ e at_e. grind only (read e at_e, missed))""")

ans('overflow_add-size', f"""    let (_, _, _, _, counted) =
        inserted_in known.args.self.old.root known.loop-remaining.self-first_word known.args.self.old.size {MS} {CUR}
          known.loop-remaining.value known.loop-remaining.inserted known.loop-remaining.remaining.now
          known.loop-remaining.invariant.0 (grind only (known.is_null.ensures.value, known.if-is_null.is))
          (grind only (known.is_empty.ensures.value, known.loop-remaining-test.is)) in
    let fits =
        count_fits {MS} known.apart-2.ensures.apart known.apart-2.ensures.real known.apart-2.ensures.in_space in
    omega only (counted, fits, known.wide_words.address_space)""")

U='known.insert-upper.result'
N='known.tree_node.result'
M1='known.borrow-apart.new'; M2='known.borrow-get_mut_at.new'; M3='known.borrow-get_mut_at-then-common-edge_len.new'
M4='known.borrow-get_mut_at-then-common-edge_len-2.new'; M5='known.borrow-get_mut_at-then-common-edge_len-3.new'
SP1=SOME+f"""    let a =
        added {MS} known.borrow-insert.new {M1} {U} {N} known.insert-upper.ensures.value known.apart.ensures.same
          known.apart.ensures.apart known.apart.ensures.real in
    let held_c1 = added_held {MS} {M1} {U} {N} a {CHILD} (found_held {MS} {CHILD} child_found) in
    let held_k1 = added_held {MS} {M1} {U} {N} a {CUR} (found_held {MS} {CUR} found) in
    let g2 = known.get_mut_at in
    let w2 =
        wrote {M1} {M2} {U} g2.result.old g2.result.new (added_here {MS} {M1} {U} {N} a) g2.ensures.value
          g2.ensures.writes_back in
    let held_c2 = wrote_held {M1} {M2} {U} g2.result.old g2.result.new w2 {CHILD} held_c1 in
    let held_k2 = wrote_held {M1} {M2} {U} g2.result.old g2.result.new w2 {CUR} held_k1 in
    let apart2 = wrote_apart {M1} {M2} {U} g2.result.old g2.result.new a.1 w2 in
"""
ans('get_mut_at-then-common-edge_len-requires-clause-held', SP1+"    held_c2")
SP2=SP1+f"""    let g3 = known.get_mut_at-then-common-edge_len in
    let w3 = wrote {M2} {M3} {CHILD} g3.result.old g3.result.new held_c2 g3.ensures.value g3.ensures.writes_back in
    let held_c3 = wrote_held {M2} {M3} {CHILD} g3.result.old g3.result.new w3 {CHILD} held_c2 in
    let held_k3 = wrote_held {M2} {M3} {CHILD} g3.result.old g3.result.new w3 {CUR} held_k2 in
    let apart3 = wrote_apart {M2} {M3} {CHILD} g3.result.old g3.result.new apart2 w3 in
"""
ans('get_mut_at-then-common-edge_len-2-requires-clause-held', SP2+"    held_c3")
ans('get_mut_at-then-common-edge_len-2-requires-clause-apart', SP2+"    apart3")
SP3=SP2+f"""    let g4 = known.get_mut_at-then-common-edge_len-2 in
    let w4 = wrote {M3} {M4} {CHILD} g4.result.old g4.result.new held_c3 g4.ensures.value g4.ensures.writes_back in
    let held_k4 = wrote_held {M3} {M4} {CHILD} g4.result.old g4.result.new w4 {CUR} held_k3 in
    let apart4 = wrote_apart {M3} {M4} {CHILD} g4.result.old g4.result.new apart3 w4 in
"""
ans('get_mut_at-then-common-edge_len-3-requires-clause-held', SP3+"    held_k4")
ans('get_mut_at-then-common-edge_len-3-requires-clause-apart', SP3+"    apart4")
COMMON='known.loop-common.common'
REM='known.loop-remaining.remaining.now'
ans('prove', SP3+f"""    let g5 = known.get_mut_at-then-common-edge_len-3 in
    let w5 = wrote {M4} {M5} {CUR} g5.result.old g5.result.new held_k4 g5.ensures.value g5.ensures.writes_back in
    let (che, at_child, child_is) = child_found in
    let (_, _, _, _, child_first) = kid in
"""+R2+R3+R4+f"""    let edge = che.value.prefix in
    let has_first : 0 < length {REM} = at_bound {REM} 0 known.element-remaining.is in
    let suffix_is : known.from-then-common-edge_len.result ≡ drop {COMMON} edge =
        grind only
          ( read_4, known.from-then-common-edge_len.ensures.value, known.index-then-common-edge_len.ensures.value
          , known.as_slice-edge-then-common-edge_len.ensures.value ) in
    let adopted_is : get_elem? edge {COMMON} ≡ some known.first-adopted.result =
        grind only (suffix_is, known.first-adopted.ensures.value, dropped_first edge {COMMON}) in
    let some_common : 0 < {COMMON} =
        elim known.not-then-common-len.branch [
          | inl way ↦ omega only (way.if-common-len.is, known.len.ensures.value, has_first)
          | inr later ↦
              elim later [
                | inl way ↦
                    absurd
                      (omega only (way.if-common-edge_len.is, known.if-common-edge_len-in-Some.is))
                | inr way ↦
                    let split : ({COMMON} ≡ 0) ⊎ ({COMMON} ≢ 0) = omega in
                    elim split [
                      | inl none_yet ↦
                          absurd
                            (way.if-remaining-edge.is
                              (grind only
                                ( none_yet, way.element-remaining-2.is, way.element-edge.is
                                , known.element-remaining.is, known.as_slice-edge.ensures.value, read_3
                                , child_first )))
                      | inr some_yet ↦ omega only some_yet
                    ]
              ]
        ] in
    split_done known.args.self.old.root known.loop-remaining.self-first_word known.args.self.old.size {MS} {M1} {M2}
      {M3} {M4} {M5} {CUR} {CHILD} {U} known.element-remaining.value known.first-adopted.result {COMMON}
      known.whole.result {REM} {N} g2.result.old g2.result.new g3.result.old g3.result.new g4.result.old
      g4.result.new g5.result.old g5.result.new known.fields_of-value-5.links known.fields_of-value-6.links
      known.fields_of-value-7.links known.fields_of-value-8.links known.fields_of-value-5.value
      known.fields_of-value-6.value known.fields_of-value-7.value known.fields_of-value-8.value
      known.borrow-insert-then-common-edge_len.new known.borrow-insert-then-common-edge_len-2.new
      known.if-whole.upper_value known.from.result known.from-then-common-edge_len.result tree found kid member a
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
      some_common
      (λ is_whole.
        elim known.if-whole.branch [
          | inl way ↦ grind only (way.upper_value-is, way.take-upper_value.ensures.value, has_value)
          | inr way ↦ absurd (grind only (is_whole, way.if-whole.is))
        ])
      (λ not_whole.
        ( elim known.if-whole.branch [
            | inl way ↦ absurd (grind only (not_whole, way.if-whole.is))
            | inr way ↦ way.upper_value-is
          ]
        , elim known.not-then-common-len.branch [
            | inl way ↦
                absurd
                  (grind only
                    ( not_whole, known.whole.is, way.if-common-len.is, known.len.ensures.value
                    , known.len-in-Some.ensures.value, known.loop-common.invariant.0 ))
            | inr later ↦
                elim later [
                  | inl way ↦
                      absurd (omega only (way.if-common-edge_len.is, known.if-common-edge_len-in-Some.is))
                  | inr way ↦
                      ( way.element-remaining-2.value
                      , way.element-remaining-2.is
                      , λ same.
                          way.if-remaining-edge.is
                            (grind only
                              (same, way.element-edge.is, known.as_slice-edge.ensures.value, read_3, adopted_is)) )
                ]
          ] ))""")

ROOT='known.args.self.old.root'; FIRST='known.loop-remaining.self-first_word'; SIZE='known.args.self.old.size'
MF='known.match-found'
def mv(first, ms, cur, val, ins, rem, e1, e2, e3, e4, e5, e6, state, ind, state6):
    pad=' '*ind
    eqs=f"""{pad}    ({e1})
{pad}    ({e2})
{pad}    ({e3})
{pad}    ({e4})
{pad}    ({e5})
{pad}    ({e6})"""
    return f"""{pad}both
{pad}  (moved {ROOT} {SIZE} {MF}.self-first_word {first} {MF}.self-nodes {ms}
{pad}    {MF}.current {cur} {MF}.value {val} {MF}.inserted {ins}
{pad}    {MF}.remaining.now {rem}
{eqs}
{pad}    ({state}))
{pad}  (moved_put {ROOT} known.args.self.old.first_word known.args.self.old.nodes known.args.key.now known.args.value
{pad}    {MF}.self-first_word {first} {MF}.self-nodes {ms}
{pad}    {MF}.current {cur} {MF}.value {val} {MF}.inserted {ins}
{pad}    {MF}.remaining.now {rem}
{eqs}
{pad}    ({state6}))"""
C='way.in-Some.field-0'
WC='way.loop-common.common'
SU='s.insert-upper.result'
SM5='s.borrow-get_mut_at-then-common-edge_len-3.new'
KEY='known.args.key.now'; VAL='known.args.value'
PUTARGS=f"{ROOT} known.args.self.old.first_word {FIRST} known.args.self.old.nodes {MS} {CUR} known.loop-remaining.value known.loop-remaining.inserted {KEY} {REM} {VAL} known.element-remaining.value"
def seeks6(ind):
    pad=' '*ind
    return f"""λ es stands.
{pad}  let (value_is, seeks) =
{pad}      putting_seeks {PUTARGS}
{pad}        known.loop-remaining.invariant.1 known.element-remaining.is es stands in
"""
def done6(ind, awaits, placed, first1, ms1, node, real):
    # the entry is in: `awaits` is the claim before link_word, `placed` is link_word's promise
    pad=' '*ind
    return seeks6(ind)+f"""{pad}  let awaits = {awaits} in
{pad}  inr
{pad}    ( {real}
{pad}    , refl
{pad}    , {placed} {ROOT} es {KEY} {VAL} awaits
{pad}    , awaits_lacks {ROOT} {first1} {ms1} {node} es {KEY} {VAL} awaits
{pad}    , word_has {ROOT} {FIRST} {MS} es {CUR} {KEY} {REM} known.element-remaining.value seeks
{pad}        known.element-remaining.is )"""
body=START+f"""    elim known.match-found.branch [
      | inl way ↦
          let read =
              read_at {MS} {CUR} found known.get_at.result.now known.get_at.ensures.value
                known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is in
          let got =
              copied_some known.get.result known.copied-found.result {C} _ known.get.ensures.value
                known.copied-found.ensures.value way.in-Some.is in
          let (tree, null, has_value, kid, member) =
              seeking {ARGS}
                known.loop-remaining.invariant.0 known.element-remaining.is known.fields_of-value.value read {C} got in
          let child_found = child_found (heap {MS}) {CUR}.address known.element-remaining.value {C} kid in
          let (che, at_child, child_is) = child_found in
          let read_child : (e : _) → heap {MS} {C}.address ≡ some e → e.value ≡ che.value =
              λ e at_e. grind only (at_e, at_child) in
          let read_2 : che.value ≡ way.fields_of-value-2.value =
              read_at {MS} {C} child_found way.get_at-in-Some.result.now way.get_at-in-Some.ensures.value
                way.fields_of-value-2.links way.fields_of-value-2.value way.fields_of-value-2.is che at_child in
          let read_3 : che.value ≡ way.fields_of-value-3.value =
              read_at {MS} {C} child_found way.get_at-in-Some-2.result.now way.get_at-in-Some-2.ensures.value
                way.fields_of-value-3.links way.fields_of-value-3.value way.fields_of-value-3.is che at_child in
          let rest_is : {MF}.remaining.now ≡ drop {WC} {REM} =
              grind only (way.remaining-is, way.index-remaining.ensures.value) in
          let ends : way.whole.result ≡ true → drop {WC} {REM} ≡ [] =
              λ is_whole.
                drop_whole {REM} {WC}
                  (grind only (is_whole, way.whole.is, way.len-in-Some.ensures.value)) in
          let goes : way.whole.result ≡ false → drop {WC} {REM} ≡ [] → ⊥ =
              λ not_whole empty.
                absurd
                  (grind only
                    ( not_whole, way.whole.is, way.len-in-Some.ensures.value, way.loop-common.invariant.0
                    , length-drop {WC} {REM}, empty )) in
          let looks =
              λ (first : _) (ms : _) (value : _) (inserted : _)
                (a : {MF}.self-first_word ≡ first) (b : {MF}.self-nodes ≡ ms) (c : {MF}.current ≡ {C})
                (d : {MF}.value ≡ value) (e : {MF}.inserted ≡ inserted)
                (state : _)
                (state6 :
                  IsPutting {ROOT} known.args.self.old.first_word first known.args.self.old.nodes ms {C} value
                    inserted {KEY} (drop {WC} {REM}) {VAL}).
{mv('first','ms',C,'value','inserted',f'(drop {WC} {REM})','a','b','c','d','e','rest_is','state',16,'state6')} in
          elim way.if-common-edge_len-in-Some.branch [
            | inl s ↦
                elim s.if-whole-then-common-edge_len.branch [
                  | inl t ↦
                      let (tree', real) =
                          linked_tree {ROOT} {FIRST} t.borrow-link_word-then-whole.new {SIZE} {SM5}
                            t.borrow-link_word.new {SU} (s.prove.0 t.if-whole-then-common-edge_len.is)
                            t.link_word.ensures.apart t.link_word.ensures.kept t.link_word.ensures.linked in
{mv('t.borrow-link_word-then-whole.new','t.borrow-link_word.new',SU,f'{MF}.value',SU,'[]',
    'way.self-first_word-is ∙ s.self-first_word-is ∙ t.self-first_word-is','way.self-nodes-is ∙ s.self-nodes-is ∙ t.self-nodes-is',
    'way.current-is ∙ s.current-is','refl','way.inserted-is ∙ s.inserted-is','rest_is ∙ ends t.if-whole-then-common-edge_len.is',
    'inr (inr (tree\', real, refl))',22,
    done6(26,'(s.prove-then-common-edge_len es stands).0 t.if-whole-then-common-edge_len.is','t.link_word.ensures.placed',FIRST,SM5,SU,'real'))}
                  | inr t ↦
                      let not_whole = t.if-whole-then-common-edge_len.is in
                      let pending :
                          IsPending {ROOT} {FIRST} {SIZE} {SM5} {SU} (get_elem? (drop {WC} {REM}) 0) =
                          subst
                            (λ (next : Option ℕ). IsPending {ROOT} {FIRST} {SIZE} {SM5} {SU} next)
                            (sym (dropped_first {REM} {WC})) (s.prove.1 not_whole) in
                      let value_is : s.if-whole.value ≡ known.loop-remaining.value =
                          elim s.if-whole.branch [
                            | inl u ↦ absurd (grind only (not_whole, u.if-whole.is))
                            | inr u ↦ u.value-is
                          ] in
{mv(FIRST,SM5,SU,'known.loop-remaining.value',SU,f'(drop {WC} {REM})',
    'way.self-first_word-is ∙ s.self-first_word-is ∙ t.self-first_word-is','way.self-nodes-is ∙ s.self-nodes-is ∙ t.self-nodes-is',
    'way.current-is ∙ s.current-is','way.value-is ∙ s.value-is ∙ value_is','way.inserted-is ∙ s.inserted-is','rest_is',
    'inr (inl (pending, has_value))',22,
    seeks6(26)+f"""                            let (on, _) = (s.prove-then-common-edge_len es stands).1 not_whole in
                            inl (value_is, on, λ empty. absurd (goes not_whole empty))""")}
                ]
            | inr s ↦
                let all_edge : {WC} ≡ length che.value.prefix =
                    grind only
                      ( s.if-common-edge_len-in-Some.is, way.len-edge_len.ensures.value, read_2, read_3
                      , way.as_slice-edge.ensures.value, way.loop-common.invariant.1 ) in
                let starts : {REM} ≡ che.value.prefix ++ drop {WC} {REM} =
                    starts_edge {REM} che.value.prefix {WC} all_edge
                      (grind only (way.loop-common.invariant.2, way.as_slice-edge.ensures.value, read_3)) in
                let stays =
                    λ (a : {MF}.self-first_word ≡ {FIRST}) (b : {MF}.self-nodes ≡ {MS})
                      (d : {MF}.value ≡ known.loop-remaining.value)
                      (e : {MF}.inserted ≡ known.loop-remaining.inserted)
                      (ended : drop {WC} {REM} ≡ [] → che.value.value ≢ none).
                      looks {FIRST} {MS} known.loop-remaining.value known.loop-remaining.inserted a b
                        (way.current-is ∙ s.current-is) d e (inl (tree, child_found, null, has_value))
                        ({seeks6(26)}                          let (on, hit) =
                              seeks_child {ROOT} {FIRST} {MS} es {CUR} {C} {KEY} {REM} (drop {WC} {REM})
                                known.element-remaining.value seeks found known.element-remaining.is
                                known.fields_of-value.value read got kid che.value read_child starts in
                          inl (value_is, on, λ empty. (null, inr (hit empty (ended empty))))) in
                elim s.if-whole-else-common-edge_len.branch [
                  | inl t ↦
                      elim t.if-is_none.branch [
                        | inl r ↦
                            let (tree', real) =
                                linked_tree {ROOT} {FIRST} r.borrow-link_word-then-is_none-2.new {SIZE}
                                  r.borrow-get_mut_at-then-is_none.new r.borrow-link_word-then-is_none.new {C}
                                  r.prove-then-is_none r.link_word-then-is_none.ensures.apart
                                  r.link_word-then-is_none.ensures.kept r.link_word-then-is_none.ensures.linked in
{mv('r.borrow-link_word-then-is_none-2.new','r.borrow-link_word-then-is_none.new',C,f'{MF}.value',C,'[]',
    'way.self-first_word-is ∙ s.self-first_word-is ∙ t.self-first_word-is ∙ r.self-first_word-is','way.self-nodes-is ∙ s.self-nodes-is ∙ t.self-nodes-is ∙ r.self-nodes-is',
    'way.current-is ∙ s.current-is','refl','way.inserted-is ∙ s.inserted-is ∙ t.inserted-is ∙ r.inserted-is','rest_is ∙ ends t.if-whole-else-common-edge_len.is',
    'inr (inr (tree\', real, refl))',28,
    done6(32,'r.prove-then-is_none-2 es stands','r.link_word-then-is_none.ensures.placed',FIRST,'r.borrow-get_mut_at-then-is_none.new',C,'real'))}
                        | inr r ↦
                            stays (way.self-first_word-is ∙ s.self-first_word-is ∙ t.self-first_word-is ∙ r.self-first_word-is)
                              (way.self-nodes-is ∙ s.self-nodes-is ∙ t.self-nodes-is ∙ r.self-nodes-is)
                              (way.value-is ∙ s.value-is ∙ t.value-is ∙ r.value-is)
                              (way.inserted-is ∙ s.inserted-is ∙ t.inserted-is ∙ r.inserted-is)
                              (λ _.
                                let read_4 : che.value ≡ t.fields_of-value-4.value =
                                    read_at {MS} {C} child_found t.get_at-then-whole.result.now
                                      t.get_at-then-whole.ensures.value t.fields_of-value-4.links
                                      t.fields_of-value-4.value t.fields_of-value-4.is che at_child in
                                grind only (read_4, t.is_none.ensures.value, r.if-is_none.is))
                      ]
                  | inr t ↦
                      stays (way.self-first_word-is ∙ s.self-first_word-is ∙ t.self-first_word-is)
                        (way.self-nodes-is ∙ s.self-nodes-is ∙ t.self-nodes-is)
                        (way.value-is ∙ s.value-is ∙ t.value-is) (way.inserted-is ∙ s.inserted-is ∙ t.inserted-is)
                        (λ empty. absurd (goes t.if-whole-else-common-edge_len.is empty))
                ]
          ]
      | inr way ↦
          let (tree', real) =
              linked_tree {ROOT} {FIRST} way.borrow-link_word-in-None-2.new {SIZE} way.borrow-get_mut_at-in-None.new
                way.borrow-link_word-in-None.new way.insert-leaf.result way.prove-in-None
                way.link_word-in-None.ensures.apart way.link_word-in-None.ensures.kept
                way.link_word-in-None.ensures.linked in
{mv('way.borrow-link_word-in-None-2.new','way.borrow-link_word-in-None.new',CUR,f'{MF}.value','way.insert-leaf.result','[]',
    'way.self-first_word-is','way.self-nodes-is','way.current-is','refl','way.inserted-is',
    f'grind only (way.remaining-is, way.index-remaining-in-None.ensures.value, drop_whole {REM} way.len-in-None.result way.len-in-None.ensures.value)',
    'inr (inr (tree\', real, refl))',10,
    done6(14,'way.prove-in-None-2 es stands','way.link_word-in-None.ensures.placed',FIRST,'way.borrow-get_mut_at-in-None.new','way.insert-leaf.result','real'))}
    ]"""
ans('loop-remaining-preserved', body)
