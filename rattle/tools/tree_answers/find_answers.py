# find_exact (layer 6): memory safety, the loop's invariant, and what each return gives.
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Find use
    child_key, drop_more, empty_if_short, empty_unheld, listed, seek_child, seek_ends, seek_none, seeking_start,
    seeking_step, starts_joined, starts_split, unlisted, unvalued, valued
from Rattle.flash_radix_tree.crate.proofs.Whole use unfound
from Rattle.flash_radix_tree.specs.Tree use ChildOk, Found
from Rattle.flash_radix_tree.crate.proofs.Shape use tied
from Rattle.core.crate.impls.Scalars use cmp-scalars-impl-PartialEq-for-u8-eq
from Rattle.core.specs.Lemmas.Traits.CmpLists use list_eq_itself, same_if_list_eq
from Rattle.core.specs.Traits.Cmp use list_eq
from native.List use lengths, take
from Prim.Native.Nat use ◌≤◌
from std.List use ◌++◌
from Rattle.flash_radix_tree.crate.proofs.Model use lookup_hit, lookup_miss, lookup_none
from Rattle.core.specs.Lemmas.Unsafe.Elements use at_drop
from Rattle.std.specs.Collections.BTree use lookup
'''
F='@impl-FlashRadixTree-V-2-find_exact-'
FH='(heap known.args.self.now.nodes)'; FMS='known.args.self.now.nodes'; FROOT='known.args.self.now.root'
FCUR='known.loop-current.current'; FWORD='known.args.key.now'; FREM='known.loop-current.remaining.now'
FK='known.loop-current.key_prefix'; FSEEN='known.loop-current.seen'; FCHILD='known.in-Some.field-0.now'
FV='known.fields_of-value.value'; FV2='known.fields_of-value-2.value'
FW=f'{FROOT} known.args.self.now.first_word known.args.self.now.size {FMS} known.ranges.self-invariant.shaped'
REP='(key, order, shape, empty, bare, sorted, words, threaded, listed_es, ascending)'
U8='(cmp-scalars-impl-PartialEq-for-u8-eq {𝓁})'
# In the loop's body: the test said that the current node is not null, so it is a block.
HERE_=f'''    let (place, short, left_is, first, seeking) = known.loop-current.invariant in
    let found : Found {FH} {FCUR} =
        elim place [
          | inl gone ↦
              absurd
                (not_null_of known.is_null.result {FCUR} known.is_null.ensures.value known.loop-current-test.is gone.0)
          | inr it ↦ it
        ] in
'''
LOOP=HERE_+f'''    let at_first : get_elem? {FREM} 0 ≡ some {FK} = grind only (left_is, first, at_drop {FWORD} {FSEEN}) in
    let read =
        read_at {FMS} {FCUR} found known.get_at.result.now known.get_at.ensures.value
          known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is in
