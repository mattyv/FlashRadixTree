# get_prefix (layer 6): the loop's invariant and the weak contract (`hit`, `stored`). Uses find_answers.py's names.
EXTRA_IMPORTS+='''from Rattle.flash_radix_tree.crate.proofs.Prefix use hit_block, trace_at, trace_start, trace_step
from Rattle.flash_radix_tree.specs.Tree use IsTracing
from Rattle.flash_radix_tree.crate.proofs.Find use seek_none
from Rattle.flash_radix_tree.specs.Model use Holds
'''
G='@impl-FlashRadixTree-V-2-get_prefix-'
# In the loop's body: the test said that the current node is not null, so it is a block.
PHERE=f'''    let (place, short, first, tracing) = known.loop-current.invariant in
    let found : Found {FH} {FCUR} =
        place (not_null_of known.is_null.result {FCUR} known.is_null.ensures.value known.loop-current-test.is) in
    let read =
        read_at {FMS} {FCUR} found known.get_at.result.now known.get_at.ensures.value
          known.fields_of-value.links known.fields_of-value.value known.fields_of-value.is in
'''
PGOT=PHERE+GOT[len(LOOP):]
PCHILD=PGOT+CHILD[len(GOT):]
ans(G+'loop-current-init', f'''    ( (λ real.
        let (_, (key, shape), _, _, _) = rooted_tree {FW} real in
        root_found {FH} {FROOT} key shape)
    , grind_qf
    , known.element-key.is
    , trace_start {FH} {FROOT} {FWORD} )''')
ans(G+'loop-current-preserved', PCHILD+f'''    let new_seen : known.seen.result ≡ {FSEEN} + length {FV2}.prefix =
        grind only (known.seen.is, known.len-then-len-seen.ensures.value) in
    ( (λ _. child_found)
    , grind_qf
    , known.element-key-2.is
    , subst (λ (n : ℕ). IsTracing {FH} {FROOT} {FCHILD} {FWORD} n) (sym new_seen)
        (trace_step {FH} {FROOT} {FCUR} {FCHILD} {FWORD} {FSEEN} {FK} {FV} {FV2} tracing found first read got kid
          read_child) )''')
# A return of `None`: nothing is promised for `stored`, and for `hit` the block of the entry leads to a contradiction.
def none(name, pre, body):
    ans(G+name+'-clause-stored', "    λ es rep v is. absurd (grind only is)")
    ans(G+name+'-clause-hit', pre+f'''    λ es rep v is.
      elim rep [
        | inl (_, _, _, no_entries) ↦ absurd (grind only (is, lookup_none es {FWORD} no_entries))
        | inr {REP} ↦
            let (a, e, at_a, has_key, valued) = hit_block {FH} key order es {FWORD} v listed_es is in
{body}
      ]''')
TRACED=f'''            let (real, is_word, (n, at)) = tracing key shape empty sorted a e at_a has_key in
            let at_first : get_elem? (drop {FSEEN} {FWORD}) 0 ≡ some {FK} = grind only (first, at_drop {FWORD} {FSEEN}) in
'''
none('returns-then-is_empty', '', f'''            let no_bytes : {FWORD} ≡ [] =
                empty_if_short {FWORD} (grind only (known.is_empty.ensures.value, known.if-is_empty.is)) in
            absurd
              (empty_unheld {FH} {FROOT} key shape (λ re at_root. (bare re at_root).0) a e at_a (has_key ∙ no_bytes)
                (λ no. absurd (grind only (no, valued))))''')
none('returns-in-None', PHERE+f'''    let missed : lookup (nat_cmp {FK}) (entries {FV}.children) ≡ none =
        grind only (known.get.ensures.value, known.in-None.is) in
''', TRACED+f'''            absurd
              (seek_none {FH} {FROOT} key shape sorted {FCUR} {FWORD} (drop {FSEEN} {FWORD}) {FK} found is_word at_first
                {FV} read missed a e at_a has_key n at)''')
none('returns', '    let (place, short, first, tracing) = known.loop-current.invariant in\n', f'''            let (real, _, _) = tracing key shape empty sorted a e at_a has_key in
            absurd
              (real (null_of known.is_null.result {FCUR} known.is_null.ensures.value known.loop-current-test.is))''')
AT=f'''trace_at {FH} {FROOT} {FCUR} {FCHILD} {FWORD} {FSEEN} {FK} {FV} {FV2} tracing found first read got read_child key
                  shape empty sorted a e at_a has_key short'''
none('returns-else-len-seen', PCHILD, f'''            let ends : length {FWORD} ≤ {FSEEN} + length {FV2}.prefix =
                grind only
                  (known.if-len-seen.is, known.len-else-is_some.ensures.value, known.len-else-is_some-2.ensures.value) in
            let (same, fits) =
                {AT} (inr ends) in
            elim known.not-then-is_some.branch [
              | inl way ↦ absurd (grind only (way.if-is_some.is, known.is_some.ensures.value, same, valued))
              | inr way ↦
                  absurd
                    (way.if-len-remaining_size.is
                      (grind only
                        ( ends, fits, short, way.len-else-is_empty.ensures.value, known.remaining_size.is
                        , known.len.ensures.value )))
            ]''')
# The return of a value: the node has one, and it has no children or its edge is as long as the rest of the key.
ans(G+'returns-then-len-remaining_size-clause-hit', PCHILD+f'''    λ es rep v is.
      elim rep [
        | inl (_, _, _, no_entries) ↦ absurd (grind only (is, lookup_none es {FWORD} no_entries))
        | inr {REP} ↦
            let (a, e, at_a, has_key, valued) = hit_block {FH} key order es {FWORD} v listed_es is in
            let why : (entries {FV2}.children ≡ []) ⊎ (length {FWORD} ≤ {FSEEN} + length {FV2}.prefix) =
                elim known.after-if-is_empty.branch [
                  | inl way ↦
                      inl
                        (empty_if_short (entries {FV2}.children)
                          (grind only
                            (lengths, known.is_empty-then-is_some.ensures.value, way.if-is_empty-then-is_some.is)))
                  | inr way ↦
                      inr
                        (grind only
                          ( way.if-len-remaining_size.is, way.len-else-is_empty.ensures.value
                          , known.remaining_size.is, known.len.ensures.value, short ))
                ] in
            let (same, _) =
                {AT} why in
            grind only (known.as_ref.ensures.value, same, valued)
      ]''')
ans(G+'returns-then-len-remaining_size-clause-stored', PCHILD+f'''    λ es rep v is.
      elim rep [
        | inl (_, _, no_blocks, _) ↦ absurd (unfound {FMS} {FCUR} no_blocks found)
        | inr {REP} ↦
            let (ce, ce_found, _) = child_found in
            let same : ce.value ≡ {FV2} = read_child ce ce_found in
            let (j, at_j) =
                listed {FH} {FROOT} key shape order es threaded listed_es {FCHILD}.address ce v ce_found
                  (grind only (same, is, known.as_ref.ensures.value)) in
            (j, key {FCHILD}.address, at_j)
      ]''')