'''
# After the map gave a child.
GOT=LOOP+f'''    let (_, (tree_key, tree_shape), _, _, _) = found_tree {FW} {FCUR} found in
    let got : lookup (nat_cmp {FK}) (entries {FV}.children) ≡ some {FCHILD} =
        grind only (known.get.ensures.value, known.in-Some.is) in
    let (k', kid', ties) =
        got_child {FH} ({FROOT}, tree_key, tree_shape) {FCUR} {FV} found read _ known.get.result known.in-Some.field-0
          known.get.ensures.value known.in-Some.is in
    let child_found = child_found {FH} {FCUR}.address k' {FCHILD} kid' in
    let kid : ChildOk {FH} {FCUR}.address {FK} {FCHILD} =
        subst (λ (b : ℕ). ChildOk {FH} {FCUR}.address b {FCHILD}) (tied {FK} k' ties) kid' in
'''
# After the child was read.
CHILD=GOT+f'''    let read_child =
        read_at {FMS} {FCHILD} child_found known.get_at-node.result.now known.get_at-node.ensures.value
          known.fields_of-value-2.links known.fields_of-value-2.value known.fields_of-value-2.is in
'''
def cases(tree, cleared=None):
    c = cleared or f"absurd (unfound {FMS} {FCUR} no_blocks found)"
    return f'''    λ es rep.
      elim rep [
        | inl (_, _, no_blocks, no_entries) ↦ {c}
        | inr {REP} ↦
{tree}
      ]'''
def miss(body): return cases(f'''            let (is_word, all) = seeking key shape empty sorted in
            sym
              (lookup_miss es {FWORD}
                (unlisted {FH} key order es {FWORD} listed_es
                  (λ a e at_a has_key has_value.
{body})))''')

ans(F+'loop-current-init', f'''    let split : ({FROOT}.address ≡ 0) ⊎ ({FROOT}.address ≢ 0) = omega in
    ( elim split [
        | inl null ↦ inl (null, null)
        | inr real ↦
            let (_, (key, shape), _, _, _) = rooted_tree {FW} real in
            inr (root_found {FH} {FROOT} key shape)
      ]
    , grind_qf
    , grind
    , known.element-key.is
    , seeking_start {FH} {FROOT} {FWORD} )''')
ans(F+'get_at-requires-clause-held', HERE_+f"    found_held {FMS} {FCUR} found")
ans(F+'get_at-node-requires-clause-held', GOT+f"    found_held {FMS} {FCHILD} child_found")

ans(F+'returns-then-is_empty-clause-found', f'''    λ es rep.
      elim rep [
        | inl (_, _, _, no_entries) ↦ sym (lookup_none es {FWORD} no_entries)
        | inr {REP} ↦
            let no_bytes : {FWORD} ≡ [] =
                empty_if_short {FWORD} (grind only (known.is_empty.ensures.value, known.if-is_empty.is)) in
            sym
              (lookup_miss es {FWORD}
                (unlisted {FH} key order es {FWORD} listed_es
                  (λ a e at_a has_key has_value.
                    empty_unheld {FH} {FROOT} key shape (λ re at_root. (bare re at_root).0) a e at_a (has_key ∙ no_bytes) has_value)))
      ]''')

ans(F+'returns-in-None-clause-found', LOOP+f'''    let missed : lookup (nat_cmp {FK}) (entries {FV}.children) ≡ none =
        grind only (known.get.ensures.value, known.in-None.is) in
'''+miss(f'''                    let (n, at) = all a e at_a has_key in
                    seek_none {FH} {FROOT} key shape sorted {FCUR} {FWORD} {FREM} {FK} found is_word at_first {FV} read
                      missed a e at_a has_key n at'''))

ans(F+'returns-then-not-starts_with-clause-found', CHILD+miss(f'''                    let (n, at) = all a e at_a has_key in
                    let (m, qe, rest, q_found, _, left, _) =
                        seek_child {FH} {FROOT} key shape sorted {FCUR} {FWORD} {FREM} {FK} found is_word at_first {FV}
                          read {FCHILD} got a e at_a has_key n at in
                    let same : qe.value ≡ {FV2} = read_child qe q_found in
                    let starts = starts_joined {U8} (λ x. grind) {FV2}.prefix rest in
                    absurd
                      (grind only
                        ( starts, left, same, known.starts_with.ensures.value, known.if-not-starts_with.is
                        , known.as_slice-edge.ensures.value ))'''))

ans(F+'returns-then-eq-clause-found', CHILD+cases(f"""            let (is_word, all) = seeking key shape empty sorted in
            let (ce, ce_found, c_key) = child_key {FH} {FROOT} key shape {FCUR} {FCHILD} k' found kid' in
            let same : ce.value ≡ {FV2} = read_child ce ce_found in
            let whole : {FREM} ≡ {FV2}.prefix =
                same_if_list_eq {U8} {FREM} {FV2}.prefix
                  (grind only (known.eq.ensures.value, known.if-eq.is, known.as_slice-edge.ensures.value))
                  (λ x y is. grind only is) in
            let is_key : key {FCHILD}.address ≡ {FWORD} = grind only (c_key, same, whole, is_word) in
            let (v, is_v) = valued {FV2}.value (grind only (known.is_some.ensures.value, known.if-is_some.is)) in
            let (j, at_j) =
                listed {FH} {FROOT} key shape order es threaded listed_es {FCHILD}.address ce v ce_found
                  (grind only (same, is_v)) in
            let hit = lookup_hit es j {FWORD} v ascending (grind only (at_j, is_key)) in
            grind only (known.as_ref.ensures.value, is_v, hit)"""))

ans(F+'returns-else-len-seen-clause-found', CHILD+f"""    let ends : length {FREM} ≤ length {FV2}.prefix =
        grind only
          ( lengths, left_is, short, known.if-len-seen.is, known.len.ensures.value, known.len-else-is_some.ensures.value
          , known.as_slice-edge.ensures.value ) in
    let no_value : {FREM} ≡ {FV2}.prefix → {FV2}.value ≡ none =
        λ whole.
          elim known.not-then-is_some.branch [
            | inl way ↦ unvalued {FV2}.value (grind only (way.if-is_some.is, known.is_some.ensures.value))
            | inr way ↦
                absurd
                  (grind only
                    ( way.eq.ensures.value, way.if-eq.is, whole, known.as_slice-edge.ensures.value
                    , list_eq_itself {U8} {FREM} (λ x. grind) ))
          ] in
"""+miss(f"""                    let (n, at) = all a e at_a has_key in
                    seek_ends {FH} {FROOT} key shape sorted {FCUR} {FWORD} {FREM} {FK} found is_word at_first {FV} read
                      {FCHILD} got {FV2} read_child ends no_value a e at_a has_key n at has_value"""))

FNEW='known.index-remaining.result.now'
ans(F+'loop-current-preserved', CHILD+f"""    let starts : list_eq {U8} {FV2}.prefix (take (length {FV2}.prefix) {FREM}) ≡ true =
        grind only (known.starts_with.ensures.value, known.if-not-starts_with.is, known.as_slice-edge.ensures.value) in
    let split = starts_split {U8} (λ x y is. grind only is) {FV2}.prefix {FREM} starts in
    let new_left : {FNEW} ≡ drop ({FSEEN} + length {FV2}.prefix) {FWORD} =
        grind only
          ( known.index-remaining.ensures.value, known.seen.is, known.len-then-len-seen.ensures.value
          , known.as_slice-edge.ensures.value ) in
    let rest : {FREM} ≡ {FV2}.prefix ++ {FNEW} =
        grind only (split, new_left, left_is, drop_more {FSEEN} (length {FV2}.prefix) {FWORD}) in
    ( inr child_found
    , grind_qf
    , grind
    , known.element-key-2.is
    , seeking_step {FH} {FROOT} {FCUR} {FCHILD} {FWORD} {FREM} {FNEW} {FK} seeking found at_first {FV} read got kid
        {FV2} read_child rest )""")
